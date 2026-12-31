#include "helio_rt.h"
#include "helio.h"

#include <stdarg.h>

#ifdef HELIO_HOSTED
static Buffer *codegen_output;

void h_compiler_codegen_emit(HString text) {
    if (!codegen_output) h_fail("internal error: missing codegen output buffer");
    if (text.len) h_buffer_push((HBuffer *)codegen_output, text.data, text.len);
}

void h_compiler_codegen_line(int64_t indent, HString text) {
    if (!codegen_output) h_fail("internal error: missing codegen output buffer");
    if (indent < 0 || indent > 4096) h_fail("internal error: invalid codegen indent");
    static const char spaces[] = "    ";
    for (int64_t i = 0; i < indent; i++)
        h_buffer_push((HBuffer *)codegen_output, spaces, 4);
    if (text.len) h_buffer_push((HBuffer *)codegen_output, text.data, text.len);
    h_buffer_push((HBuffer *)codegen_output, "\n", 1);
}

void h_f_codegen_program(int64_t program);

void generate(Program *program, Buffer *output) {
    if (codegen_output) h_fail("internal error: nested codegen session");
    if (!program) h_fail("internal error: missing program");
    codegen_output = output;
    h_f_codegen_program(host_handle((void *)program, HANDLE_PROGRAM));
    codegen_output = NULL;
}
#else

typedef struct ArenaScope {
    const char *scope_name;
    Symbol *scope_symbol;
    struct ArenaScope *outer;
    enum { CLEAN_LEXICAL, CLEAN_OWNER, CLEAN_FUNCTION, CLEAN_ITERATION, CLEAN_STREAM } cleanup;
    Node *iteration;
} ArenaScope;

static const char function_text[] = "h_function_text";
static const char result_text[] = "h_result_text";
static const char result_owned[] = "h_result_owned";

typedef struct {
    const char *exit_label, *step_label;
    bool breaks, continues;
    ArenaScope *arena_boundary;
} Loop;

typedef struct {
    Program *program;
    Buffer *out;
    unsigned indent;
    Loop *loop;
    ArenaScope *cg_arena;
    Function *cg_function;
} Code;

static void line(Code *code, const char *pattern, ...) {
    va_list args, copy;
    va_start(args, pattern);
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, pattern, copy);
    va_end(copy);
    if (length < 0) h_fail("formatting failed");
    char *content = h_allocate((size_t)length);
    vsnprintf(content, (size_t)length + 1, pattern, args);
    va_end(args);
    append(code->out, "%*s%s\n", (int)(code->indent * 4), "", content);
}

#ifdef HELIO_HOSTED
HString h_f_emit_type(int64_t kind, HString name, int64_t id);
#endif

static void return_name_parts(Buffer *out, Type *shape) {
    if (record_get_kind(shape) != T_TUPLE) {
        append(out, "%c", record_get_kind(shape) == T_INT ? 'i' :
                          record_get_kind(shape) == T_FLOAT ? 'f' :
                          record_get_kind(shape) == T_STRING ? 's' : 'b');
        return;
    }
    unsigned count = 0;
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) count++;
    append(out, "g%u_", count);
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) {
        return_name_parts(out, record_get_type(part));
        append(out, "_");
    }
    append(out, "e");
}

static const char *return_name(Type *shape) {
    Buffer out = {0};
    append(&out, "h_return_");
    return_name_parts(&out, shape);
    return out.data;
}

static const char *c_type(Type *type) {
    if (record_get_kind(type) == T_TUPLE) return return_name(type);
#ifdef HELIO_HOSTED
    const char *name = record_get_kind(type) == T_STRUCT ? record_get_name(type).data : "";
    size_t length = record_get_kind(type) == T_STRUCT ? record_get_name(type).len : 0;
    return h_f_emit_type(record_get_kind(type), h_string(name, length), record_get_id(type)).data;
#else
    static const char *names[] = {"void", "int64_t", "double", "bool", "HString"};
    if (type->kind < T_ARRAY) return names[type->kind];
    if (type->kind == T_STRUCT)
        return format("h_t_%.*s_%u", (int)type->name.len, type->name.data, type->id);
    if (type->kind == T_ENUM) return format("h_enum_%u", type->id);
    if (type->kind == T_ARENA || type->kind == T_OWNER) return "HArena *";
    if (type->kind == T_STREAM) return "HStream *";
    if (type->kind == T_OWNED || type->kind == T_VIEW) return "HView";
    if (type->kind == T_OPTION || type->kind == T_RESULT) return format("h_tagged_%u", type->id);
    return format("h_array_%u", type->id);
#endif
}

static const char *function_name(Function *function) {
    if (record_get_native(function)) return record_get_native(function);
    if (record_get_template(function)) {
        if (record_get_module(function) && record_get_next(record_get_module(function)))
            return format("h_m_%s_f_%.*s__spec_%u", record_get_alias(record_get_module(function)),
                          (int)record_get_name(function).len, record_get_name(function).data, record_get_specialization_id(function));
        return format("h_f_%.*s__spec_%u", (int)record_get_name(function).len, record_get_name(function).data,
                      record_get_specialization_id(function));
    }
    if (record_get_module(function) && record_get_next(record_get_module(function)))
        return format("h_m_%s_f_%.*s", record_get_alias(record_get_module(function)), (int)record_get_name(function).len, record_get_name(function).data);
    return format("h_f_%.*s", (int)record_get_name(function).len, record_get_name(function).data);
}

static const char *symbol_name(Symbol *symbol) {
    return format("h_v_%.*s_%u", (int)record_get_name(symbol).len, record_get_name(symbol).data, record_get_id(symbol));
}

/* A lexical arena wins.  Otherwise the checker associates temporary text in a
   capability-taking function with the innermost visible arena parameter. */
static const char *text_arena(Code *code) {
    for (ArenaScope *a = code->cg_arena; a; a = a->outer)
        if (a->cleanup == CLEAN_LEXICAL) return a->scope_name;
    for (Symbol *symbol = record_get_symbols(code->cg_function); symbol; symbol = record_get_next(symbol))
        if (record_get_kind(record_get_type(symbol)) == T_ARENA) return symbol_name(symbol);
    return NULL;
}

static const char *field_name(Span name) {
    return format("h_m_%.*s", (int)name.len, name.data);
}

static const char *temp(Code *code) {
    return format("h_tmp_%u", record_bump_temp_id(code->program));
}

static const char *save(Code *code, Type *type, const char *expression) {
    const char *name = temp(code);
    line(code, "%s %s = %s;", c_type(type), name, expression);
    return name;
}

static const char *quoted(const char *data, size_t len) {
    Buffer out = {0};
    append(&out, "\"");
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)data[i];
        if (ch == '\\' || ch == '"') append(&out, "\\%c", ch);
        else if (ch >= ' ' && ch <= '~' && ch != '?') append(&out, "%c", ch);
        else append(&out, "\\%03o", (unsigned)ch);
    }
    append(&out, "\"");
    return out.data;
}

static const char *trap(Code *code, Span span, const char *message) {
    const char *rendered = diagnostic(code->program, span, message);
    return quoted(rendered, strlen(rendered));
}

static const char *string_literal(Span span, bool delimited) {
    if (delimited) {
        span.data++;
        span.len -= 2;
    }
    char *data = h_allocate(span.len);
    size_t len = 0;
    for (size_t i = 0; i < span.len; i++) {
        char ch = span.data[i];
        if (ch == '\\') {
            ch = span.data[++i];
            switch (ch) {
            case 'n': ch = '\n'; break;
            case 'r': ch = '\r'; break;
            case 't': ch = '\t'; break;
            case '0': ch = 0; break;
            }
        }
        data[len++] = ch;
    }
    return format("h_string(%s, %zu)", quoted(data, len), len);
}

static const char *expression(Code *code, Node *node);
static void statement(Code *code, Node *node);
static void teardown(Code *code, ArenaScope *boundary);

static const char *freeze(Code *code, Node *node) {
    const char *result = expression(code, node);
    return save(code, record_get_type(node), result);
}

static bool owns_arena(Type *type) {
    return record_get_kind(type) == T_OWNER || record_get_owner_field(type);
}

static const char *owner_slot(Type *type, const char *value) {
    return record_get_owner_field(type) ? format("(%s).%s", value, field_name(record_get_name(record_get_owner_field(type)))) : value;
}

static void discard(Code *code, Node *node) {
    if (record_get_type(node) && owns_arena(record_get_type(node))) {
        if (record_get_kind(node) != N_NAME) line(code, "h_arena_destroy(%s);", owner_slot(record_get_type(node), expression(code, node)));
        return;
    }
    const char *result = expression(code, node);
    if (result) line(code, "(void)(%s);", result);
}

static void track_owner(Code *code, const char *name, Symbol *symbol) {
    ArenaScope *scope = allocate(sizeof(*scope));
    *scope = (ArenaScope){name, symbol, code->cg_arena, CLEAN_OWNER, NULL};
    code->cg_arena = scope;
}

static void block(Code *code, Node *node, const char *result, bool returns) {
    ArenaScope *boundary = node == record_get_body(code->cg_function) ? NULL : code->cg_arena;
    for (Node *item = record_get_a(node); item; item = record_get_next(item)) {
        statement(code, item);
        if (record_get_stops(item)) {
            code->cg_arena = boundary;
            return;
        }
    }
    if (record_get_b(node)) {
        if (record_get_stops(record_get_b(node)) || (!result && !returns)) {
            discard(code, record_get_b(node));
        } else {
            const char *value = expression(code, record_get_b(node));
            if (returns) {
                if (code->cg_arena) value = save(code, record_get_type(record_get_b(node)), value);
                teardown(code, NULL);
                line(code, "return %s;", value);
            } else line(code, "%s = %s;", result, value);
        }
    }
    if (!returns && !record_get_stops(node)) teardown(code, boundary);
    code->cg_arena = boundary;
}

static void conditional(Code *code, Node *node, const char *result) {
    const char *condition = freeze(code, record_get_a(node));
    line(code, "if (%s) {", condition);
    code->indent++;
    block(code, record_get_b(node), result, false);
    code->indent--;
    if (record_get_c(node)) {
        line(code, "} else {");
        code->indent++;
        if (record_get_kind(record_get_c(node)) == N_BLOCK) block(code, record_get_c(node), result, false);
        else conditional(code, record_get_c(node), result);
        code->indent--;
    }
    line(code, "}");
}

static bool first_variant(Node *node) {
    return is(record_get_span(node), "some") || is(record_get_span(node), "ok");
}

static const char *variant_tag(Node *node) {
    return first_variant(node) ? "H_TAG_FIRST" : "H_TAG_SECOND";
}

static const char *variant_member(Node *node) {
    return first_variant(node) ? "first" : "second";
}

static const char *tag_constructor(Code *code, Node *node) {
    const char *type = c_type(record_get_type(node));
    const char *tag = variant_tag(node);
    if (!record_get_a(node)) return format("(%s){.tag = %s}", type, tag);
    const char *value = expression(code, record_get_a(node));
    return format("(%s){.tag = %s, .payload = {.%s = %s}}", type, tag, variant_member(node), value);
}

typedef struct MatchItem {
    Node *pattern;
    Node *arm;
    struct MatchItem *mi_next;
} MatchItem;

static Node *match_pattern_child(Node *pattern) {
    return record_get_kind(pattern) == N_ARM ? record_get_b(pattern) : record_get_a(pattern);
}

static void match_terminal(Code *code, MatchItem *item, const char *value, const char *result) {
    Node *pattern = item->pattern;
    if (record_get_symbol(pattern)) {
        const char *name = symbol_name(record_get_symbol(pattern));
        line(code, "const %s %s = %s.payload.%s;", c_type(record_get_type(record_get_symbol(pattern))), name,
             value, variant_member(pattern));
        line(code, "(void)%s;", name);
    }
    block(code, record_get_a(item->arm), result, false);
}

static void match_level(Code *code, MatchItem *items, const char *value, const char *result);

static void match_group(Code *code, MatchItem *items, const char *value, const char *result) {
    if (!items) return;
    if (!match_pattern_child(items->pattern)) {
        match_terminal(code, items, value, result);
        return;
    }
    MatchItem *children = NULL, **tail = &children;
    for (MatchItem *item = items; item; item = item->mi_next) {
        Node *nested = match_pattern_child(item->pattern);
        if (!nested) h_fail("internal error: mixed match pattern depth");
        MatchItem *entry = allocate(sizeof(*entry));
        *entry = (MatchItem){nested, item->arm, NULL};
        *tail = entry;
        tail = &entry->mi_next;
    }
    const char *payload = format("%s.payload.%s", value, variant_member(items->pattern));
    match_level(code, children, payload, result);
}

static void match_level(Code *code, MatchItem *items, const char *value, const char *result) {
    MatchItem *first = NULL, **first_tail = &first;
    MatchItem *second = NULL, **second_tail = &second;
    Node *first_pattern = NULL, *second_pattern = NULL;
    for (MatchItem *item = items; item; item = item->mi_next) {
        MatchItem *copy = allocate(sizeof(*copy));
        *copy = (MatchItem){item->pattern, item->arm, NULL};
        if (first_variant(item->pattern)) {
            *first_tail = copy; first_tail = &copy->mi_next;
            if (!first_pattern) first_pattern = item->pattern;
        } else {
            *second_tail = copy; second_tail = &copy->mi_next;
            if (!second_pattern) second_pattern = item->pattern;
        }
    }
    line(code, "if (%s.tag == %s) {", value, variant_tag(first_pattern ? first_pattern : second_pattern));
    code->indent++;
    match_group(code, first, value, result);
    code->indent--;
    line(code, "} else {");
    code->indent++;
    match_group(code, second, value, result);
    code->indent--;
    line(code, "}");
}

static void match(Code *code, Node *node, const char *result) {
    const char *subject = freeze(code, record_get_a(node));
    if (record_get_kind(record_get_type(record_get_a(node))) == T_ENUM) {
        Type *type = record_get_type(record_get_a(node));
        bool first = true;
        Node *arm = record_get_b(node);
        while (arm) {
            bool last = !record_get_next(arm);
            if (first && last) {
                line(code, "(void)%s;", subject);
                block(code, record_get_a(arm), result, false);
                return;
            }
            if (last)
                line(code, "else {");
            else
                line(code, "%s (%s == H_ENUM_%u_%.*s) {", first ? "if" : "else if",
                     subject, record_get_id(type), (int)record_get_span(arm).len, record_get_span(arm).data);
            code->indent++;
            block(code, record_get_a(arm), result, false);
            code->indent--;
            line(code, "}");
            first = false;
            arm = record_get_next(arm);
        }
        return;
    }
    MatchItem *items = NULL, **tail = &items;
    for (Node *arm = record_get_b(node); arm; arm = record_get_next(arm)) {
        MatchItem *item = allocate(sizeof(*item));
        *item = (MatchItem){arm, arm, NULL};
        *tail = item;
        tail = &item->mi_next;
    }
    match_level(code, items, subject, result);
}

#ifdef HELIO_HOSTED
HString h_f_emit_binary(HString op, int64_t type, HString left, HString right, HString message,
                        HString arena);
HString h_f_emit_unit(HString types, HString declarations, HString functions, bool entry_int,
                      bool internal, bool math);
HString h_f_emit_interpolation_part(int64_t kind, HString value, HString storage);
HString h_f_emit_interpolation(HString parts, int64_t count, HString arena);
HString h_f_emit_memory_call(HString name, HString first, HString second, HString third,
                             HString element, HString message);
#endif

static const char *storage_destination(Code *code, Node *node) {
    // Explicit constructors already carry their destination as a source operand.
    if (record_get_collection_form(node) == COLLECTION_EXPLICIT) return NULL;
    if (record_get_placement(node) == STORAGE_EXPLICIT) return text_arena(code);
    if (record_get_placement(node) == STORAGE_RESULT) return record_get_collection_form(node) == COLLECTION_NONE ? result_text : result_owned;
    if (record_get_placement(node) == STORAGE_ITERATION) {
        for (ArenaScope *scope = code->cg_arena; scope; scope = scope->outer)
            if (scope->iteration == record_get_storage_iteration(node)) return scope->scope_name;
        h_fail("internal error: missing iteration storage");
    }
    return record_get_placement(node) == STORAGE_FUNCTION ? function_text : NULL;
}

static Field *error_field(Type *result_type, const char *name) {
    for (Field *field = record_get_fields(record_get_failure(result_type)); field; field = record_get_next(field))
        if (strlen(name) == record_get_name(field).len && memcmp(name, record_get_name(field).data, record_get_name(field).len) == 0)
            return field;
    h_fail("internal error: unexpected I/O error field layout");
    return NULL;
}

static const char *tagged_error_from_status(Type *result_type, const char *status) {
    Buffer init = {0};
    Field *operation = error_field(result_type, "operation");
    Field *kind = error_field(result_type, "kind");
    Field *message = error_field(result_type, "message");
    append(&init, ".%s = %s.operation, .%s = %s.kind, .%s = %s.message",
           field_name(record_get_name(operation)), status, field_name(record_get_name(kind)), status,
           field_name(record_get_name(message)), status);
    return format("(%s){.tag = H_TAG_SECOND, .payload = {.second = (%s){ %s }}}",
                  c_type(result_type), c_type(record_get_failure(result_type)), init.data);
}

static bool has_stream_scope(Code *code) {
    for (ArenaScope *scope = code->cg_arena; scope; scope = scope->outer)
        if (scope->cleanup == CLEAN_STREAM) return true;
    return false;
}

static void return_teardown(Code *code, const char *value, Type *value_type) {
    if (!has_stream_scope(code)) {
        teardown(code, NULL);
        return;
    }
    if (!value || !value_type || record_get_kind(value_type) != T_RESULT ||
        record_get_kind(record_get_failure(value_type)) != T_STRUCT)
        h_fail("internal error: stream early exit requires a result error");
    const char *destination = record_get_result_arena(code->cg_function) ? result_text : NULL;
    const char *closed = temp(code);
    line(code, "HStreamStatus %s = h_stream_status_ok();", closed);
    for (ArenaScope *scope = code->cg_arena; scope; scope = scope->outer) {
        if (scope->cleanup == CLEAN_STREAM) {
            const char *next = temp(code);
            line(code, "HStreamStatus %s = h_stream_close_result_in(%s, %s);",
                 next, destination ? destination : "NULL", scope->scope_name);
            line(code, "%s = h_stream_combine(%s, %s, %s);", closed,
                 destination ? destination : "NULL", closed, next);
        } else if (scope->cleanup != CLEAN_LEXICAL ||
                   (!record_get_borrow_source(scope->scope_symbol) && !record_get_moved(scope->scope_symbol))) {
            line(code, "h_arena_destroy(%s);", scope->scope_name);
        }
    }
    line(code, "if (!%s.ok) {", closed);
    code->indent++;
    line(code, "if (%s.tag == H_TAG_SECOND) {", value);
    code->indent++;
    Field *op = error_field(value_type, "operation");
    Field *kind = error_field(value_type, "kind");
    Field *msg = error_field(value_type, "message");
    line(code, "%s = h_stream_merge_body(%s, %s, true, %s.payload.second.%s, %s.payload.second.%s, %s.payload.second.%s);",
         closed, destination ? destination : "NULL", closed, value, field_name(record_get_name(op)),
         value, field_name(record_get_name(kind)), value, field_name(record_get_name(msg)));
    code->indent--;
    line(code, "}");
    line(code, "%s = %s;", value, tagged_error_from_status(value_type, closed));
    code->indent--;
    line(code, "}");
}

static const char *stream_scope(Code *code, Node *node) {
    const char *destination = storage_destination(code, node);
    const char *path = freeze(code, record_get_a(node));
    const char *result = save(code, record_get_type(node), "{0}");
    const char *open = temp(code);
    const char *opener = record_get_op(node) == 1 ? "h_stream_open_read_result_in" :
                         record_get_op(node) == 2 ? "h_stream_open_write_result_in" :
                                         "h_stream_open_append_result_in";
    line(code, "HStreamStatus %s = %s(%s, %s);", open, opener,
         destination ? destination : "NULL", path);
    line(code, "if (!%s.ok) {", open);
    code->indent++;
    line(code, "%s = %s;", result, tagged_error_from_status(record_get_type(node), open));
    code->indent--;
    line(code, "} else {");
    code->indent++;
    const char *name = symbol_name(record_get_symbol(node));
    line(code, "%s %s = %s.stream;", c_type(record_get_type(record_get_symbol(node))), name, open);
    line(code, "(void)%s;", name);
    ArenaScope stream = {.scope_name = name, .scope_symbol = record_get_symbol(node), .outer = code->cg_arena,
                         .cleanup = CLEAN_STREAM};
    code->cg_arena = &stream;
    block(code, record_get_b(node), NULL, false);
    code->cg_arena = stream.outer;
    const char *close = temp(code);
    line(code, "HStreamStatus %s = h_stream_close_result_in(%s, %s);", close,
         destination ? destination : "NULL", name);
    line(code, "if (%s.ok) {", close);
    code->indent++;
    line(code, "%s = (%s){.tag = H_TAG_FIRST, .payload = {.first = true}};",
         result, c_type(record_get_type(node)));
    code->indent--;
    line(code, "} else {");
    code->indent++;
    line(code, "%s = %s;", result, tagged_error_from_status(record_get_type(node), close));
    code->indent--;
    line(code, "}");
    code->indent--;
    line(code, "}");
    return result;
}

static const char *binary(Code *code, Node *node, int op, Type *type,
                          const char *left, const char *right) {
    Span span = record_get_span(node);
    bool arithmetic = op == '+' || op == '-' || op == '*' || op == '/' || op == '%';
    if (record_get_kind(type) == T_INT && (op == SHL || op == SHR))
        return format("h_%s(%s, %s, %s)", op == SHL ? "shl" : "shr", left, right,
                      trap(code, span, op == SHL ? "integer overflow or invalid shift count" : "invalid shift count"));
    const char *message = record_get_kind(type) == T_INT && arithmetic ?
        trap(code, span, op == '/' || op == '%' ? "integer division by zero or overflow" : "integer overflow") : "";
    const char *operator = spelling(op);
    const char *arena = storage_destination(code, node);
#ifdef HELIO_HOSTED
    return h_f_emit_binary(h_string(operator, strlen(operator)), record_get_kind(type),
        h_string(left, strlen(left)), h_string(right, strlen(right)),
        h_string(message, strlen(message)),
        h_string(arena ? arena : "", arena ? strlen(arena) : 0)).data;
#else
    if (type->kind == T_INT && arithmetic) {
        const char *helper = op == '+' ? "add" : op == '-' ? "sub" : op == '*' ? "mul" :
                             op == '/' ? "div" : "mod";
        return format("h_%s(%s, %s, %s)", helper, left, right, message);
    }
    if (type->kind == T_STRING) {
        if (op == '+') return arena ? format("h_concat_in(%s, %s, %s)", arena, left, right) :
            format("h_concat(%s, %s)", left, right);
        return format("(h_compare(%s, %s) %s 0)", left, right, operator);
    }
    return format("(%s %s %s)", left, operator, right);
#endif
}

static const char *index_expression(Code *code, Node *node, const char *array) {
    const char *index = expression(code, record_get_b(node));
    const char *message = trap(code, record_get_span(node), "array index out of bounds");
    return format("(%s).items[h_index(%s, %" PRId64 ", %s)]",
                  array, index, record_get_length(record_get_type(record_get_a(node))), message);
}

static const char *place_in(Code *code, Node *node, const char **arena) {
    if (record_get_kind(node) == N_NAME) return symbol_name(record_get_symbol(node));
    const char *base = place_in(code, record_get_a(node), arena);
    if (record_get_kind(node) == N_FIELD) return format("(%s).%s", base, field_name(record_get_span(node)));
    if (record_get_kind(record_get_type(record_get_a(node))) == T_OWNED) {
        base = save(code, record_get_type(record_get_a(node)), base);
        if (arena) *arena = format("%s.arena", base);
        const char *index = freeze(code, record_get_b(node));
        const char *address = temp(code);
        line(code, "%s *%s = h_owned_at(%s, %s, %s);", c_type(record_get_type(node)), address, base, index,
             trap(code, record_get_span(node), "owned index out of bounds"));
        return format("*%s", address);
    }
    const char *selected = index_expression(code, node, base);
    const char *address = temp(code);
    line(code, "%s *%s = &(%s);", c_type(record_get_type(node)), address, selected);
    return format("*%s", address);
}

static const char *place(Code *code, Node *node) {
    return place_in(code, node, NULL);
}

static void copy_text(Code *code, Type *type, const char *slot, const char *destination);

static const char *memory_call(Code *code, Node *node, const char *name) {
    bool allocates = strcmp(name, "h_arena_fill") == 0;
    bool automatic = record_get_collection_form(node) == COLLECTION_AUTOMATIC;
    const char *first = automatic ? storage_destination(code, node) : freeze(code, record_get_a(node));
    Node *offset = automatic ? record_get_a(node) : record_get_next(record_get_a(node));
    bool full = !allocates && record_get_a(node) && !record_get_next(record_get_a(node));
    const char *second;
    const char *third;
    if (full) {
        second = "0";
        third = format("((int64_t)(%s).len)", first);
    } else {
        second = freeze(code, offset);
        third = freeze(code, record_get_next(offset));
    }
    if (allocates) copy_text(code, record_get_type(record_get_next(offset)), third, first);
    const char *element = allocates ? c_type(record_get_element(record_get_type(node))) : "";
    const char *message = trap(code, record_get_span(node),
        allocates ? "invalid arena allocation count" : "view slice out of bounds");
#ifdef HELIO_HOSTED
    const char *invocation = h_f_emit_memory_call(h_string(name, strlen(name)),
        h_string(first, strlen(first)), h_string(second, strlen(second)), h_string(third, strlen(third)),
        h_string(element, strlen(element)), h_string(message, strlen(message))).data;
#else
    const char *invocation = allocates ?
        format("%s(%s, %s, &%s, sizeof(%s), %s)",
               name, first, second, third, element, message) :
        format("%s(%s, %s, %s, %s)", name, first, second, third, message);
#endif
    return save(code, record_get_type(node), invocation);
}

static const char *call(Code *code, Node *node) {
    Buffer args = {0};
    const char *destination = storage_destination(code, node);
    const char *name = function_name(record_get_function(node));
    if (record_get_math_private(record_get_function(node))) {
        line(code, "%s(%s);", name, trap(code, record_get_span(node), "isqrt requires a nonnegative integer"));
        return NULL;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_abs_int") == 0) {
        const char *value = freeze(code, record_arguments_get(node, 0));
        return save(code, record_get_type(node), format("h_abs_int(%s, %s)", value,
            trap(code, record_get_span(node), "integer overflow")));
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_isqrt") == 0) {
        const char *value = freeze(code, record_arguments_get(node, 0));
        return save(code, record_get_type(node), format("h_isqrt(%s, %s)", value,
            trap(code, record_get_span(node), "isqrt requires a nonnegative integer")));
    }
    if (record_get_native(record_get_function(node)) && (strcmp(name, "h_arena_fill") == 0 || strcmp(name, "h_view_slice") == 0))
        return memory_call(code, node, name);
    if (record_get_collection_form(node) == COLLECTION_AUTOMATIC) {
        const char *capacity = record_get_a(node) ? freeze(code, record_get_a(node)) : NULL;
        return save(code, record_get_type(node), capacity ? format("%s(%s, %s)", name, destination, capacity) :
                                                 format("%s(%s)", name, destination));
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_array_capacity") == 0)
        return format("((int64_t)%s.capacity)", freeze(code, record_get_a(node)));
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_array_push") == 0) {
        const char *item = freeze(code, record_get_next(record_get_a(node)));
        if (record_get_contains_text(record_get_type(record_get_next(record_get_a(node)))))
            copy_text(code, record_get_type(record_get_next(record_get_a(node))), item, format("%s.arena", place(code, record_get_a(node))));
        line(code, "h_array_push(&%s, &%s, %s);", place(code, record_get_a(node)), item,
             trap(code, record_get_span(node), "array capacity overflow"));
        return NULL;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_array_pop") == 0) {
        const char *result = temp(code);
        line(code, "%s %s;", c_type(record_get_type(node)), result);
        line(code, "h_array_pop(&%s, &%s, %s);", place(code, record_get_a(node)), result,
             trap(code, record_get_span(node), "cannot pop an empty array"));
        return result;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_arena_relocate") == 0) {
        const char *source = freeze(code, record_get_a(node));
        const char *destination = freeze(code, record_get_next(record_get_a(node)));
        line(code, "h_arena_relocate(%s, %s);", source, destination);
        return NULL;
    }
    if (record_get_native(record_get_function(node)) &&
        (strcmp(name, "h_stream_read_line_result") == 0 ||
         strcmp(name, "h_stream_write_result") == 0 ||
         strcmp(name, "h_stream_close_result") == 0)) {
        const char *stream = freeze(code, record_arguments_get(node, 0));
        const char *text = strcmp(name, "h_stream_write_result") == 0 ?
                           freeze(code, record_arguments_get(node, 1)) : NULL;
        const char *destination = storage_destination(code, node);
        const char *status = temp(code);
        if (strcmp(name, "h_stream_write_result") == 0)
            line(code, "HStreamStatus %s = h_stream_write_result_in(%s, %s, %s);",
                 status, destination ? destination : "NULL", stream, text);
        else if (strcmp(name, "h_stream_close_result") == 0)
            line(code, "HStreamStatus %s = h_stream_close_result_in(%s, %s);",
                 status, destination ? destination : "NULL", stream);
        else
            line(code, "HStreamStatus %s = h_stream_read_line_result_in(%s, %s);",
                 status, destination ? destination : "NULL", stream);
        const char *result = save(code, record_get_type(node), "{0}");
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, status);
        line(code, "if (%s.ok) {", status);
        code->indent++;
        if (strcmp(name, "h_stream_read_line_result") == 0) {
            Type *option = record_get_element(record_get_type(node));
            line(code, "%s.payload.first = (%s){.tag = %s.line.ok ? H_TAG_FIRST : H_TAG_SECOND, .payload = {.first = %s.line.value}};",
                 result, c_type(option), status, status);
        } else if (strcmp(name, "h_stream_write_result") == 0) {
            line(code, "%s.payload.first = %s.written;", result, status);
        } else {
            line(code, "%s.payload.first = true;", result);
        }
        code->indent--;
        line(code, "} else {");
        code->indent++;
        line(code, "%s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))),
             format(".%s = %s.operation, .%s = %s.kind, .%s = %s.message",
                    field_name(record_get_name(error_field(record_get_type(node),"operation"))), status,
                    field_name(record_get_name(error_field(record_get_type(node),"kind"))), status,
                    field_name(record_get_name(error_field(record_get_type(node),"message"))), status));
        code->indent--;
        line(code, "}");
        return result;
    }
    if (record_get_native(record_get_function(node)) &&
        (strcmp(name, "h_read_file_result") == 0 || strcmp(name, "h_write_file_result") == 0)) {
        bool write = strcmp(name, "h_write_file_result") == 0;
        const char *first = freeze(code, record_arguments_get(node, 0));
        const char *second = write ? freeze(code, record_arguments_get(node, 1)) : NULL;
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        if (write) {
            if (destination)
                line(code, "HIoResult %s = h_write_file_result_in(%s, %s, %s);",
                     checked, destination, first, second);
            else line(code, "HIoResult %s = h_write_file_result(%s, %s);", checked, first, second);
        } else {
            if (destination)
                line(code, "HIoResult %s = h_read_file_result_in(%s, %s);",
                     checked, destination, first);
            else line(code, "HIoResult %s = h_read_file_result(%s);", checked, first);
        }
        Buffer error_init = {0};
        for (Field *field = record_get_fields(record_get_failure(record_get_type(node))); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "operation") ? "operation" :
                                 is(record_get_name(field), "kind") ? "kind" :
                                 is(record_get_name(field), "message") ? "message" : NULL;
            if (!source) h_fail("internal error: unexpected I/O error field");
            append(&error_init, "%s.%s = %s.%s", error_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "if (%s.ok) {", checked);
        if (write)
            line(code, "    %s.payload.first = %s.written;", result, checked);
        else
            line(code, "    %s.payload.first = %s.value;", result, checked);
        line(code, "} else {");
        line(code, "    %s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))), error_init.data);
        line(code, "}");
        return result;
    }
    if (record_get_native(record_get_function(node)) &&
        (strcmp(name, "h_text_byte_checked") == 0 || strcmp(name, "h_text_slice_checked") == 0 ||
         strcmp(name, "h_parse_int") == 0 || strcmp(name, "h_parse_float") == 0 ||
         strcmp(name, "h_read_line") == 0 || strcmp(name, "h_file_read_line") == 0)) {
        bool no_argument = strcmp(name, "h_read_line") == 0;
        const char *first = no_argument ? NULL : freeze(code, record_arguments_get(node, 0));
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        if (no_argument) {
            if (destination)
                line(code, "HCheckedString %s = h_read_line_in(%s);", checked, destination);
            else line(code, "HCheckedString %s = h_read_line();", checked);
        } else if (strcmp(name, "h_file_read_line") == 0) {
            if (destination)
                line(code, "HCheckedString %s = h_file_read_line_in(%s, %s);", checked, destination, first);
            else line(code, "HCheckedString %s = h_file_read_line(%s);", checked, first);
        } else if (strcmp(name, "h_text_byte_checked") == 0) {
            const char *second = freeze(code, record_arguments_get(node, 1));
            line(code, "HCheckedInt %s = h_text_byte_checked(%s, %s);", checked, first, second);
        } else if (strcmp(name, "h_text_slice_checked") == 0) {
            const char *second = freeze(code, record_arguments_get(node, 1));
            const char *third = freeze(code, record_arguments_get(node, 2));
            line(code, "HCheckedString %s = h_text_slice_checked(%s, %s, %s);", checked, first, second, third);
        } else if (strcmp(name, "h_parse_int") == 0) {
            line(code, "HCheckedInt %s = h_parse_int(%s);", checked, first);
        } else {
            line(code, "HCheckedFloat %s = h_parse_float(%s);", checked, first);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "%s.payload.first = %s.value;", result, checked);
        return result;
    }
    if (record_get_native(record_get_function(node)) &&
        (strcmp(name, "print") == 0 || strcmp(name, "println") == 0 ||
         strcmp(name, "eprint") == 0 || strcmp(name, "eprintln") == 0)) {
        static const char *suffixes[] = {"", "int", "float", "bool", "string"};
        Node *value = record_arguments_get(node, 0);
        const char *arg = expression(code, value);
        bool error = name[0] == 'e';
        line(code, "h_%sprint_%s(%s);", error ? "e" : "", suffixes[record_get_kind(record_get_type(value))], arg);
        if (strcmp(name, "println") == 0 || strcmp(name, "eprintln") == 0)
            line(code, "h_%snewline();", error ? "e" : "");
        return NULL;
    }
    size_t count = record_get_param_count(record_get_function(node));
    const char **values = count ? allocate(count * sizeof(*values)) : NULL;
    ArenaScope *boundary = code->cg_arena;
    for (Node *arg = record_get_a(node); arg; arg = record_get_next(arg)) {
        size_t index = record_get_param_index(record_get_parameter(arg));
        values[index] = freeze(code, record_arguments_get(node, index));
        // A later argument may return early before the callee takes ownership.
        Type *type = record_get_type(record_arguments_get(node, index));
        if (owns_arena(type)) track_owner(code, owner_slot(type, values[index]), NULL);
    }
    if (record_get_fresh_result(record_get_function(node))) {
        if (!destination) h_fail("internal error: missing owned result destination");
        append(&args, "%s", destination);
    }
    else if (record_get_result_arena(record_get_function(node)))
        append(&args, "%s", destination ? destination : "NULL");
    for (size_t i = 0; i < count; i++) {
        const char *value = values[i] ? values[i] : freeze(code, record_arguments_get(node, i));
        append(&args, "%s%s", args.len ? ", " : "", value);
    }
    code->cg_arena = boundary;
    const char *invocation = destination && record_get_native(record_get_function(node)) ?
        format("%s_in(%s, %s)", name, destination, args.data) :
        format("%s(%s)", name, args.data ? args.data : "");
    if (record_get_kind(record_get_type(node)) != T_VOID) return save(code, record_get_type(node), invocation);
    line(code, "%s;", invocation);
    return NULL;
}

static const char *interpolation(Code *code, Node *node) {
    Buffer parts = {0};
    const char *arena = storage_destination(code, node);
    int64_t count = 0;
    for (Node *part = record_get_a(node); part; part = record_get_next(part)) {
        const char *value = expression(code, part);
        const char *storage = "";
        TypeKind kind = record_get_kind(record_get_type(part));
        if (kind == T_INT || kind == T_FLOAT) {
            storage = temp(code);
            line(code, "char %s[H_FORMAT_SIZE];", storage);
        }
#ifdef HELIO_HOSTED
        value = h_f_emit_interpolation_part(kind, h_string(value, strlen(value)),
                                           h_string(storage, strlen(storage))).data;
#else
        if (kind == T_INT || kind == T_FLOAT)
            value = format("h_format_%s(%s, %s)", kind == T_INT ? "int" : "float", storage, value);
        else if (kind == T_BOOL)
            value = format("h_format_bool(%s)", value);
#endif
        append(&parts, "%s%s", count++ ? ", " : "", save(code, record_get_type(node), value));
    }
#ifdef HELIO_HOSTED
    return h_f_emit_interpolation(h_string(parts.data, parts.len), count,
        h_string(arena ? arena : "", arena ? strlen(arena) : 0)).data;
#else
    return arena ? format("h_interpolate_in(%s, (HString[]){%s}, %" PRId64 ")", arena, parts.data, count) :
        format("h_interpolate((HString[]){%s}, %" PRId64 ")", parts.data, count);
#endif
}

static void copy_tuple_text(Code *code, Type *shape, const char *slot, const char *destination,
                            unsigned *index) {
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) {
        if (record_get_kind(record_get_type(part)) == T_TUPLE)
            copy_tuple_text(code, record_get_type(part), slot, destination, index);
        else if (record_get_contains_text(record_get_type(part)))
            copy_text(code, record_get_type(part), format("%s.f%u", slot, (*index)++), destination);
        else (*index)++;
    }
}

/* Copy only the active text leaves of a saved value. Array lengths can be
   large, so emit a loop rather than expanding one assignment per element. */
static void copy_text(Code *code, Type *type, const char *slot, const char *destination) {
    if (!record_get_contains_text(type)) return;
    if (record_get_kind(type) == T_STRING) {
        line(code, "%s = h_result_copy(%s, %s);", slot, destination, slot);
    } else if (record_get_kind(type) == T_TUPLE) {
        unsigned index = 0;
        copy_tuple_text(code, type, slot, destination, &index);
    } else if (record_get_kind(type) == T_ARRAY) {
        const char *i = temp(code);
        line(code, "for (size_t %s = 0; %s < %" PRId64 "; ++%s) {", i, i, record_get_length(type), i);
        code->indent++;
        copy_text(code, record_get_element(type), format("%s.items[%s]", slot, i), destination);
        code->indent--;
        line(code, "}");
    } else if (record_get_kind(type) == T_STRUCT) {
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            if (record_get_contains_text(record_get_type(field)))
                copy_text(code, record_get_type(field), format("%s.%s", slot, field_name(record_get_name(field))), destination);
    } else if (record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT) {
        Type *payloads[] = {record_get_element(type), record_get_failure(type)};
        for (unsigned i = 0; i < 2; i++) {
            if (!payloads[i] || !record_get_contains_text(payloads[i])) continue;
            line(code, "if (%s.tag == %s) {", slot, i ? "H_TAG_SECOND" : "H_TAG_FIRST");
            code->indent++;
            copy_text(code, payloads[i], format("%s.payload.%s", slot, i ? "second" : "first"), destination);
            code->indent--;
            line(code, "}");
        }
    }
}

static const char *raw_expression(Code *code, Node *node);

static const char *expression(Code *code, Node *node) {
    const char *value = raw_expression(code, node);
    if (!record_get_copy_result(node) && !record_get_copy_element(node)) return value;
    const char *destination = record_get_copy_result(node) ? result_text : storage_destination(code, node);
    const char *copy = save(code, record_get_type(node), value);
    copy_text(code, record_get_type(node), copy, destination ? destination : "NULL");
    return copy;
}

static const char *raw_expression(Code *code, Node *node) {
    switch (record_get_kind(node)) {
    case N_INT: {
        if (record_get_op(node) == '-') return "INT64_MIN";
        if (record_get_op(node) == '+') return "INT64_MAX";
        const char *digits = record_get_span(node).data;
        size_t len = record_get_span(node).len;
        while (len > 1 && *digits == '0') { digits++; len--; }
        return format("INT64_C(%.*s)", (int)len, digits);
    }
    case N_REAL: {
        if (record_get_op(node) == '-') return "(-DBL_MAX)";
        if (record_get_op(node) == '+') return "DBL_MAX";
        Span span = record_get_span(node);
        return format("%a", h_float_literal_value(h_string(span.data, span.len)));
    }
    case N_BOOL: return record_get_op(node) == TRUE ? "true" : "false";
    case N_STRING: case N_TEXT: return string_literal(record_get_span(node), record_get_kind(node) == N_STRING);
    case N_INTERPOLATION: return interpolation(code, node);
    case N_NAME:
        if (record_get_owner_field(record_get_type(node))) {
            const char *source = symbol_name(record_get_symbol(node));
            const char *moved = save(code, record_get_type(node), source);
            line(code, "%s = NULL;", owner_slot(record_get_type(node), source));
            return moved;
        }
        if (record_get_kind(record_get_type(node)) == T_OWNER) return format("h_arena_take(&%s)", symbol_name(record_get_symbol(node)));
        return record_get_symbol(node) ? symbol_name(record_get_symbol(node)) : math_constant_node(code->program, node);
    case N_CALL: return call(code, node);
    case N_TAG: return tag_constructor(code, node);
    case N_TRY: {
        const char *wrapped = freeze(code, record_get_a(node));
        line(code, "if (%s.tag != H_TAG_FIRST) {", wrapped);
        code->indent++;
        const char *failure;
        if (record_get_b(node)) failure = expression(code, record_get_b(node));
        else {
            Type *target = record_get_result(code->cg_function);
            failure = record_get_kind(record_get_type(record_get_a(node))) == T_OPTION ?
                format("(%s){.tag = H_TAG_SECOND}", c_type(target)) :
                format("(%s){.tag = H_TAG_SECOND, .payload = {.second = %s.payload.second}}",
                       c_type(target), wrapped);
        }
        Type *error = record_get_failure(record_get_result(code->cg_function));
        if (!record_get_b(node) && record_get_result_arena(code->cg_function) && error && record_get_contains_text(error)) {
            failure = save(code, record_get_result(code->cg_function), failure);
            copy_text(code, error, format("%s.payload.second", failure), result_text);
        } else if (code->cg_arena) failure = save(code, record_get_result(code->cg_function), failure);
        if (has_stream_scope(code)) return_teardown(code, failure, record_get_result(code->cg_function));
        else teardown(code, NULL);
        line(code, "return %s;", failure);
        code->indent--;
        line(code, "}");
        return format("%s.payload.first", wrapped);
    }
    case N_UNARY: {
        const char *value = expression(code, record_get_a(node));
        if (record_get_op(node) == '-' && record_get_kind(record_get_type(node)) == T_INT)
            return binary(code, node, '-', record_get_type(node), "INT64_C(0)", value);
        if (record_get_op(node) == '~') return format("(~%s)", value);
        return format("(%s(%s))", spelling(record_get_op(node)), value);
    }
    case N_BINARY: {
        const char *left = freeze(code, record_get_a(node));
        if (record_get_op(node) == AND || record_get_op(node) == OR) {
            line(code, "if (%s%s) {", record_get_op(node) == OR ? "!" : "", left);
            code->indent++;
            const char *right = expression(code, record_get_b(node));
            line(code, "%s = %s;", left, right);
            code->indent--;
            line(code, "}");
            return left;
        }
        const char *right = freeze(code, record_get_b(node));
        return binary(code, node, record_get_op(node), record_get_type(record_get_a(node)), left, right);
    }
    case N_ASSIGN: {
        const char *arena = NULL;
        const char *target = place_in(code, record_get_a(node), &arena);
        const char *address = temp(code);
        line(code, "%s *%s = &(%s);", c_type(record_get_type(record_get_a(node))), address, target);
        const char *old = NULL;
        if (record_get_op(node) != '=') old = save(code, record_get_type(node), format("*%s", address));
        const char *value = expression(code, record_get_b(node));
        if (owns_arena(record_get_type(record_get_a(node)))) {
            value = save(code, record_get_type(record_get_a(node)), value);
            line(code, "h_arena_destroy(%s);", owner_slot(record_get_type(record_get_a(node)), format("*%s", address)));
        }
        if (old) value = binary(code, node, record_get_op(node) == ADD_EQ ? '+' : '-', record_get_type(node), old, value);
        if (arena && record_get_contains_text(record_get_type(node))) {
            const char *original = save(code, record_get_type(node), value);
            line(code, "*%s = %s;", address, original);
            copy_text(code, record_get_type(node), format("(*%s)", address), arena);
            return original;
        }
        line(code, "*%s = %s;", address, value);
        if (record_get_kind(record_get_type(node)) == T_VOID) return NULL;
        return format("*%s", address);
    }
    case N_ARRAY: case N_STRUCT: {
        ArenaScope *boundary = code->cg_arena;
        const char *result = save(code, record_get_type(node), "{0}");
        if (record_get_owner_field(record_get_type(node))) track_owner(code, owner_slot(record_get_type(node), result), NULL);
        unsigned index = 0;
        for (Node *item = record_get_a(node); item; item = record_get_next(item)) {
            if (record_get_kind(node) == N_ARRAY) {
                const char *value = expression(code, item);
                line(code, "%s.items[%u] = %s;", result, index++, value);
            } else {
                const char *value = expression(code, record_get_a(item));
                line(code, "%s.%s = %s;", result, field_name(record_get_span(item)), value);
            }
        }
        code->cg_arena = boundary;
        return result;
    }
    case N_INDEX: {
        const char *array = freeze(code, record_get_a(node));
        if (record_get_kind(record_get_type(record_get_a(node))) == T_ARRAY) return index_expression(code, node, array);
        const char *index = freeze(code, record_get_b(node));
        const char *result = temp(code);
        line(code, "%s %s;", c_type(record_get_type(node)), result);
        line(code, "h_view_read(%s, %s, &%s, %s);", array, index, result,
             trap(code, record_get_span(node), "view index out of bounds"));
        return result;
    }
    case N_FIELD:
        if (record_get_annotation(node) && record_get_kind(record_get_annotation(node)) == T_ENUM &&
            record_get_kind(record_get_type(node)) == T_ENUM) {
            Type *type = record_get_type(node);
            return format("H_ENUM_%u_%.*s", record_get_id(type),
                          (int)record_get_span(node).len, record_get_span(node).data);
        }
        if (record_get_owner_field(record_get_type(record_get_a(node)))) return place(code, node);
        if (record_get_kind(record_get_type(record_get_a(node))) == T_ARRAY) {
            discard(code, record_get_a(node));
            return format("INT64_C(%" PRId64 ")", record_get_length(record_get_type(record_get_a(node))));
        } else {
            const char *base = expression(code, record_get_a(node));
            if (record_get_kind(record_get_type(record_get_a(node))) == T_STRING)
                return format("h_text_size(%s)", base);
            if (record_get_kind(record_get_type(record_get_a(node))) == T_OWNED || record_get_kind(record_get_type(record_get_a(node))) == T_VIEW)
                return format("((int64_t)(%s).len)", base);
            return format("(%s).%s", base, field_name(record_get_span(node)));
        }
    case N_IF_STMT:
        conditional(code, node, NULL);
        return NULL;
    case N_MATCH_STMT:
        match(code, node, NULL);
        return NULL;
    case N_STREAM:
        return stream_scope(code, node);
    case N_MATCH_EXPR: case N_IF_EXPR: {
        const char *result = NULL;
        if (record_get_kind(record_get_type(node)) != T_VOID) result = save(code, record_get_type(node), "{0}");
        if (record_get_kind(node) == N_MATCH_EXPR) match(code, node, result);
        else conditional(code, node, result);
        return result;
    }
    default:
        h_fail("internal error: expected expression in codegen");
        return NULL;
    }
}

static Loop loop_labels(Code *code) {
    const char *id = temp(code);
    return (Loop){.exit_label = format("%s_exit", id), .step_label = format("%s_step", id),
                  .arena_boundary = code->cg_arena};
}

static void teardown(Code *code, ArenaScope *boundary) {
    for (ArenaScope *arena = code->cg_arena; arena != boundary; arena = arena->outer) {
        if (arena->cleanup == CLEAN_STREAM)
            h_fail("internal error: stream scope crossed by normal cleanup");
        if (arena->cleanup != CLEAN_LEXICAL || (!record_get_borrow_source(arena->scope_symbol) && !record_get_moved(arena->scope_symbol)))
            line(code, "h_arena_destroy(%s);", arena->scope_name);
    }
}

static void loop_body(Code *code, Node *node, const char *collection, const char *index) {
    Loop labels = loop_labels(code);
    ArenaScope iteration = {.outer = code->cg_arena, .cleanup = CLEAN_ITERATION, .iteration = node};
    if (record_get_needs_storage_arena(node)) {
        iteration.scope_name = format("h_iteration_%s", temp(code));
        line(code, "HArena *%s = h_arena_init();", iteration.scope_name);
        code->cg_arena = &iteration;
    }
    // A condition can exit an enclosing loop. Install this loop's jump
    // targets only after evaluating the condition, as in the checker.
    if (record_get_kind(node) == N_LOOP) {
        const char *condition = freeze(code, record_get_a(node));
        line(code, "if (!(%s)) {", condition);
        code->indent++;
        teardown(code, labels.arena_boundary);
        line(code, "break;");
        code->indent--;
        line(code, "}");
    }
    if (record_get_kind(node) == N_FOREACH) {
        Type *element = record_get_type(record_get_symbol(node));
        const char *name = symbol_name(record_get_symbol(node));
        if (record_get_kind(record_get_type(record_get_a(node))) == T_ARRAY) {
            line(code, "%s %s = %s.items[%s];", c_type(element), name, collection, index);
        } else {
            line(code, "%s %s;", c_type(element), name);
            line(code, "h_view_read(%s, %s, &%s, %s);", collection, index, name,
                 trap(code, record_get_span(node), "view index out of bounds"));
            if (record_get_copy_element(node) && record_get_contains_text(element))
                copy_text(code, element, name, storage_destination(code, node));
        }
        line(code, "(void)%s;", name);
    }
    Loop *outer = code->loop;
    code->loop = &labels;
    block(code, record_get_c(node), NULL, false);
    code->loop = outer;
    if (!record_get_stops(record_get_c(node))) teardown(code, labels.arena_boundary);
    code->cg_arena = labels.arena_boundary;
    if (labels.continues) line(code, "%s: ;", labels.step_label);
    code->indent--;
    line(code, "}");
    if (labels.breaks) line(code, "%s: ;", labels.exit_label);
}

typedef struct TupleSlot {
    Node *ts_target;
    const char *ts_snapshot;
    struct TupleSlot *ts_next;
} TupleSlot;

static void snapshot_tuple(Code *code, Node *pattern, Node *rhs, TupleSlot ***tail) {
    Node *target = record_get_a(pattern), *source = record_get_a(rhs);
    for (; target && source; target = record_get_next(target), source = record_get_next(source)) {
        if (record_get_kind(target) == N_TUPLE) { snapshot_tuple(code, target, source, tail); continue; }
        TupleSlot *slot = allocate(sizeof(*slot));
        slot->ts_target = target;
        slot->ts_snapshot = freeze(code, source);
        **tail = slot;
        *tail = &slot->ts_next;
    }
}

static void snapshot_shape(Code *code, Node *pattern, Type *shape, const char *record,
                           unsigned *index, TupleSlot ***tail) {
    Node *target = record_get_a(pattern);
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part), target = record_get_next(target)) {
        if (record_get_kind(record_get_type(part)) == T_TUPLE) {
            snapshot_shape(code, target, record_get_type(part), record, index, tail);
            continue;
        }
        TupleSlot *slot = allocate(sizeof(*slot));
        slot->ts_target = target;
        slot->ts_snapshot = save(code, record_get_type(part), format("%s.f%u", record, (*index)++));
        **tail = slot;
        *tail = &slot->ts_next;
    }
}

static void snapshot_return(Code *code, Node *group, TupleSlot ***tail) {
    for (Node *item = record_get_a(group); item; item = record_get_next(item)) {
        if (record_get_kind(item) == N_TUPLE) { snapshot_return(code, item, tail); continue; }
        TupleSlot *slot = allocate(sizeof(*slot));
        slot->ts_snapshot = freeze(code, item);
        **tail = slot;
        *tail = &slot->ts_next;
    }
}

static void statement(Code *code, Node *node) {
    switch (record_get_kind(node)) {
    case N_DESTRUCT: {
        TupleSlot *slots = NULL, **tail = &slots;
        if (record_get_kind(record_get_b(node)) == N_TUPLE) snapshot_tuple(code, record_get_a(node), record_get_b(node), &tail);
        else {
            const char *record = expression(code, record_get_b(node));
            unsigned index = 0;
            snapshot_shape(code, record_get_a(node), record_get_type(record_get_b(node)), record, &index, &tail);
        }
        for (TupleSlot *slot = slots; slot; slot = slot->ts_next) {
            if (is(record_get_span(slot->ts_target), "_")) { line(code, "(void)%s;", slot->ts_snapshot); continue; }
            const char *name = symbol_name(record_get_symbol(slot->ts_target));
            if (record_get_op(node) == '=') line(code, "%s = %s;", name, slot->ts_snapshot);
            else line(code, "%s%s %s = %s;", record_get_mutable(node) ? "" : "const ",
                      c_type(record_get_type(record_get_symbol(slot->ts_target))), name, slot->ts_snapshot);
            line(code, "(void)%s;", name);
        }
        break;
    }
    case N_BIND: {
        const char *initial = expression(code, record_get_a(node));
        const char *name = symbol_name(record_get_symbol(node));
        bool owner = owns_arena(record_get_type(record_get_symbol(node)));
        bool stream = record_get_kind(record_get_type(record_get_symbol(node))) == T_STREAM;
        if (owner) track_owner(code, owner_slot(record_get_type(record_get_symbol(node)), name), record_get_symbol(node));
        line(code, "%s%s %s = %s;", record_get_mutable(node) || owner || stream ? "" : "const ", c_type(record_get_type(record_get_symbol(node))), name, initial);
        line(code, "(void)%s;", name);
        break;
    }
    case N_EXPR: discard(code, record_get_a(node)); break;
    case N_IF_STMT: conditional(code, node, NULL); break;
    case N_MATCH_STMT: match(code, node, NULL); break;
    case N_BLOCK:
        line(code, "{");
        code->indent++;
        block(code, node, NULL, false);
        code->indent--;
        line(code, "}");
        break;
    case N_ARENA: {
        ArenaScope arena = {.scope_name = symbol_name(record_get_symbol(node)), .scope_symbol = record_get_symbol(node), .outer = code->cg_arena};
        line(code, "{");
        code->indent++;
        if (record_get_b(node)) {
            line(code, "HArena *%s = %s;", arena.scope_name, symbol_name(record_get_symbol(record_get_b(node))));
            line(code, "(void)%s;", arena.scope_name);
        } else line(code, "HArena *%s = h_arena_init();", arena.scope_name);
        code->cg_arena = &arena;
        block(code, record_get_a(node), NULL, false);
        if (!record_get_stops(node)) teardown(code, arena.outer);
        code->cg_arena = arena.outer;
        code->indent--;
        line(code, "}");
        break;
    }
    case N_LOOP: {
        line(code, "for (;;) {");
        code->indent++;
        loop_body(code, node, NULL, NULL);
        break;
    }
    case N_RANGE: {
        const char *first = freeze(code, record_get_a(node));
        const char *last = freeze(code, record_get_b(node));
        const char *index = symbol_name(record_get_symbol(node));
        line(code, "for (int64_t %s = %s; %s < %s; ++%s) {", index, first, index, last, index);
        code->indent++;
        loop_body(code, node, NULL, NULL);
        break;
    }
    case N_FOREACH: {
        const char *collection = freeze(code, record_get_a(node));
        const char *index = temp(code);
        if (record_get_kind(record_get_type(record_get_a(node))) == T_ARRAY)
            line(code, "for (int64_t %s = 0; %s < %" PRId64 "; ++%s) {",
                 index, index, record_get_length(record_get_type(record_get_a(node))), index);
        else
            line(code, "for (int64_t %s = 0; %s < (int64_t)(%s).len; ++%s) {",
                 index, index, collection, index);
        code->indent++;
        loop_body(code, node, collection, index);
        break;
    }
    case N_BREAK:
        code->loop->breaks = true;
        teardown(code, code->loop->arena_boundary);
        line(code, "goto %s;", code->loop->exit_label);
        break;
    case N_CONTINUE:
        code->loop->continues = true;
        teardown(code, code->loop->arena_boundary);
        line(code, "goto %s;", code->loop->step_label);
        break;
    case N_RETURN: {
        const char *value = NULL;
        if (record_get_a(node) && record_get_kind(record_get_a(node)) == N_TUPLE) {
            TupleSlot *slots = NULL, **tail = &slots;
            Buffer values = {0};
            snapshot_return(code, record_get_a(node), &tail);
            for (TupleSlot *slot = slots; slot; slot = slot->ts_next)
                append(&values, "%s%s", slot == slots ? "" : ", ", slot->ts_snapshot);
            value = format("(%s){%s}", c_type(record_get_result(code->cg_function)), values.data);
        } else if (record_get_a(node)) value = expression(code, record_get_a(node));
        if (record_get_a(node) && record_get_stops(record_get_a(node))) break;
        Type *value_type = record_get_a(node) && record_get_kind(record_get_a(node)) == N_TUPLE ?
            record_get_result(code->cg_function) : (record_get_a(node) ? record_get_type(record_get_a(node)) : NULL);
        if (value && code->cg_arena) value = save(code, value_type, value);
        if (has_stream_scope(code)) return_teardown(code, value, record_get_result(code->cg_function));
        else teardown(code, NULL);
        if (value) line(code, "return %s;", value);
        else line(code, "return;");
        break;
    }
    default: h_fail("internal error: expected statement in codegen");
    }
}

static Symbol *parameter_symbol(Function *function, Span name) {
    for (Symbol *symbol = record_get_symbols(function); symbol; symbol = record_get_next(symbol))
        if (same(record_get_name(symbol), name)) return symbol;
    h_fail("internal error: missing C parameter");
    return NULL;
}


static void signature(Buffer *out, Function *function) {
    append(out, "%s %s(", c_type(record_get_result(function)), function_name(function));
    if (record_get_fresh_result(function)) append(out, "HArena *%s", result_owned);
    else if (record_get_result_arena(function)) append(out, "HArena *%s", result_text);
    else if (!record_get_params(function)) append(out, "void");
    for (Field *param = record_get_params(function); param; param = record_get_next(param)) {
        Symbol *symbol = parameter_symbol(function, record_get_name(param));
        append(out, "%s%s %s", param == record_get_params(function) && !record_get_result_arena(function) && !record_get_fresh_result(function) ? "" : ", ",
               c_type(record_get_type(param)), symbol_name(symbol));
    }
    append(out, ")");
}

static void emit_return_fields(Buffer *out, Type *shape, unsigned *index) {
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) {
        if (record_get_kind(record_get_type(part)) == T_TUPLE) emit_return_fields(out, record_get_type(part), index);
        else append(out, "    %s f%u;\n", c_type(record_get_type(part)), (*index)++);
    }
}

void generate(Program *program, Buffer *output) {
    Buffer types = {0}, declarations = {0}, functions = {0};
    Type **ordered = allocate(((size_t)record_get_order(program) + 1) * sizeof(*ordered));
    for (Type *type = record_get_types(program); type; type = record_get_next(type)) ordered[record_get_order(type)] = type;
    bool tag_enum = false;
    for (int i = 1; i <= record_get_order(program); i++) {
        Type *type = ordered[i];
        /* `[T]` is a checker-only template marker, never a C type. */
        if (record_get_kind(type) == T_ARRAY && record_get_length(type) == 0) continue;
        bool tagged = record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT;
        if (tagged && !tag_enum) {
            append(&types, "typedef enum { H_TAG_FIRST, H_TAG_SECOND } HTag;\n\n");
            tag_enum = true;
        }
        if (record_get_kind(type) == T_ENUM) {
            append(&types, "typedef enum {\n");
            unsigned ordinal = 0;
            for (Field *item = record_get_fields(type); item; item = record_get_next(item))
                append(&types, "    H_ENUM_%u_%.*s = %u%s\n", record_get_id(type),
                       (int)record_get_name(item).len, record_get_name(item).data,
                       ordinal++, record_get_next(item) ? "," : "");
            append(&types, "} h_enum_%u;\n\n", record_get_id(type));
            continue;
        }
        append(&types, "typedef struct {\n");
        if (record_get_kind(type) == T_ARRAY)
            append(&types, "    %s items[%" PRId64 "];\n", c_type(record_get_element(type)), record_get_length(type));
        else if (tagged) {
            append(&types, "    HTag tag;\n    union {\n        %s first;\n", c_type(record_get_element(type)));
            if (record_get_failure(type)) append(&types, "        %s second;\n", c_type(record_get_failure(type)));
            append(&types, "    } payload;\n");
        } else for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            append(&types, "    %s %s;\n", c_type(record_get_type(field)), field_name(record_get_name(field)));
        append(&types, "} %s;\n\n", c_type(type));
    }
    for (Function *function = record_get_functions(program); function; function = record_get_next(function)) {
        if (!record_get_body(function) || record_get_kind(record_get_result(function)) != T_TUPLE ||
            (!record_get_template(function) && is_specialization_template(function))) continue;
        bool emitted = false;
        for (Function *prior = record_get_functions(program); prior != function; prior = record_get_next(prior))
            if (record_get_body(prior) && record_get_kind(record_get_result(prior)) == T_TUPLE &&
                (record_get_template(prior) || !is_specialization_template(prior)) &&
                strcmp(c_type(record_get_result(prior)), c_type(record_get_result(function))) == 0) emitted = true;
        if (emitted) continue;
        append(&types, "typedef struct {\n");
        unsigned index = 0;
        emit_return_fields(&types, record_get_result(function), &index);
        append(&types, "} %s;\n\n", c_type(record_get_result(function)));
    }
    Code code = {.program = program, .out = &functions, .indent = 1};
    for (Function *function = record_get_functions(program); function; function = record_get_next(function)) {
        if (!record_get_body(function) || (!record_get_template(function) && is_specialization_template(function))) continue;
        code.cg_function = function;
        signature(&declarations, function);
        append(&declarations, ";\n");

        signature(&functions, function);
        append(&functions, " {\n");
        if (record_get_result_arena(function)) line(&code, "(void)%s;", result_text);
        ArenaScope scratch = {.scope_name = function_text, .cleanup = CLEAN_FUNCTION};
        if (record_get_needs_storage_arena(function)) {
            line(&code, "HArena *%s = h_arena_init();", scratch.scope_name);
            code.cg_arena = &scratch;
        }
        for (Symbol *symbol = record_get_symbols(function); symbol; symbol = record_get_next(symbol))
            line(&code, "(void)%s;", symbol_name(symbol));
        for (Symbol *symbol = record_get_symbols(function); symbol; symbol = record_get_next(symbol))
            if (owns_arena(record_get_type(symbol)))
                track_owner(&code, owner_slot(record_get_type(symbol), symbol_name(symbol)), symbol);
        block(&code, record_get_body(function), NULL,
              record_get_kind(record_get_result(function)) != T_VOID && record_get_kind(record_get_result(function)) != T_TUPLE);
        append(&functions, "}\n\n");
    }
    bool entry_int = record_get_kind(record_get_result(record_get_entry(program))) == T_INT;
#ifdef HELIO_HOSTED
    HString unit = h_f_emit_unit(h_string(types.data ? types.data : "", types.len),
        h_string(declarations.data, declarations.len), h_string(functions.data, functions.len),
        entry_int, record_get_internal(program), record_get_math_import(program).data != NULL);
    append(output, "%s", unit.data);
#else
    if (program->internal) append(output, "#include \"helio_host.h\"\n");
    else append(output, "#include \"helio_rt.h\"\n");
    if (program->math_import.data) append(output, "#include \"helio_math.h\"\n");
    append(output, "\n%s%s\n%s", types.data ? types.data : "", declarations.data, functions.data);
    append(output, "int main(int argc, char **argv) {\n    h_start(argc, argv);\n");
    if (entry_int) append(output, "    return h_status(h_f_main());\n");
    else append(output, "    h_f_main();\n    return 0;\n");
    append(output, "}\n");
#endif
}
#endif
