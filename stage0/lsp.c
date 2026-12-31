/* Diagnostics-first LSP server over stdio for Helio source files. */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "helio_host.h"
#include "helio.h"
#include "version.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef HELIO_ROOT
#error HELIO_ROOT must be the absolute path to the Helio checkout
#endif

/* ------------------------------------------------------------------------- */
/* Small allocation and JSON helpers                                         */

typedef struct {
    char *data;
    size_t len, capacity;
} LspBuf;

static void lb_init(LspBuf *buffer) {
    buffer->data = NULL;
    buffer->len = buffer->capacity = 0;
}

static void lb_free(LspBuf *buffer) {
    free(buffer->data);
    buffer->data = NULL;
    buffer->len = buffer->capacity = 0;
}

static void lb_reserve(LspBuf *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->len) exit(1);
    size_t needed = buffer->len + extra;
    if (needed <= buffer->capacity) return;
    size_t capacity = buffer->capacity ? buffer->capacity : 128;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    char *data = realloc(buffer->data, capacity);
    if (!data) exit(1);
    buffer->data = data;
    buffer->capacity = capacity;
}

static void lb_append(LspBuf *buffer, const char *data, size_t length) {
    lb_reserve(buffer, length + 1);
    if (length) memcpy(buffer->data + buffer->len, data, length);
    buffer->len += length;
    buffer->data[buffer->len] = '\0';
}

static void lb_text(LspBuf *buffer, const char *text) {
    lb_append(buffer, text, strlen(text));
}

static void lb_char(LspBuf *buffer, char ch) {
    lb_append(buffer, &ch, 1);
}

static void lb_fmt(LspBuf *buffer, const char *pattern, ...) {
    va_list args, copy;
    va_start(args, pattern);
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, pattern, copy);
    va_end(copy);
    if (length < 0) exit(1);
    lb_reserve(buffer, (size_t)length + 1);
    vsnprintf(buffer->data + buffer->len, buffer->capacity - buffer->len, pattern, args);
    va_end(args);
    buffer->len += (size_t)length;
}

static char *copy_mem(const char *data, size_t length) {
    char *copy = malloc(length + 1);
    if (!copy) exit(1);
    if (length) memcpy(copy, data, length);
    copy[length] = '\0';
    return copy;
}

static char *copy_cstr(const char *text) {
    return copy_mem(text, strlen(text));
}

static int64_t monotonic_ms(void) {
    struct timeval time;
    gettimeofday(&time, NULL);
    return (int64_t)time.tv_sec * 1000 + time.tv_usec / 1000;
}

static void escape_json_string(LspBuf *out, const char *text, size_t length) {
    lb_char(out, '"');
    for (size_t i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)text[i];
        switch (ch) {
        case '"': lb_text(out, "\\\""); break;
        case '\\': lb_text(out, "\\\\"); break;
        case '\b': lb_text(out, "\\b"); break;
        case '\f': lb_text(out, "\\f"); break;
        case '\n': lb_text(out, "\\n"); break;
        case '\r': lb_text(out, "\\r"); break;
        case '\t': lb_text(out, "\\t"); break;
        default:
            if (ch < 0x20) lb_fmt(out, "\\u%04x", ch);
            else lb_char(out, (char)ch);
        }
    }
    lb_char(out, '"');
}

/* ------------------------------------------------------------------------- */
/* Bounded JSON protocol parser                                              */

typedef enum { JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT } JsonKind;
typedef struct JsonValue JsonValue;
typedef struct { char *key; size_t key_len; JsonValue *value; } JsonMember;

struct JsonValue {
    JsonKind kind;
    bool boolean;
    bool is_integer;
    bool number_invalid;
    int64_t integer;
    double number;
    char *string;
    size_t string_len;
    JsonValue **items;
    size_t item_count;
    JsonMember *members;
    size_t member_count;
};

static void json_free(JsonValue *value) {
    if (!value) return;
    if (value->kind == JSON_STRING) free(value->string);
    if (value->kind == JSON_ARRAY) {
        for (size_t i = 0; i < value->item_count; i++) json_free(value->items[i]);
        free(value->items);
    }
    if (value->kind == JSON_OBJECT) {
        for (size_t i = 0; i < value->member_count; i++) {
            free(value->members[i].key);
            json_free(value->members[i].value);
        }
        free(value->members);
    }
    free(value);
}

typedef struct {
    const char *data;
    size_t length;
    size_t pos;
    int depth;
    bool error;
} JsonParser;

static void json_skip(JsonParser *parser) {
    while (parser->pos < parser->length) {
        char ch = parser->data[parser->pos];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') parser->pos++;
        else break;
    }
}

static int hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static void json_append_utf8(LspBuf *out, unsigned codepoint) {
    if (codepoint <= 0x7F) {
        lb_char(out, (char)codepoint);
    } else if (codepoint <= 0x7FF) {
        lb_char(out, (char)(0xC0 | (codepoint >> 6)));
        lb_char(out, (char)(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        lb_char(out, (char)(0xE0 | (codepoint >> 12)));
        lb_char(out, (char)(0x80 | ((codepoint >> 6) & 0x3F)));
        lb_char(out, (char)(0x80 | (codepoint & 0x3F)));
    } else {
        lb_char(out, (char)(0xF0 | (codepoint >> 18)));
        lb_char(out, (char)(0x80 | ((codepoint >> 12) & 0x3F)));
        lb_char(out, (char)(0x80 | ((codepoint >> 6) & 0x3F)));
        lb_char(out, (char)(0x80 | (codepoint & 0x3F)));
    }
}

static bool json_hex4(JsonParser *parser, unsigned *value) {
    if (parser->pos + 4 > parser->length) return false;
    unsigned result = 0;
    for (int i = 0; i < 4; i++) {
        int digit = hex_digit(parser->data[parser->pos++]);
        if (digit < 0) return false;
        result = (result << 4) | (unsigned)digit;
    }
    *value = result;
    return true;
}

static char *json_parse_string(JsonParser *parser, size_t *out_length) {
    if (parser->pos >= parser->length || parser->data[parser->pos] != '"') {
        parser->error = true;
        return NULL;
    }
    parser->pos++;
    LspBuf out;
    lb_init(&out);
    while (parser->pos < parser->length) {
        unsigned char ch = (unsigned char)parser->data[parser->pos++];
        if (ch == '"') {
            if (!out.data) lb_append(&out, "", 0);
            *out_length = out.len;
            return out.data;
        }
        if (ch < 0x20) {
            lb_free(&out);
            parser->error = true;
            return NULL;
        }
        if (ch != '\\') {
            lb_char(&out, (char)ch);
            continue;
        }
        if (parser->pos >= parser->length) {
            lb_free(&out);
            parser->error = true;
            return NULL;
        }
        char escape = parser->data[parser->pos++];
        switch (escape) {
        case '"': case '\\': case '/': lb_char(&out, escape); break;
        case 'b': lb_char(&out, '\b'); break;
        case 'f': lb_char(&out, '\f'); break;
        case 'n': lb_char(&out, '\n'); break;
        case 'r': lb_char(&out, '\r'); break;
        case 't': lb_char(&out, '\t'); break;
        case 'u': {
            unsigned codepoint;
            if (!json_hex4(parser, &codepoint)) {
                lb_free(&out);
                parser->error = true;
                return NULL;
            }
            if (codepoint >= 0xD800 && codepoint <= 0xDBFF) {
                if (parser->pos + 2 > parser->length || parser->data[parser->pos] != '\\' ||
                    parser->data[parser->pos + 1] != 'u') {
                    lb_free(&out);
                    parser->error = true;
                    return NULL;
                }
                parser->pos += 2;
                unsigned low;
                if (!json_hex4(parser, &low) || low < 0xDC00 || low > 0xDFFF) {
                    lb_free(&out);
                    parser->error = true;
                    return NULL;
                }
                codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00);
            } else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) {
                lb_free(&out);
                parser->error = true;
                return NULL;
            }
            json_append_utf8(&out, codepoint);
            break;
        }
        default:
            lb_free(&out);
            parser->error = true;
            return NULL;
        }
    }
    lb_free(&out);
    parser->error = true;
    return NULL;
}

static JsonValue *json_parse_value(JsonParser *parser);

static JsonValue *json_new(JsonKind kind) {
    JsonValue *value = calloc(1, sizeof(*value));
    if (!value) exit(1);
    value->kind = kind;
    return value;
}

static JsonValue *json_parse_number(JsonParser *parser) {
    size_t start = parser->pos;
    if (parser->pos < parser->length && parser->data[parser->pos] == '-') parser->pos++;
    if (parser->pos >= parser->length) return NULL;
    if (parser->data[parser->pos] == '0') {
        parser->pos++;
    } else if (parser->data[parser->pos] >= '1' && parser->data[parser->pos] <= '9') {
        while (parser->pos < parser->length && parser->data[parser->pos] >= '0' &&
               parser->data[parser->pos] <= '9') parser->pos++;
    } else {
        return NULL;
    }
    bool integer = true;
    if (parser->pos < parser->length && parser->data[parser->pos] == '.') {
        integer = false;
        parser->pos++;
        if (parser->pos >= parser->length || parser->data[parser->pos] < '0' ||
            parser->data[parser->pos] > '9') return NULL;
        while (parser->pos < parser->length && parser->data[parser->pos] >= '0' &&
               parser->data[parser->pos] <= '9') parser->pos++;
    }
    if (parser->pos < parser->length &&
        (parser->data[parser->pos] == 'e' || parser->data[parser->pos] == 'E')) {
        integer = false;
        parser->pos++;
        if (parser->pos < parser->length &&
            (parser->data[parser->pos] == '+' || parser->data[parser->pos] == '-')) parser->pos++;
        if (parser->pos >= parser->length || parser->data[parser->pos] < '0' ||
            parser->data[parser->pos] > '9') return NULL;
        while (parser->pos < parser->length && parser->data[parser->pos] >= '0' &&
               parser->data[parser->pos] <= '9') parser->pos++;
    }
    size_t text_length = parser->pos - start;
    char *text = copy_mem(parser->data + start, text_length);
    JsonValue *value = json_new(JSON_NUMBER);
    char *end = NULL;
    errno = 0;
    value->number = strtod(text, &end);
    if (end != text + text_length ||
        !isfinite(value->number) || (errno == ERANGE && value->number == 0)) {
        value->number_invalid = true;
        value->number = 0;
    }
    if (integer) {
        errno = 0;
        long long parsed = strtoll(text, &end, 10);
        if (errno == 0 && end && *end == '\0') {
            value->is_integer = true;
            value->integer = (int64_t)parsed;
        } else {
            value->number_invalid = true;
        }
    }
    free(text);
    return value;
}

static bool json_push_item(JsonValue *array, JsonValue *item) {
    JsonValue **items = realloc(array->items, (array->item_count + 1) * sizeof(*items));
    if (!items) exit(1);
    array->items = items;
    array->items[array->item_count++] = item;
    return true;
}

static bool json_push_member(JsonValue *object, char *key, size_t key_len, JsonValue *value) {
    JsonMember *members = realloc(object->members,
        (object->member_count + 1) * sizeof(*members));
    if (!members) exit(1);
    object->members = members;
    object->members[object->member_count++] = (JsonMember){key, key_len, value};
    return true;
}

static JsonValue *json_parse_value(JsonParser *parser) {
    if (parser->error) return NULL;
    if (++parser->depth > 128) {
        parser->error = true;
        return NULL;
    }
    json_skip(parser);
    if (parser->pos >= parser->length) {
        parser->error = true;
        return NULL;
    }
    char ch = parser->data[parser->pos];
    JsonValue *value = NULL;
    if (ch == '"') {
        size_t length = 0;
        char *text = json_parse_string(parser, &length);
        if (!text) return NULL;
        value = json_new(JSON_STRING);
        value->string = text;
        value->string_len = length;
    } else if (ch == '{') {
        parser->pos++;
        value = json_new(JSON_OBJECT);
        json_skip(parser);
        if (parser->pos < parser->length && parser->data[parser->pos] == '}') {
            parser->pos++;
        } else {
            for (;;) {
                json_skip(parser);
                size_t length = 0;
                char *key = json_parse_string(parser, &length);
                if (!key) {
                    json_free(value);
                    parser->error = true;
                    return NULL;
                }
                json_skip(parser);
                if (parser->pos >= parser->length || parser->data[parser->pos] != ':') {
                    free(key);
                    json_free(value);
                    parser->error = true;
                    return NULL;
                }
                parser->pos++;
                JsonValue *member = json_parse_value(parser);
                if (!member) {
                    free(key);
                    json_free(value);
                    parser->error = true;
                    return NULL;
                }
                json_push_member(value, key, length, member);
                json_skip(parser);
                if (parser->pos < parser->length && parser->data[parser->pos] == ',') {
                    parser->pos++;
                    continue;
                }
                if (parser->pos < parser->length && parser->data[parser->pos] == '}') {
                    parser->pos++;
                    break;
                }
                json_free(value);
                parser->error = true;
                return NULL;
            }
        }
    } else if (ch == '[') {
        parser->pos++;
        value = json_new(JSON_ARRAY);
        json_skip(parser);
        if (parser->pos < parser->length && parser->data[parser->pos] == ']') {
            parser->pos++;
        } else {
            for (;;) {
                JsonValue *item = json_parse_value(parser);
                if (!item) {
                    json_free(value);
                    parser->error = true;
                    return NULL;
                }
                json_push_item(value, item);
                json_skip(parser);
                if (parser->pos < parser->length && parser->data[parser->pos] == ',') {
                    parser->pos++;
                    continue;
                }
                if (parser->pos < parser->length && parser->data[parser->pos] == ']') {
                    parser->pos++;
                    break;
                }
                json_free(value);
                parser->error = true;
                return NULL;
            }
        }
    } else if (ch == 't' && parser->pos + 4 <= parser->length &&
               memcmp(parser->data + parser->pos, "true", 4) == 0) {
        parser->pos += 4;
        value = json_new(JSON_BOOL);
        value->boolean = true;
    } else if (ch == 'f' && parser->pos + 5 <= parser->length &&
               memcmp(parser->data + parser->pos, "false", 5) == 0) {
        parser->pos += 5;
        value = json_new(JSON_BOOL);
        value->boolean = false;
    } else if (ch == 'n' && parser->pos + 4 <= parser->length &&
               memcmp(parser->data + parser->pos, "null", 4) == 0) {
        parser->pos += 4;
        value = json_new(JSON_NULL);
    } else if (ch == '-' || (ch >= '0' && ch <= '9')) {
        value = json_parse_number(parser);
        if (!value) {
            parser->error = true;
            return NULL;
        }
    } else {
        parser->error = true;
        return NULL;
    }
    parser->depth--;
    return value;
}

static JsonValue *json_parse(const char *data, size_t length) {
    JsonParser parser = {.data = data, .length = length};
    JsonValue *value = json_parse_value(&parser);
    if (!value) return NULL;
    json_skip(&parser);
    if (parser.error || parser.pos != parser.length) {
        json_free(value);
        return NULL;
    }
    return value;
}

static JsonValue *json_member(JsonValue *object, const char *key) {
    if (!object || object->kind != JSON_OBJECT) return NULL;
    size_t length = strlen(key);
    for (size_t i = object->member_count; i > 0; i--) {
        JsonMember *member = &object->members[i - 1];
        if (member->key_len == length && memcmp(member->key, key, length) == 0)
            return member->value;
    }
    return NULL;
}

static bool json_string(JsonValue *value, const char **text, size_t *length) {
    if (!value || value->kind != JSON_STRING) return false;
    *text = value->string;
    if (length) *length = value->string_len;
    return true;
}

static bool json_integer(JsonValue *value, int64_t *number) {
    if (!value || value->kind != JSON_NUMBER || !value->is_integer) return false;
    *number = value->integer;
    return true;
}

static bool json_text_equals(JsonValue *value, const char *text) {
    const char *string;
    size_t length;
    if (!json_string(value, &string, &length)) return false;
    size_t expected = strlen(text);
    return length == expected && memcmp(string, text, expected) == 0;
}

static void json_write_scalar(LspBuf *out, JsonValue *value) {
    if (!value || value->kind == JSON_NULL) {
        lb_text(out, "null");
    } else if (value->kind == JSON_STRING) {
        escape_json_string(out, value->string, value->string_len);
    } else if (value->kind == JSON_NUMBER && value->is_integer) {
        lb_fmt(out, "%" PRId64, value->integer);
    } else if (value->kind == JSON_NUMBER && !value->number_invalid &&
               isfinite(value->number)) {
        lb_fmt(out, "%.17g", value->number);
    } else if (value->kind == JSON_BOOL) {
        lb_text(out, value->boolean ? "true" : "false");
    } else {
        lb_text(out, "null");
    }
}

/* ------------------------------------------------------------------------- */
/* Server state and source positions                                         */

typedef struct {
    char *path;
    char *uri;
    char *text;
    size_t length;
    int64_t version;
} Document;

typedef struct {
    char *uri;
    char *params;
} PublishedUri;

typedef struct {
    char *uri;
    char *params;
} PendingPublish;

typedef struct {
    char *path;
    char *uri;
    char *message;
    int64_t start_line, start_char, end_line, end_char;
    bool has_version;
    int64_t version;
} CycleDiagnostic;

typedef struct {
    Document *documents;
    size_t document_count;
    PublishedUri *published;
    size_t published_count;
    LspBuf input;
    LspBuf output;
    bool initialized;
    bool shutdown_received;
    bool exit_requested;
    bool position_utf8;
    int exit_code;
    bool dirty;
    bool has_deadline;
    int64_t deadline_ms;
    unsigned workspace_folders;
    bool fatal;
} Server;

static Document *find_document_uri(Server *server, const char *uri, size_t uri_len) {
    for (size_t i = 0; i < server->document_count; i++) {
        Document *doc = &server->documents[i];
        if (strlen(doc->uri) == uri_len && memcmp(doc->uri, uri, uri_len) == 0) return doc;
    }
    return NULL;
}

static Document *find_document_path(Server *server, const char *path) {
    for (size_t i = 0; i < server->document_count; i++)
        if (strcmp(server->documents[i].path, path) == 0) return &server->documents[i];
    return NULL;
}

static bool decode_file_uri(const char *uri, size_t length, char **path_out) {
    const char *prefix = "file://";
    if (length < strlen(prefix) || memcmp(uri, prefix, strlen(prefix)) != 0) return false;
    size_t pos = strlen(prefix);
    if (length >= pos + 9 && memcmp(uri + pos, "localhost", 9) == 0) pos += 9;
    if (pos >= length || uri[pos] != '/') return false;
    LspBuf decoded;
    lb_init(&decoded);
    for (; pos < length; pos++) {
        char ch = uri[pos];
        if (ch == '?') break;
        if (ch == '#') break;
        if (ch == '%') {
            if (pos + 2 >= length) {
                lb_free(&decoded);
                return false;
            }
            int high = hex_digit(uri[pos + 1]);
            int low = hex_digit(uri[pos + 2]);
            if (high < 0 || low < 0) {
                lb_free(&decoded);
                return false;
            }
            char byte = (char)((high << 4) | low);
            if (byte == '\0') {
                lb_free(&decoded);
                return false;
            }
            lb_char(&decoded, byte);
            pos += 2;
        } else {
            lb_char(&decoded, ch);
        }
    }
    if (!decoded.data) lb_append(&decoded, "", 0);
    *path_out = decoded.data;
    return true;
}

static char *path_to_uri(const char *path) {
    LspBuf out;
    lb_init(&out);
    lb_text(&out, "file://");
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        unsigned char ch = *p;
        bool safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '.' ||
                    ch == '_' || ch == '~' || ch == '/';
        if (safe) lb_char(&out, (char)ch);
        else lb_fmt(&out, "%%%02X", ch);
    }
    if (!out.data) lb_append(&out, "", 0);
    return out.data;
}

static bool path_has_hlo_extension(const char *path) {
    size_t length = strlen(path);
    return length >= 4 && strcmp(path + length - 4, ".hlo") == 0;
}

static void offset_to_position(const char *text, size_t length, size_t offset, bool utf8,
                               int64_t *line_out, int64_t *character_out) {
    if (offset > length) offset = length;
    int64_t line = 0;
    size_t line_start = 0;
    size_t i = 0;
    while (i < offset) {
        unsigned char ch = (unsigned char)text[i];
        if (ch == '\r') {
            if (i + 1 < length && text[i + 1] == '\n' && i + 1 < offset) {
                i += 2;
                line++;
                line_start = i;
                continue;
            }
            i++;
            line++;
            line_start = i;
            continue;
        }
        if (ch == '\n') {
            i++;
            line++;
            line_start = i;
            continue;
        }
        i++;
    }
    *line_out = line;
    if (utf8) {
        *character_out = (int64_t)(offset - line_start);
        return;
    }
    int64_t units = 0;
    size_t j = line_start;
    while (j < offset) {
        unsigned char ch = (unsigned char)text[j];
        size_t step = 1;
        unsigned codepoint = ch;
        if ((ch & 0xE0) == 0xC0 && j + 1 < length &&
            ((unsigned char)text[j + 1] & 0xC0) == 0x80) {
            step = 2;
            codepoint = ((unsigned)(ch & 0x1F) << 6) | ((unsigned char)text[j + 1] & 0x3F);
        } else if ((ch & 0xF0) == 0xE0 && j + 2 < length &&
                   ((unsigned char)text[j + 1] & 0xC0) == 0x80 &&
                   ((unsigned char)text[j + 2] & 0xC0) == 0x80) {
            step = 3;
            codepoint = ((unsigned)(ch & 0x0F) << 12) |
                        (((unsigned char)text[j + 1] & 0x3F) << 6) |
                        ((unsigned char)text[j + 2] & 0x3F);
        } else if ((ch & 0xF8) == 0xF0 && j + 3 < length &&
                   ((unsigned char)text[j + 1] & 0xC0) == 0x80 &&
                   ((unsigned char)text[j + 2] & 0xC0) == 0x80 &&
                   ((unsigned char)text[j + 3] & 0xC0) == 0x80) {
            step = 4;
            codepoint = ((unsigned)(ch & 0x07) << 18) |
                        (((unsigned char)text[j + 1] & 0x3F) << 12) |
                        (((unsigned char)text[j + 2] & 0x3F) << 6) |
                        ((unsigned char)text[j + 3] & 0x3F);
        }
        if (j + step > offset) {
            units += 1;
            break;
        }
        units += codepoint > 0xFFFF ? 2 : 1;
        j += step;
    }
    *character_out = units;
}

/* ------------------------------------------------------------------------- */
/* LSP output                                                                */

static void send_message(Server *server, const char *json, size_t length) {
    if (server->fatal) return;
    char header[64];
    int header_len = snprintf(header, sizeof(header), "Content-Length: %zu\r\n\r\n", length);
    if (header_len < 0 || fwrite(header, 1, (size_t)header_len, stdout) != (size_t)header_len ||
        (length && fwrite(json, 1, length, stdout) != length) || fflush(stdout) != 0) {
        fprintf(stderr, "helio lsp: cannot write protocol response\n");
        server->exit_requested = true;
        server->exit_code = 1;
    }
}

static void send_result(Server *server, JsonValue *id, const char *result_json) {
    LspBuf out;
    lb_init(&out);
    lb_text(&out, "{\"jsonrpc\":\"2.0\",\"id\":");
    json_write_scalar(&out, id);
    lb_text(&out, ",\"result\":");
    lb_text(&out, result_json);
    lb_char(&out, '}');
    send_message(server, out.data, out.len);
    lb_free(&out);
}

static void send_error(Server *server, JsonValue *id, int code, const char *message) {
    LspBuf out;
    lb_init(&out);
    lb_text(&out, "{\"jsonrpc\":\"2.0\",\"id\":");
    json_write_scalar(&out, id);
    lb_fmt(&out, ",\"error\":{\"code\":%d,\"message\":", code);
    escape_json_string(&out, message, strlen(message));
    lb_text(&out, "}}");
    send_message(server, out.data, out.len);
    lb_free(&out);
}

static void send_notification(Server *server, const char *method, const char *params_json) {
    LspBuf out;
    lb_init(&out);
    lb_text(&out, "{\"jsonrpc\":\"2.0\",\"method\":");
    escape_json_string(&out, method, strlen(method));
    lb_text(&out, ",\"params\":");
    lb_text(&out, params_json);
    lb_char(&out, '}');
    send_message(server, out.data, out.len);
    lb_free(&out);
}

static void publish_empty(Server *server, const char *uri, bool has_version, int64_t version) {
    LspBuf params;
    lb_init(&params);
    lb_text(&params, "{\"uri\":");
    escape_json_string(&params, uri, strlen(uri));
    if (has_version) lb_fmt(&params, ",\"version\":%" PRId64, version);
    lb_text(&params, ",\"diagnostics\":[]}");
    send_notification(server, "textDocument/publishDiagnostics", params.data);
    lb_free(&params);
}

/* ------------------------------------------------------------------------- */
/* Document operations and checking                                          */

static bool canonical_document_uri(const char *uri, size_t uri_len, char **path_out) {
    char *decoded = NULL;
    if (!decode_file_uri(uri, uri_len, &decoded)) return false;
    if (!path_has_hlo_extension(decoded)) {
        free(decoded);
        return false;
    }
    char *canonical = helio_canonical_path(decoded);
    free(decoded);
    if (!canonical) return false;
    *path_out = canonical;
    return true;
}

static void schedule_check(Server *server) {
    if (server->shutdown_received) return;
    server->dirty = true;
    server->has_deadline = true;
    server->deadline_ms = monotonic_ms() + 60;
}

static Document *store_document(Server *server, const char *uri, size_t uri_len,
                                const char *path, const char *text, size_t length,
                                int64_t version) {
    Document *doc = find_document_path(server, path);
    if (!doc) {
        for (size_t i = 0; i < server->document_count; i++) {
            if (strlen(server->documents[i].uri) == uri_len &&
                memcmp(server->documents[i].uri, uri, uri_len) == 0) {
                doc = &server->documents[i];
                break;
            }
        }
    }
    if (!doc) {
        Document *documents = realloc(server->documents,
            (server->document_count + 1) * sizeof(*documents));
        if (!documents) exit(1);
        server->documents = documents;
        doc = &server->documents[server->document_count++];
        memset(doc, 0, sizeof(*doc));
        doc->path = copy_cstr(path);
    } else if (strcmp(doc->path, path) != 0) {
        free(doc->path);
        doc->path = copy_cstr(path);
    }
    free(doc->uri);
    doc->uri = copy_mem(uri, uri_len);
    free(doc->text);
    doc->text = copy_mem(text, length);
    doc->length = length;
    doc->version = version;
    return doc;
}

static void remove_document_at(Server *server, size_t index) {
    Document *doc = &server->documents[index];
    free(doc->path);
    free(doc->uri);
    free(doc->text);
    for (size_t i = index + 1; i < server->document_count; i++)
        server->documents[i - 1] = server->documents[i];
    server->document_count--;
}

static PublishedUri *find_published(Server *server, const char *uri) {
    for (size_t i = 0; i < server->published_count; i++)
        if (strcmp(server->published[i].uri, uri) == 0) return &server->published[i];
    return NULL;
}

static void clear_published_uri(Server *server, const char *uri) {
    publish_empty(server, uri, false, 0);
    for (size_t i = 0; i < server->published_count; i++) {
        if (strcmp(server->published[i].uri, uri) != 0) continue;
        free(server->published[i].uri);
        free(server->published[i].params);
        for (size_t j = i + 1; j < server->published_count; j++)
            server->published[j - 1] = server->published[j];
        server->published_count--;
        return;
    }
}

static void clear_all_published(Server *server) {
    while (server->published_count > 0) {
        PublishedUri *old = &server->published[server->published_count - 1];
        char *uri = old->uri;
        char *params = old->params;
        old->uri = NULL;
        old->params = NULL;
        server->published_count--;
        publish_empty(server, uri, false, 0);
        free(uri);
        free(params);
    }
    free(server->published);
    server->published = NULL;
}

typedef struct {
    char *root_path;
    HelioCheckResult result;
} CheckOutcome;

static HelioSourceSnapshot *find_snapshot(HelioCheckResult *result, const char *path) {
    for (size_t i = 0; i < result->source_count; i++)
        if (strcmp(result->sources[i].path, path) == 0) return &result->sources[i];
    return NULL;
}

static bool cycle_diag_exists(CycleDiagnostic *diags, size_t count, const char *path,
                              const char *message, int64_t start_line, int64_t start_char,
                              int64_t end_line, int64_t end_char) {
    for (size_t i = 0; i < count; i++) {
        CycleDiagnostic *d = &diags[i];
        if (strcmp(d->path, path) == 0 && strcmp(d->message, message) == 0 &&
            d->start_line == start_line && d->start_char == start_char &&
            d->end_line == end_line && d->end_char == end_char) return true;
    }
    return false;
}

static void free_cycle_diagnostics(CycleDiagnostic *diags, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free(diags[i].path);
        free(diags[i].uri);
        free(diags[i].message);
    }
    free(diags);
}

static void run_checks(Server *server) {
    server->dirty = false;
    server->has_deadline = false;
    if (server->document_count == 0 || server->shutdown_received) return;

    size_t doc_count = server->document_count;
    HelioOverlay *overlays = calloc(doc_count, sizeof(*overlays));
    if (!overlays) exit(1);
    int64_t *versions = calloc(doc_count, sizeof(*versions));
    CheckOutcome *outcomes = calloc(doc_count, sizeof(*outcomes));
    if (!versions || !outcomes) exit(1);
    for (size_t i = 0; i < doc_count; i++) {
        overlays[i].path = server->documents[i].path;
        overlays[i].text = server->documents[i].text;
        overlays[i].length = server->documents[i].length;
        versions[i] = server->documents[i].version;
    }
    for (size_t i = 0; i < doc_count; i++) {
        outcomes[i].root_path = copy_cstr(server->documents[i].path);
        int status = helio_check_module(server->documents[i].path, overlays, doc_count,
                                        &outcomes[i].result);
        if (status == 2) {
            fprintf(stderr, "helio lsp: check failed for %s: %s\n",
                    server->documents[i].path,
                    outcomes[i].result.host_message ? outcomes[i].result.host_message
                                                    : "host failure");
        }
    }

    /* An open document imported by another open document is a module, not a
       standalone entry point. Parent checks already cover its diagnostics. */
    bool *imported = calloc(doc_count, sizeof(*imported));
    if (!imported) exit(1);
    for (size_t i = 0; i < doc_count; i++) {
        for (size_t s = 0; s < outcomes[i].result.source_count; s++) {
            const char *source_path = outcomes[i].result.sources[s].path;
            if (strcmp(source_path, outcomes[i].root_path) == 0) continue;
            for (size_t j = 0; j < doc_count; j++) {
                if (strcmp(server->documents[j].path, source_path) == 0) {
                    imported[j] = true;
                    break;
                }
            }
        }
    }

    CycleDiagnostic *cycle = NULL;
    size_t cycle_count = 0;
    for (size_t i = 0; i < doc_count; i++) {
        if (imported[i]) continue;
        HelioCheckResult *result = &outcomes[i].result;
        if (result->status != 1 || !result->diagnostic.path) continue;
        /* Superseded document versions never publish stale diagnostics. */
        if (i < server->document_count && server->documents[i].version != versions[i]) continue;
        HelioDiagnostic *diag = &result->diagnostic;
        HelioSourceSnapshot *snapshot = find_snapshot(result, diag->path);
        if (!snapshot) {
            Document *doc = find_document_path(server, diag->path);
            if (doc) {
                int64_t sl, sc, el, ec;
                offset_to_position(doc->text, doc->length, diag->start, server->position_utf8,
                                   &sl, &sc);
                offset_to_position(doc->text, doc->length, diag->end, server->position_utf8,
                                   &el, &ec);
                if (cycle_diag_exists(cycle, cycle_count, diag->path, diag->message,
                                      sl, sc, el, ec)) continue;
                CycleDiagnostic *next = realloc(cycle, (cycle_count + 1) * sizeof(*next));
                if (!next) exit(1);
                cycle = next;
                CycleDiagnostic *entry = &cycle[cycle_count++];
                memset(entry, 0, sizeof(*entry));
                entry->path = copy_cstr(diag->path);
                entry->uri = copy_cstr(doc->uri);
                entry->message = copy_cstr(diag->message ? diag->message : "");
                entry->start_line = sl;
                entry->start_char = sc;
                entry->end_line = el;
                entry->end_char = ec;
                entry->has_version = true;
                entry->version = doc->version;
            }
            continue;
        }
        int64_t sl, sc, el, ec;
        offset_to_position(snapshot->text, snapshot->length, diag->start,
                           server->position_utf8, &sl, &sc);
        offset_to_position(snapshot->text, snapshot->length, diag->end,
                           server->position_utf8, &el, &ec);
        if (cycle_diag_exists(cycle, cycle_count, diag->path, diag->message,
                              sl, sc, el, ec)) continue;
        CycleDiagnostic *next = realloc(cycle, (cycle_count + 1) * sizeof(*next));
        if (!next) exit(1);
        cycle = next;
        CycleDiagnostic *entry = &cycle[cycle_count++];
        memset(entry, 0, sizeof(*entry));
        entry->path = copy_cstr(diag->path);
        Document *open = find_document_path(server, diag->path);
        entry->uri = open ? copy_cstr(open->uri) : path_to_uri(diag->path);
        entry->message = copy_cstr(diag->message ? diag->message : "");
        entry->start_line = sl;
        entry->start_char = sc;
        entry->end_line = el;
        entry->end_char = ec;
        if (open) {
            entry->has_version = true;
            entry->version = open->version;
        }
    }

    PendingPublish *pending = NULL;
    size_t pending_count = 0;
    for (size_t i = 0; i < cycle_count; i++) {
        CycleDiagnostic *first = &cycle[i];
        bool already = false;
        for (size_t u = 0; u < pending_count; u++)
            if (strcmp(pending[u].uri, first->uri) == 0) already = true;
        if (already) continue;
        PendingPublish *grown = realloc(pending, (pending_count + 1) * sizeof(*grown));
        if (!grown) exit(1);
        pending = grown;
        PendingPublish *entry = &pending[pending_count++];
        entry->uri = copy_cstr(first->uri);

        LspBuf params;
        lb_init(&params);
        lb_text(&params, "{\"uri\":");
        escape_json_string(&params, first->uri, strlen(first->uri));
        if (first->has_version)
            lb_fmt(&params, ",\"version\":%" PRId64, first->version);
        lb_text(&params, ",\"diagnostics\":[");
        bool first_diag = true;
        for (size_t d = 0; d < cycle_count; d++) {
            CycleDiagnostic *diag = &cycle[d];
            if (strcmp(diag->uri, first->uri) != 0) continue;
            if (!first_diag) lb_char(&params, ',');
            first_diag = false;
            lb_fmt(&params,
                   "{\"range\":{\"start\":{\"line\":%" PRId64 ",\"character\":%" PRId64
                   "},\"end\":{\"line\":%" PRId64 ",\"character\":%" PRId64
                   "}},\"severity\":1,\"source\":\"helio\",\"message\":",
                   diag->start_line, diag->start_char, diag->end_line, diag->end_char);
            escape_json_string(&params, diag->message, strlen(diag->message));
            lb_char(&params, '}');
        }
        lb_text(&params, "]}");
        entry->params = copy_mem(params.data, params.len);
        lb_free(&params);
    }

    for (size_t i = 0; i < pending_count; i++) {
        PendingPublish *entry = &pending[i];
        PublishedUri *old = find_published(server, entry->uri);
        if (old && strcmp(old->params, entry->params) == 0) continue;
        send_notification(server, "textDocument/publishDiagnostics", entry->params);
    }

    for (size_t i = 0; i < server->published_count;) {
        PublishedUri *old = &server->published[i];
        bool keep = false;
        for (size_t u = 0; u < pending_count; u++)
            if (strcmp(pending[u].uri, old->uri) == 0) keep = true;
        if (keep) {
            i++;
            continue;
        }
        Document *open = NULL;
        for (size_t j = 0; j < server->document_count; j++)
            if (strcmp(server->documents[j].uri, old->uri) == 0) open = &server->documents[j];
        publish_empty(server, old->uri, open != NULL, open ? open->version : 0);
        free(old->uri);
        free(old->params);
        for (size_t j = i + 1; j < server->published_count; j++)
            server->published[j - 1] = server->published[j];
        server->published_count--;
    }
    for (size_t i = 0; i < server->published_count; i++) {
        free(server->published[i].uri);
        free(server->published[i].params);
    }
    free(server->published);
    server->published = calloc(pending_count ? pending_count : 1, sizeof(*server->published));
    if (!server->published) exit(1);
    server->published_count = pending_count;
    for (size_t i = 0; i < pending_count; i++) {
        server->published[i].uri = pending[i].uri;
        server->published[i].params = pending[i].params;
    }
    free(pending);

    for (size_t i = 0; i < doc_count; i++) {
        free(outcomes[i].root_path);
        helio_check_result_free(&outcomes[i].result);
    }
    free(outcomes);
    free(versions);
    free(imported);
    free(overlays);
    free_cycle_diagnostics(cycle, cycle_count);
}

/* ------------------------------------------------------------------------- */
/* LSP message dispatch                                                      */

static bool method_name(JsonValue *message, const char **method, size_t *length) {
    JsonValue *value = json_member(message, "method");
    return json_string(value, method, length);
}

static void handle_initialize(Server *server, JsonValue *id, JsonValue *params) {
    bool utf8 = false;
    if (params && params->kind == JSON_OBJECT) {
        JsonValue *capabilities = json_member(params, "capabilities");
        JsonValue *general = capabilities ? json_member(capabilities, "general") : NULL;
        JsonValue *encodings = general ? json_member(general, "positionEncodings") : NULL;
        if (encodings && encodings->kind == JSON_ARRAY) {
            bool has_utf16 = false;
            for (size_t i = 0; i < encodings->item_count; i++) {
                if (json_text_equals(encodings->items[i], "utf-16")) has_utf16 = true;
                else if (json_text_equals(encodings->items[i], "utf-8")) utf8 = true;
            }
            if (has_utf16) utf8 = false;
        }
        JsonValue *folders = json_member(params, "workspaceFolders");
        if (folders && folders->kind == JSON_ARRAY) {
            server->workspace_folders = (unsigned)folders->item_count;
        } else {
            JsonValue *root_uri = json_member(params, "rootUri");
            if (root_uri && root_uri->kind == JSON_STRING) server->workspace_folders = 1;
        }
    }
    server->position_utf8 = utf8;
    server->initialized = true;
    LspBuf result;
    lb_init(&result);
    lb_fmt(&result,
           "{\"capabilities\":{\"positionEncoding\":\"%s\","
           "\"textDocumentSync\":{\"openClose\":true,\"change\":1,\"save\":true}},"
           "\"serverInfo\":{\"name\":\"helio-language-server\",\"version\":\"%s\"}}",
           utf8 ? "utf-8" : "utf-16", HELIO_VERSION);
    send_result(server, id, result.data);
    lb_free(&result);
}

static void handle_did_open(Server *server, JsonValue *params) {
    JsonValue *document = json_member(params, "textDocument");
    if (!document || document->kind != JSON_OBJECT) return;
    const char *uri;
    size_t uri_len;
    const char *text;
    size_t text_len;
    int64_t version = 0;
    if (!json_string(json_member(document, "uri"), &uri, &uri_len) ||
        !json_string(json_member(document, "text"), &text, &text_len)) return;
    json_integer(json_member(document, "version"), &version);
    if (memchr(uri, '\0', uri_len)) return;
    char *path = NULL;
    if (!canonical_document_uri(uri, uri_len, &path)) {
        fprintf(stderr, "helio lsp: ignoring unsupported document URI\n");
        return;
    }
    store_document(server, uri, uri_len, path, text, text_len, version);
    free(path);
    schedule_check(server);
}

static void handle_did_change(Server *server, JsonValue *params) {
    JsonValue *document = json_member(params, "textDocument");
    if (!document || document->kind != JSON_OBJECT) return;
    const char *uri;
    size_t uri_len;
    if (!json_string(json_member(document, "uri"), &uri, &uri_len)) return;
    Document *doc = find_document_uri(server, uri, uri_len);
    if (!doc) {
        char *path = NULL;
        if (!canonical_document_uri(uri, uri_len, &path)) return;
        doc = find_document_path(server, path);
        free(path);
        if (!doc) return;
    }
    int64_t version;
    if (json_integer(json_member(document, "version"), &version)) doc->version = version;
    JsonValue *changes = json_member(params, "contentChanges");
    if (!changes || changes->kind != JSON_ARRAY) return;
    for (size_t i = 0; i < changes->item_count; i++) {
        JsonValue *change = changes->items[i];
        if (!change || change->kind != JSON_OBJECT) return;
        if (json_member(change, "range") != NULL) {
            fprintf(stderr, "helio lsp: incremental edits are not supported\n");
            return;
        }
        const char *text;
        size_t length;
        if (!json_string(json_member(change, "text"), &text, &length)) return;
        char *copy = copy_mem(text, length);
        free(doc->text);
        doc->text = copy;
        doc->length = length;
    }
    schedule_check(server);
}

static void handle_did_save(Server *server, JsonValue *params) {
    JsonValue *document = json_member(params, "textDocument");
    if (!document || document->kind != JSON_OBJECT) return;
    const char *uri;
    size_t uri_len;
    if (!json_string(json_member(document, "uri"), &uri, &uri_len)) return;
    Document *doc = find_document_uri(server, uri, uri_len);
    if (!doc) {
        char *path = NULL;
        if (!canonical_document_uri(uri, uri_len, &path)) return;
        doc = find_document_path(server, path);
        free(path);
    }
    if (doc) schedule_check(server);
}

static void handle_did_close(Server *server, JsonValue *params) {
    JsonValue *document = json_member(params, "textDocument");
    if (!document || document->kind != JSON_OBJECT) return;
    const char *uri;
    size_t uri_len;
    if (!json_string(json_member(document, "uri"), &uri, &uri_len)) return;
    for (size_t i = 0; i < server->document_count; i++) {
        Document *doc = &server->documents[i];
        if (strlen(doc->uri) == uri_len && memcmp(doc->uri, uri, uri_len) == 0) {
            char *old_uri = copy_cstr(doc->uri);
            clear_published_uri(server, old_uri);
            remove_document_at(server, i);
            if (server->document_count == 0) clear_all_published(server);
            free(old_uri);
            schedule_check(server);
            return;
        }
    }
}

static bool json_id_valid(JsonValue *id) {
    if (!id) return true;
    if (id->kind == JSON_NULL || id->kind == JSON_STRING) return true;
    if (id->kind == JSON_NUMBER) return !id->number_invalid;
    return false;
}

static void process_message(Server *server, const char *body, size_t length) {
    JsonValue *message = json_parse(body, length);
    if (!message) {
        send_error(server, NULL, -32700, "Parse error");
        return;
    }
    if (message->kind != JSON_OBJECT) {
        send_error(server, NULL, -32600, "Invalid Request");
        json_free(message);
        return;
    }
    JsonValue *id = json_member(message, "id");
    bool has_id = id != NULL;
    if (!json_id_valid(id)) {
        send_error(server, NULL, -32600, "Invalid Request");
        json_free(message);
        return;
    }
    const char *method;
    size_t method_len;
    if (!method_name(message, &method, &method_len) || memchr(method, '\0', method_len)) {
        if (has_id) send_error(server, id, -32600, "Invalid Request");
        json_free(message);
        return;
    }
    JsonValue *params = json_member(message, "params");

    char method_text[128];
    bool method_fits = method_len < sizeof(method_text);
    if (method_fits) {
        memcpy(method_text, method, method_len);
        method_text[method_len] = '\0';
    }

    if (method_fits && strcmp(method_text, "exit") == 0) {
        server->exit_requested = true;
        server->exit_code = server->shutdown_received ? 0 : 1;
        json_free(message);
        return;
    }
    if (!server->initialized && !(method_fits && strcmp(method_text, "initialize") == 0)) {
        if (has_id) send_error(server, id, -32002, "Server not initialized");
        json_free(message);
        return;
    }
    if (server->shutdown_received) {
        if (has_id) send_error(server, id, -32600, "Invalid Request");
        json_free(message);
        return;
    }

    bool handled = true;
    if (method_fits && strcmp(method_text, "initialize") == 0) {
        if (has_id) handle_initialize(server, id, params);
    } else if (method_fits && strcmp(method_text, "initialized") == 0) {
        /* Notification only. */
    } else if (method_fits && strcmp(method_text, "shutdown") == 0) {
        server->shutdown_received = true;
        server->dirty = false;
        if (has_id) send_result(server, id, "null");
    } else if (method_fits && strcmp(method_text, "textDocument/didOpen") == 0) {
        handle_did_open(server, params);
    } else if (method_fits && strcmp(method_text, "textDocument/didChange") == 0) {
        handle_did_change(server, params);
    } else if (method_fits && strcmp(method_text, "textDocument/didSave") == 0) {
        handle_did_save(server, params);
    } else if (method_fits && strcmp(method_text, "textDocument/didClose") == 0) {
        handle_did_close(server, params);
    } else if (method_fits && method_text[0] == '$') {
        /* Optional client notifications such as $/cancelRequest. */
        handled = !has_id;
        if (has_id) send_error(server, id, -32601, "Method not found");
    } else {
        handled = false;
    }
    if (!handled && has_id) send_error(server, id, -32601, "Method not found");
    json_free(message);
}

/* ------------------------------------------------------------------------- */
/* Stdio framing and event loop                                              */

#define LSP_MAX_HEADER_BYTES 4096u

static void consume_input(Server *server, size_t count) {
    if (count >= server->input.len) {
        server->input.len = 0;
        return;
    }
    memmove(server->input.data, server->input.data + count, server->input.len - count);
    server->input.len -= count;
}

static size_t find_header_end(const char *data, size_t length) {
    if (length < 4) return SIZE_MAX;
    for (size_t i = 0; i + 3 < length; i++) {
        if (data[i] == '\r' && data[i + 1] == '\n' &&
            data[i + 2] == '\r' && data[i + 3] == '\n') return i;
    }
    return SIZE_MAX;
}

static void process_frames(Server *server) {
    while (!server->exit_requested && !server->fatal) {
        const char *data = server->input.data;
        size_t length = server->input.len;
        size_t header_end = find_header_end(data, length);
        if (header_end == SIZE_MAX) {
            if (length >= LSP_MAX_HEADER_BYTES) {
                fprintf(stderr, "helio lsp: protocol header exceeds %u bytes\n",
                        (unsigned)LSP_MAX_HEADER_BYTES);
                server->fatal = true;
            }
            return;
        }
        if (header_end > LSP_MAX_HEADER_BYTES - 4u) {
            fprintf(stderr, "helio lsp: protocol header exceeds %u bytes\n",
                    (unsigned)LSP_MAX_HEADER_BYTES);
            server->fatal = true;
            return;
        }
        size_t content_length = 0;
        bool have_length = false;
        bool bad_header = false;
        size_t pos = 0;
        while (pos < header_end) {
            size_t line_end = pos;
            while (line_end < header_end &&
                   !(data[line_end] == '\r' && line_end + 1 < header_end &&
                     data[line_end + 1] == '\n')) line_end++;
            size_t colon = pos;
            while (colon < line_end && data[colon] != ':') colon++;
            if (colon < line_end) {
                size_t name_len = colon - pos;
                while (name_len && (data[pos + name_len - 1] == ' ' ||
                                    data[pos + name_len - 1] == '\t')) name_len--;
                if (name_len == 14 && strncasecmp(data + pos, "content-length", 14) == 0) {
                    size_t value_pos = colon + 1;
                    while (value_pos < line_end &&
                           (data[value_pos] == ' ' || data[value_pos] == '\t')) value_pos++;
                    if (value_pos == line_end) bad_header = true;
                    size_t value = 0;
                    for (; value_pos < line_end && !bad_header; value_pos++) {
                        char ch = data[value_pos];
                        if (ch < '0' || ch > '9') {
                            bad_header = true;
                            break;
                        }
                        if (value > (16u * 1024u * 1024u) / 10u) {
                            bad_header = true;
                            break;
                        }
                        value = value * 10 + (size_t)(ch - '0');
                    }
                    if (value > 16u * 1024u * 1024u) bad_header = true;
                    content_length = value;
                    have_length = true;
                }
            }
            pos = line_end + 2;
        }
        if (bad_header || !have_length) {
            fprintf(stderr, "helio lsp: malformed protocol header\n");
            server->fatal = true;
            return;
        }
        size_t body_start = header_end + 4;
        if (length - body_start < content_length) return;
        process_message(server, data + body_start, content_length);
        consume_input(server, body_start + content_length);
    }
}

int64_t h_compiler_language_server(void) {
    Server server;
    memset(&server, 0, sizeof(server));
    lb_init(&server.input);
    lb_init(&server.output);
    unsigned char chunk[8192];
    while (!server.exit_requested && !server.fatal) {
        process_frames(&server);
        if (server.exit_requested || server.fatal) break;
        if (server.dirty && server.has_deadline) {
            int64_t now = monotonic_ms();
            if (now >= server.deadline_ms) {
                run_checks(&server);
                continue;
            }
        }
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(STDIN_FILENO, &read_set);
        struct timeval timeout;
        struct timeval *timeout_ptr = NULL;
        if (server.dirty && server.has_deadline) {
            int64_t remaining = server.deadline_ms - monotonic_ms();
            if (remaining < 0) remaining = 0;
            timeout.tv_sec = (time_t)(remaining / 1000);
            timeout.tv_usec = (suseconds_t)((remaining % 1000) * 1000);
            timeout_ptr = &timeout;
        }
        int ready = select(STDIN_FILENO + 1, &read_set, NULL, NULL, timeout_ptr);
        if (ready < 0) {
            if (errno == EINTR) continue;
            fprintf(stderr, "helio lsp: select: %s\n", strerror(errno));
            server.exit_code = 1;
            break;
        }
        if (ready == 0) continue;
        size_t chunk_limit = sizeof(chunk);
        if (find_header_end(server.input.data, server.input.len) == SIZE_MAX) {
            if (server.input.len >= LSP_MAX_HEADER_BYTES) {
                fprintf(stderr, "helio lsp: protocol header exceeds %u bytes\n",
                        (unsigned)LSP_MAX_HEADER_BYTES);
                server.fatal = true;
                break;
            }
            size_t room = LSP_MAX_HEADER_BYTES - server.input.len;
            if (chunk_limit > room) chunk_limit = room;
        }
        ssize_t count = read(STDIN_FILENO, chunk, chunk_limit);
        if (count < 0) {
            if (errno == EINTR) continue;
            fprintf(stderr, "helio lsp: read: %s\n", strerror(errno));
            server.exit_code = 1;
            break;
        }
        if (count == 0) break;
        lb_append(&server.input, (const char *)chunk, (size_t)count);
        process_frames(&server);
    }
    for (size_t i = 0; i < server.document_count; i++) {
        free(server.documents[i].path);
        free(server.documents[i].uri);
        free(server.documents[i].text);
    }
    free(server.documents);
    for (size_t i = 0; i < server.published_count; i++) {
        free(server.published[i].uri);
        free(server.published[i].params);
    }
    free(server.published);
    lb_free(&server.input);
    lb_free(&server.output);
    return server.fatal ? 1 : server.exit_code;
}
