/* Framed LSP regression client. Not an external dependency of the compiler. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    char **items;
    size_t count, capacity;
} Messages;

typedef struct {
    pid_t pid;
    int to_server;
    int from_server;
    char *buffer;
    size_t length, capacity;
} Client;

static void fail(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

static void require(bool condition, const char *message) {
    if (!condition) fail("FAIL: %s", message);
}

static void sleep_ms(int milliseconds) {
    struct timespec delay = {milliseconds / 1000, (milliseconds % 1000) * 1000000L};
    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {}
}

static char *read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) fail("cannot open fixture %s", path);
    if (fseek(file, 0, SEEK_END) != 0) fail("cannot seek fixture %s", path);
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) fail("cannot size fixture %s", path);
    char *data = malloc((size_t)size + 1);
    if (!data) fail("out of memory");
    if (fread(data, 1, (size_t)size, file) != (size_t)size) fail("cannot read fixture %s", path);
    data[size] = '\0';
    fclose(file);
    return data;
}

static char *escape_json_text(const char *text) {
    size_t capacity = strlen(text) * 6 + 1;
    char *escaped = malloc(capacity);
    if (!escaped) fail("out of memory");
    size_t length = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        switch (*p) {
        case '"': escaped[length++] = '\\'; escaped[length++] = '"'; break;
        case '\\': escaped[length++] = '\\'; escaped[length++] = '\\'; break;
        case '\n': escaped[length++] = '\\'; escaped[length++] = 'n'; break;
        case '\r': escaped[length++] = '\\'; escaped[length++] = 'r'; break;
        case '\t': escaped[length++] = '\\'; escaped[length++] = 't'; break;
        default:
            if (*p < 0x20) {
                int written = snprintf(escaped + length, capacity - length, "\\u%04x", *p);
                if (written < 0) fail("cannot escape fixture");
                length += (size_t)written;
            } else {
                escaped[length++] = (char)*p;
            }
        }
    }
    escaped[length] = '\0';
    return escaped;
}

static void write_all(int fd, const char *data, size_t length) {
    while (length) {
        ssize_t written = write(fd, data, length);
        if (written < 0) {
            if (errno == EINTR) continue;
            fail("write failed: %s", strerror(errno));
        }
        data += written;
        length -= (size_t)written;
    }
}

static void write_maybe_closed(int fd, const char *data, size_t length) {
    while (length) {
        ssize_t written = write(fd, data, length);
        if (written < 0) {
            if (errno == EINTR) continue;
            if (errno == EPIPE) return;
            fail("write failed: %s", strerror(errno));
        }
        data += written;
        length -= (size_t)written;
    }
}

static bool wait_exit_timeout(Client *client, int timeout_ms, int *status_out) {
    int waited = 0;
    for (;;) {
        pid_t done = waitpid(client->pid, status_out, WNOHANG);
        if (done == client->pid) return true;
        if (done < 0) fail("waitpid failed");
        if (waited >= timeout_ms) return false;
        sleep_ms(10);
        waited += 10;
    }
}

static void start_client(Client *client, const char *compiler) {
    int to_server[2], from_server[2];
    if (pipe(to_server) != 0 || pipe(from_server) != 0) fail("pipe failed");
    pid_t pid = fork();
    if (pid < 0) fail("fork failed");
    if (!pid) {
        dup2(to_server[0], STDIN_FILENO);
        dup2(from_server[1], STDOUT_FILENO);
        int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }
        close(to_server[0]); close(to_server[1]);
        close(from_server[0]); close(from_server[1]);
        execl(compiler, compiler, "lsp", (char *)NULL);
        _exit(127);
    }
    close(to_server[0]);
    close(from_server[1]);
    memset(client, 0, sizeof(*client));
    client->pid = pid;
    client->to_server = to_server[1];
    client->from_server = from_server[0];
}

static void send_raw(Client *client, const char *body, size_t length) {
    char header[64];
    int header_length = snprintf(header, sizeof(header), "Content-Length: %zu\r\n\r\n", length);
    write_all(client->to_server, header, (size_t)header_length);
    write_all(client->to_server, body, length);
}

static void send_text(Client *client, const char *body) {
    send_raw(client, body, strlen(body));
}

static void send_fragmented(Client *client, const char *body) {
    size_t length = strlen(body);
    char header[64];
    int header_length = snprintf(header, sizeof(header), "Content-Length: %zu\r\n\r\n", length);
    char *whole = malloc((size_t)header_length + length);
    if (!whole) fail("out of memory");
    memcpy(whole, header, (size_t)header_length);
    memcpy(whole + header_length, body, length);
    size_t total = (size_t)header_length + length;
    size_t split = (size_t)header_length / 2;
    write_all(client->to_server, whole, split);
    sleep_ms(20);
    write_all(client->to_server, whole + split, total - split);
    free(whole);
}

static void message_add(Messages *messages, const char *body, size_t length) {
    if (messages->count == messages->capacity) {
        size_t capacity = messages->capacity ? messages->capacity * 2 : 8;
        char **items = realloc(messages->items, capacity * sizeof(*items));
        if (!items) fail("out of memory");
        messages->items = items;
        messages->capacity = capacity;
    }
    char *copy = malloc(length + 1);
    if (!copy) fail("out of memory");
    memcpy(copy, body, length);
    copy[length] = '\0';
    messages->items[messages->count++] = copy;
}

static void message_free_all(Messages *messages) {
    for (size_t i = 0; i < messages->count; i++) free(messages->items[i]);
    free(messages->items);
    memset(messages, 0, sizeof(*messages));
}

static void append_client_buffer(Client *client, const char *data, size_t length) {
    if (client->length + length > client->capacity) {
        size_t capacity = client->capacity ? client->capacity * 2 : 4096;
        while (capacity < client->length + length) capacity *= 2;
        char *grown = realloc(client->buffer, capacity);
        if (!grown) fail("out of memory");
        client->buffer = grown;
        client->capacity = capacity;
    }
    memcpy(client->buffer + client->length, data, length);
    client->length += length;
}

static void parse_client_frames(Client *client, Messages *messages) {
    for (;;) {
        char *header_end = NULL;
        for (size_t i = 0; i + 3 < client->length; i++) {
            if (client->buffer[i] == '\r' && client->buffer[i + 1] == '\n' &&
                client->buffer[i + 2] == '\r' && client->buffer[i + 3] == '\n') {
                header_end = client->buffer + i;
                break;
            }
        }
        if (!header_end) return;
        size_t header_length = (size_t)(header_end - client->buffer);
        char *header = malloc(header_length + 1);
        if (!header) fail("out of memory");
        memcpy(header, client->buffer, header_length);
        header[header_length] = '\0';
        const char *length_label = "Content-Length:";
        char *found = strstr(header, length_label);
        if (!found) fail("protocol response missing Content-Length");
        long length = strtol(found + strlen(length_label), NULL, 10);
        if (length < 0) fail("invalid protocol response length");
        free(header);
        size_t body_start = header_length + 4;
        if (client->length < body_start + (size_t)length) return;
        message_add(messages, client->buffer + body_start, (size_t)length);
        size_t consumed = body_start + (size_t)length;
        memmove(client->buffer, client->buffer + consumed, client->length - consumed);
        client->length -= consumed;
    }
}

static bool read_available(Client *client, Messages *messages, int timeout_ms) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(client->from_server, &set);
    struct timeval timeout = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
    int ready = select(client->from_server + 1, &set, NULL, NULL, &timeout);
    if (ready < 0) {
        if (errno == EINTR) return true;
        fail("select failed: %s", strerror(errno));
    }
    if (ready == 0) return false;
    char chunk[4096];
    ssize_t count = read(client->from_server, chunk, sizeof(chunk));
    if (count <= 0) return false;
    append_client_buffer(client, chunk, (size_t)count);
    parse_client_frames(client, messages);
    return true;
}

static void pump(Client *client, Messages *messages, int idle_ms) {
    while (read_available(client, messages, idle_ms)) {}
    parse_client_frames(client, messages);
}

static Messages wait_messages(Client *client, int milliseconds) {
    Messages messages = {0};
    sleep_ms(milliseconds);
    pump(client, &messages, 40);
    return messages;
}

static bool any_contains(Messages *messages, const char *needle) {
    for (size_t i = 0; i < messages->count; i++)
        if (strstr(messages->items[i], needle)) return true;
    return false;
}

static void require_contains(Messages *messages, const char *needle, const char *label) {
    if (!any_contains(messages, needle)) {
        fail("FAIL: %s: missing response containing: %s", label, needle);
    }
}

static void require_no_contains(Messages *messages, const char *needle, const char *label) {
    if (any_contains(messages, needle)) {
        fail("FAIL: %s: unexpected response containing: %s", label, needle);
    }
}

static void send_initialize(Client *client, bool fragmented) {
    const char *initialize =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{"
        "\"capabilities\":{\"general\":{\"positionEncodings\":[\"utf-16\"]}},"
        "\"workspaceFolders\":[{\"uri\":\"file:///tmp/one\",\"name\":\"one\"},"
        "{\"uri\":\"file:///tmp/two\",\"name\":\"two\"}]}}";
    if (fragmented) send_fragmented(client, initialize);
    else send_text(client, initialize);
}

static void send_did_open(Client *client, const char *uri, int64_t version, const char *text) {
    size_t text_length = strlen(text);
    size_t capacity = text_length * 6 + strlen(uri) + 512;
    char *message = malloc(capacity);
    if (!message) fail("out of memory");
    snprintf(message, capacity,
             "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{"
             "\"textDocument\":{\"uri\":\"%s\",\"languageId\":\"helio\",\"version\":%lld,"
             "\"text\":\"%s\"}}}",
             uri, (long long)version, text);
    send_text(client, message);
    free(message);
}

static void send_did_change(Client *client, const char *uri, int64_t version, const char *text) {
    size_t text_length = strlen(text);
    size_t capacity = text_length * 6 + strlen(uri) + 512;
    char *message = malloc(capacity);
    if (!message) fail("out of memory");
    snprintf(message, capacity,
             "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{"
             "\"textDocument\":{\"uri\":\"%s\",\"version\":%lld},"
             "\"contentChanges\":[{\"text\":\"%s\"}]}}",
             uri, (long long)version, text);
    send_text(client, message);
    free(message);
}

static void send_did_save(Client *client, const char *uri) {
    char message[1024];
    snprintf(message, sizeof(message),
             "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didSave\",\"params\":{"
             "\"textDocument\":{\"uri\":\"%s\"}}}", uri);
    send_text(client, message);
}

static void send_did_close(Client *client, const char *uri) {
    char message[1024];
    snprintf(message, sizeof(message),
             "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didClose\",\"params\":{"
             "\"textDocument\":{\"uri\":\"%s\"}}}", uri);
    send_text(client, message);
}

static void make_path(char *buffer, size_t size, const char *work,
                      const char *relative, char *uri, size_t uri_size) {
    snprintf(buffer, size, "%s/%s", work, relative);
    snprintf(uri, uri_size, "file://%s", buffer);
}

int main(int argc, char **argv) {
    if (argc != 3) fail("usage: lsp_client CPU_COMPILER WORKDIR");
    signal(SIGPIPE, SIG_IGN);
    const char *compiler = argv[1];
    const char *work = argv[2];
    Client client;
    start_client(&client, compiler);

    send_initialize(&client, true);
    Messages messages = wait_messages(&client, 120);
    require_contains(&messages, "\"positionEncoding\":\"utf-16\"", "initialize");
    require_contains(&messages, "\"openClose\":true", "initialize");
    require_contains(&messages, "\"change\":1", "initialize");
    message_free_all(&messages);

    send_text(&client, "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}");

    /* Malformed JSON must report a parse error and leave the channel usable. */
    send_text(&client, "{\"jsonrpc\":");
    messages = wait_messages(&client, 120);
    require_contains(&messages, "\"code\":-32700", "malformed JSON");
    message_free_all(&messages);

    /* Non-finite and out-of-range numeric IDs get valid JSON-RPC errors. */
    const char *invalid_ids[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":1e999,\"method\":\"workspace/symbol\",\"params\":{}}",
        "{\"jsonrpc\":\"2.0\",\"id\":9223372036854775808,\"method\":\"workspace/symbol\",\"params\":{}}"
    };
    for (size_t i = 0; i < sizeof(invalid_ids) / sizeof(invalid_ids[0]); i++) {
        send_text(&client, invalid_ids[i]);
        messages = wait_messages(&client, 120);
        require_contains(&messages, "\"id\":null", "invalid numeric id");
        require_contains(&messages, "\"code\":-32600", "invalid numeric id error");
        require_no_contains(&messages, "\"id\":inf", "invalid numeric id serialization");
        message_free_all(&messages);
    }

    send_text(&client, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"workspace/symbol\",\"params\":{}}");
    messages = wait_messages(&client, 120);
    require_contains(&messages, "\"id\":2", "unknown request");
    require_contains(&messages, "\"code\":-32601", "unknown request");
    message_free_all(&messages);

    /* Superseded versions are discarded; UTF-16 ranges cover tabs, CRLF and emoji. */
    char single_path[512], single_uri[512];
    make_path(single_path, sizeof(single_path), work, "single.hlo", single_uri, sizeof(single_uri));
    send_did_open(&client, single_uri, 1, "func main() { if 3 { } }");
    send_did_change(&client, single_uri, 2,
        "// \\uD83D\\uDE00\\r\\nfunc main() {\\r\\n\\tval s = \\\"\\uD83D\\uDE00\\\"; if 3 { }\\r\\n}\\r\\n");
    messages = wait_messages(&client, 220);
    require_no_contains(&messages, "\"version\":1", "superseded version");
    require_contains(&messages, "\"version\":2", "current version diagnostics");
    require_contains(&messages, "\"start\":{\"line\":2,\"character\":18}", "UTF-16 start");
    require_contains(&messages, "\"end\":{\"line\":2,\"character\":19}", "UTF-16 end");
    require_contains(&messages, "type mismatch: expected bool, got int", "diagnostic message");
    require_contains(&messages, single_uri, "diagnostic URI");
    message_free_all(&messages);

    send_did_change(&client, single_uri, 3, "func main() {\\n  val ok = true;\\n}\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"version\":3", "fixed version");
    require_contains(&messages, "\"diagnostics\":[]", "stale diagnostics cleared");
    message_free_all(&messages);

    /* Repeated failures and source snapshots leave the server usable. */
    for (int round = 0; round < 5; round++) {
        char bad[256];
        snprintf(bad, sizeof(bad), "func main() { if %d { } }", round + 1);
        send_did_change(&client, single_uri, 10 + round, bad);
        messages = wait_messages(&client, 140);
        require_contains(&messages, "type mismatch", "repeated failure");
        message_free_all(&messages);
    }
    send_did_change(&client, single_uri, 20, "func main() { }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"diagnostics\":[]", "recovery after repeated failures");
    message_free_all(&messages);

    /* EOF span conversion. */
    send_did_change(&client, single_uri, 21, "func main() {");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"message\":\"expected }\"", "EOF diagnostic");
    require_contains(&messages, "\"start\":{\"line\":0,\"character\":13}", "EOF position");
    require_contains(&messages, "\"end\":{\"line\":0,\"character\":13}", "EOF end position");
    message_free_all(&messages);
    send_did_change(&client, single_uri, 22, "func main() { }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"diagnostics\":[]", "EOF fixed");
    message_free_all(&messages);

    send_did_save(&client, single_uri);
    sleep_ms(100);
    messages = wait_messages(&client, 20);
    require_no_contains(&messages, "severity", "clean didSave");
    message_free_all(&messages);

    /* A standalone module is checked without requiring a main entry point. */
    char module_path[512], module_uri[512];
    make_path(module_path, sizeof(module_path), work, "module.hlo",
              module_uri, sizeof(module_uri));
    send_did_open(&client, module_uri, 1, "pub func value() -> int { false; }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, module_uri, "standalone module diagnostic URI");
    require_contains(&messages, "type mismatch: expected int, got bool",
                     "standalone module body checked");
    require_no_contains(&messages, "missing main function",
                        "standalone module is not treated as entry");
    message_free_all(&messages);

    send_did_change(&client, module_uri, 2, "pub func value() -> int { 7; }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, module_uri, "fixed standalone module URI");
    require_contains(&messages, "\"diagnostics\":[]", "fixed standalone module cleared");
    require_no_contains(&messages, "missing main function",
                         "fixed standalone module stays a module");
    message_free_all(&messages);
    send_did_close(&client, module_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);

    /* Standalone modules enforce effect contracts and publish them as LSP diagnostics. */
    send_did_open(&client, module_uri, 3,
                  "import io;\\npub func report() { io.println(1); }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, module_uri, "effect module diagnostic URI");
    require_contains(&messages,
                     "call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'report'",
                     "effect module diagnostic message");
    message_free_all(&messages);
    send_did_change(&client, module_uri, 4,
                    "import io;\\n@uses console\\npub func report() { io.println(1); }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"diagnostics\":[]", "effect module diagnostic cleared");
    message_free_all(&messages);
    send_did_close(&client, module_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);

    /* Repository compiler modules are modules even when opened alone. */
    char checker_path[512], checker_uri[512];
    make_path(checker_path, sizeof(checker_path), work, "compiler/checker.hlo",
              checker_uri, sizeof(checker_uri));
    char *checker_text = read_file(checker_path);
    char *escaped_checker = escape_json_text(checker_text);
    send_did_open(&client, checker_uri, 1, escaped_checker);
    messages = wait_messages(&client, 400);
    require_no_contains(&messages, "missing main function",
                        "compiler module is not treated as entry");
    message_free_all(&messages);
    send_did_close(&client, checker_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);
    free(checker_text);
    free(escaped_checker);

    /* Imported open documents report errors under the imported URI and clear. */
    char import_main_path[512], import_main_uri[512];
    char import_mod_path[512], import_mod_uri[512];
    make_path(import_main_path, sizeof(import_main_path), work, "import/main.hlo",
              import_main_uri, sizeof(import_main_uri));
    make_path(import_mod_path, sizeof(import_mod_path), work, "import/mod.hlo",
              import_mod_uri, sizeof(import_mod_uri));
    char *import_main_text = read_file(import_main_path);
    char *escaped_main = malloc(strlen(import_main_text) * 2 + 1);
    if (!escaped_main) fail("out of memory");
    size_t escaped_len = 0;
    for (const char *p = import_main_text; *p; p++) {
        if (*p == '\n') { escaped_main[escaped_len++] = '\\'; escaped_main[escaped_len++] = 'n'; }
        else if (*p == '"') { escaped_main[escaped_len++] = '\\'; escaped_main[escaped_len++] = '"'; }
        else escaped_main[escaped_len++] = *p;
    }
    escaped_main[escaped_len] = '\0';
    send_did_open(&client, import_main_uri, 1, escaped_main);
    send_did_open(&client, import_mod_uri, 1, "pub func value() -> int { false; }\\n");
    messages = wait_messages(&client, 240);
    require_contains(&messages, import_mod_uri, "imported diagnostic URI");
    require_contains(&messages, "\"version\":1", "imported diagnostic version");
    require_contains(&messages, "type mismatch: expected int, got bool", "imported diagnostic message");
    require_no_contains(&messages, "missing main function", "module is not treated as entry");
    message_free_all(&messages);

    send_did_change(&client, import_mod_uri, 2, "pub func value() -> int { 7; }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, import_mod_uri, "fixed import URI");
    require_contains(&messages, "\"version\":2", "fixed import version");
    require_contains(&messages, "\"diagnostics\":[]", "fixed import cleared");
    message_free_all(&messages);

    send_did_change(&client, import_mod_uri, 3, "pub func value() -> int { false; }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "type mismatch: expected int, got bool", "closed import diagnostic");
    message_free_all(&messages);
    send_did_close(&client, import_mod_uri);
    messages = wait_messages(&client, 220);
    require_contains(&messages, import_mod_uri, "closed import URI");
    require_contains(&messages, "\"diagnostics\":[]", "closed import diagnostics cleared");
    require_no_contains(&messages, "missing main function", "closed module stays valid on disk");
    message_free_all(&messages);

    /* Closing a root clears its diagnostics too. */
    send_did_change(&client, import_main_uri, 2, "func main() { if 3 { } }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, import_main_uri, "broken root URI");
    require_contains(&messages, "expected bool, got int", "broken root diagnostic");
    message_free_all(&messages);
    send_did_close(&client, import_main_uri);
    messages = wait_messages(&client, 220);
    require_contains(&messages, import_main_uri, "closed root URI");
    require_contains(&messages, "\"diagnostics\":[]", "closed root cleared");
    message_free_all(&messages);

    /* An unopened import error is published under the imported file URI, then
       cleared when the import disappears from the open root. */
    char disk_main_path[512], disk_main_uri[512], disk_bad_uri[512], scratch[512];
    make_path(disk_main_path, sizeof(disk_main_path), work, "disk/main.hlo",
              disk_main_uri, sizeof(disk_main_uri));
    snprintf(disk_bad_uri, sizeof(disk_bad_uri), "file://%s/disk/bad.hlo", work);
    char *disk_main_text = read_file(disk_main_path);
    char *escaped_disk = malloc(strlen(disk_main_text) * 2 + 1);
    if (!escaped_disk) fail("out of memory");
    escaped_len = 0;
    for (const char *p = disk_main_text; *p; p++) {
        if (*p == '\n') { escaped_disk[escaped_len++] = '\\'; escaped_disk[escaped_len++] = 'n'; }
        else if (*p == '"') { escaped_disk[escaped_len++] = '\\'; escaped_disk[escaped_len++] = '"'; }
        else escaped_disk[escaped_len++] = *p;
    }
    escaped_disk[escaped_len] = '\0';
    send_did_open(&client, disk_main_uri, 1, escaped_disk);
    messages = wait_messages(&client, 240);
    require_contains(&messages, disk_bad_uri, "unopened import URI");
    require_contains(&messages, "type mismatch: expected int, got bool", "unopened import diagnostic");
    message_free_all(&messages);
    send_did_change(&client, disk_main_uri, 2, "func main() { }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, disk_bad_uri, "removed import URI cleared");
    require_contains(&messages, "\"diagnostics\":[]", "removed import cleared");
    message_free_all(&messages);

    /* Missing and cyclic imports are diagnostics, not server failures. */
    make_path(disk_main_path, sizeof(disk_main_path), work, "missing.hlo",
              disk_main_uri, sizeof(disk_main_uri));
    send_did_open(&client, disk_main_uri, 1, "import \\\"./nope.hlo\\\";\\nfunc main() {}\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "cannot open imported source file", "missing import diagnostic");
    require_contains(&messages, disk_main_uri, "missing import importer URI");
    message_free_all(&messages);
    for (int round = 0; round < 2; round++) {
        send_did_change(&client, disk_main_uri, 2 + round, "import \\\"./nope.hlo\\\";\\nfunc main() {}\\n");
        messages = wait_messages(&client, 140);
        require_contains(&messages, "cannot open imported source file", "repeated missing import");
        message_free_all(&messages);
    }
    send_did_change(&client, disk_main_uri, 5, "func main() {}\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, "\"diagnostics\":[]", "missing import fixed");
    message_free_all(&messages);
    send_did_close(&client, disk_main_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);

    char cycle_uri[512];
    make_path(scratch, sizeof(scratch), work, "cycle/a.hlo", cycle_uri, sizeof(cycle_uri));
    char *cycle_text = read_file(scratch);
    char *escaped_cycle = malloc(strlen(cycle_text) * 2 + 1);
    if (!escaped_cycle) fail("out of memory");
    escaped_len = 0;
    for (const char *p = cycle_text; *p; p++) {
        if (*p == '\n') { escaped_cycle[escaped_len++] = '\\'; escaped_cycle[escaped_len++] = 'n'; }
        else if (*p == '"') { escaped_cycle[escaped_len++] = '\\'; escaped_cycle[escaped_len++] = '"'; }
        else escaped_cycle[escaped_len++] = *p;
    }
    escaped_cycle[escaped_len] = '\0';
    send_did_open(&client, cycle_uri, 1, escaped_cycle);
    messages = wait_messages(&client, 240);
    require_contains(&messages, "import cycle detected", "cycle diagnostic");
    require_contains(&messages, "cycle/b.hlo", "cycle imported file URI");
    message_free_all(&messages);
    send_did_close(&client, cycle_uri);
    messages = wait_messages(&client, 120);
    require_contains(&messages, "cycle/b.hlo", "cycle diagnostic cleared");
    message_free_all(&messages);

    /* Workspace folders keep separate overlays and diagnostics. */
    char ws1_uri[512], ws2_uri[512];
    make_path(scratch, sizeof(scratch), work, "ws1/main.hlo", ws1_uri, sizeof(ws1_uri));
    make_path(scratch, sizeof(scratch), work, "ws2/main.hlo", ws2_uri, sizeof(ws2_uri));
    send_did_open(&client, ws1_uri, 1, "func main() { if 3 { } }\\n");
    send_did_open(&client, ws2_uri, 1, "func main() { val x: int = true; }\\n");
    messages = wait_messages(&client, 240);
    require_contains(&messages, ws1_uri, "workspace one diagnostic URI");
    require_contains(&messages, "expected bool, got int", "workspace one diagnostic");
    require_contains(&messages, ws2_uri, "workspace two diagnostic URI");
    require_contains(&messages, "expected int, got bool", "workspace two diagnostic");
    message_free_all(&messages);

    send_did_change(&client, ws1_uri, 2, "func main() { }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, ws1_uri, "workspace one fixed URI");
    require_contains(&messages, "\"diagnostics\":[]", "workspace one fixed");
    require_no_contains(&messages, ws2_uri, "workspace two untouched");
    message_free_all(&messages);
    send_did_change(&client, ws2_uri, 2, "func main() { }\\n");
    messages = wait_messages(&client, 220);
    require_contains(&messages, ws2_uri, "workspace two fixed URI");
    require_contains(&messages, "\"diagnostics\":[]", "workspace two fixed");
    message_free_all(&messages);

    /* Unsupported non-file URIs are rejected without disturbing the session. */
    send_did_open(&client, "untitled:scratch", 1, "func main() { if 3 { } }");
    messages = wait_messages(&client, 120);
    require(messages.count == 0, "non-file document URI should be ignored");
    message_free_all(&messages);

    send_did_close(&client, ws1_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);
    send_did_close(&client, ws2_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);

    /* Closing the last root clears its own and unopened imported diagnostics. */
    send_did_close(&client, single_uri);
    messages = wait_messages(&client, 120);
    message_free_all(&messages);
    char last_main_path[512], last_main_uri[512], last_bad_uri[512];
    make_path(last_main_path, sizeof(last_main_path), work, "disk/main.hlo",
              last_main_uri, sizeof(last_main_uri));
    snprintf(last_bad_uri, sizeof(last_bad_uri), "file://%s/disk/bad.hlo", work);
    send_did_open(&client, last_main_uri, 3, escaped_disk);
    messages = wait_messages(&client, 240);
    require_contains(&messages, last_bad_uri, "last root imported URI");
    require_contains(&messages, "type mismatch: expected int, got bool",
                     "last root imported diagnostic");
    message_free_all(&messages);
    send_did_close(&client, last_main_uri);
    messages = wait_messages(&client, 220);
    char root_clear[700], imported_clear[700];
    snprintf(root_clear, sizeof(root_clear),
             "\"uri\":\"%s\",\"diagnostics\":[]", last_main_uri);
    snprintf(imported_clear, sizeof(imported_clear),
             "\"uri\":\"%s\",\"diagnostics\":[]", last_bad_uri);
    require_contains(&messages, root_clear, "last root cleared");
    require_contains(&messages, imported_clear, "last root imported diagnostic cleared");
    message_free_all(&messages);

    send_text(&client, "{\"jsonrpc\":\"2.0\",\"id\":50,\"method\":\"shutdown\",\"params\":null}");
    messages = wait_messages(&client, 120);
    require_contains(&messages, "\"id\":50", "shutdown id");
    require_contains(&messages, "\"result\":null", "shutdown result");
    message_free_all(&messages);
    send_text(&client, "{\"jsonrpc\":\"2.0\",\"method\":\"exit\"}");

    int status = 0;
    if (waitpid(client.pid, &status, 0) < 0) fail("waitpid failed");
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        fail("FAIL: server did not exit cleanly after shutdown (status %d)", status);
    close(client.to_server);
    close(client.from_server);
    free(client.buffer);
    free(import_main_text);
    free(escaped_main);
    free(disk_main_text);
    free(escaped_disk);
    free(cycle_text);
    free(escaped_cycle);

    /* An unterminated oversized header is rejected without waiting for EOF. */
    Client limited;
    start_client(&limited, compiler);
    const char *oversized_prefix = "Content-Length: 5\r\nX-Padding: ";
    write_all(limited.to_server, oversized_prefix, strlen(oversized_prefix));
    char oversized[5000];
    memset(oversized, 'A', sizeof(oversized));
    write_maybe_closed(limited.to_server, oversized, sizeof(oversized));
    int limited_status = 0;
    if (!wait_exit_timeout(&limited, 1000, &limited_status)) {
        kill(limited.pid, SIGKILL);
        waitpid(limited.pid, &limited_status, 0);
        fail("FAIL: server accepted an unbounded unterminated header");
    }
    if (!WIFEXITED(limited_status) || WEXITSTATUS(limited_status) == 0)
        fail("FAIL: oversized header did not fail the server");
    close(limited.to_server);
    close(limited.from_server);
    free(limited.buffer);
    printf("PASS: LSP stdio framing, versions, overlays, UTF-16 positions, stale clearing, and bounded headers\n");
    return 0;
}
