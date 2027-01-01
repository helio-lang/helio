#include "helio_rt.h"
#include "helio.h"

#include <stdarg.h>


typedef struct ArenaScope {
    const char *scope_name;
    Symbol *scope_symbol;
    struct ArenaScope *outer;
    enum { CLEAN_LEXICAL, CLEAN_OWNER, CLEAN_FUNCTION, CLEAN_ITERATION } cleanup;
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

static bool ascii_alnum(unsigned char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') ||
           (ch >= 'a' && ch <= 'z');
}

static const char *encode_part_n(const char *data, size_t len) {
    bool special = false;
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)data[i];
        if (ch == '_' || !ascii_alnum(ch)) special = true;
    }
    if (!special) return format("%.*s", (int)len, data);
    Buffer out = {0};
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)data[i];
        if (ascii_alnum(ch)) append(&out, "%c", ch);
        else if (ch == '_') append(&out, "_0");
        else append(&out, "_h%02x", (unsigned)ch);
    }
    return out.data ? out.data : "";
}

static const char *encode_part(const char *text) {
    return encode_part_n(text, strlen(text));
}

static void append_lp(Buffer *out, const char *text) {
    append(out, "%zu_%s", strlen(text), text);
}

static const char *lp_text(const char *text) {
    return format("%zu_%s", strlen(text), text);
}

static const char *named_type_name(Type *type);
static const char *type_key(Type *type);

static const char *int_key(int64_t value) {
    return format("%" PRId64, value);
}

static const char *type_args_key(Type *type) {
    Buffer out = {0};
    int count = (int)record_get_type_arg_count(type);
    append(&out, "%d_", count);
    for (int i = 0; i < count; i++) {
        append_lp(&out, type_key(record_array_get_type_args(type, i)));
    }
    return out.data ? out.data : "";
}

static const char *named_type_name(Type *type) {
    TypeKind kind = record_get_kind(type);
    Type *template = record_get_template(type);
    Type *base = template ? template : type;
    Span raw = record_get_name(base);
    Module *module = record_get_module(base);
    bool imported = module && record_get_next(module);
    const char *name = encode_part_n(raw.data, raw.len);
    if (kind == T_ENUM) {
        if (imported)
            return format("h_enumm_%s_x_%s", encode_part(record_get_alias(module)), name);
        return format("h_enum_%.*s", (int)raw.len, raw.data);
    }
    if (imported) {
        const char *alias = encode_part(record_get_alias(module));
        if (template)
            return format("h_tmg_%s_x_%s_g_%s", alias, name, type_args_key(type));
        return format("h_tm_%s_x_%s", alias, name);
    }
    if (template) return format("h_tg_%s_g_%s", name, type_args_key(type));
    return format("h_t_%.*s", (int)raw.len, raw.data);
}

static const char *type_key(Type *type) {
    if (!type) return "v";
    Buffer out = {0};
    TypeKind kind = record_get_kind(type);
    switch (kind) {
    case T_VOID: return "v";
    case T_INT: return "i";
    case T_FLOAT: return "f";
    case T_BOOL: return "b";
    case T_STRING: return "s";
    case T_ARENA: return "a";
    case T_OWNER: return "o";
    case T_STREAM: return "q";
    case T_GENERIC:
        append(&out, "G");
        append_lp(&out, int_key(record_get_id(type)));
        break;
    case T_ARRAY:
        append(&out, "A");
        append_lp(&out, type_key(record_get_element(type)));
        append_lp(&out, int_key(record_get_length(type)));
        break;
    case T_OWNED:
        append(&out, "W");
        append_lp(&out, type_key(record_get_element(type)));
        break;
    case T_VIEW:
        append(&out, "V");
        append_lp(&out, type_key(record_get_element(type)));
        break;
    case T_OPTION:
        append(&out, "O");
        append_lp(&out, type_key(record_get_element(type)));
        break;
    case T_RESULT:
        append(&out, "R");
        append_lp(&out, type_key(record_get_element(type)));
        append_lp(&out, type_key(record_get_failure(type)));
        break;
    case T_STRUCT:
        append(&out, "T");
        append_lp(&out, named_type_name(type));
        break;
    case T_ENUM:
        append(&out, "E");
        append_lp(&out, named_type_name(type));
        break;
    case T_TUPLE: {
        unsigned count = 0;
        for (Field *part = record_get_fields(type); part; part = record_get_next(part)) count++;
        append(&out, "U%u_", count);
        for (Field *part = record_get_fields(type); part; part = record_get_next(part))
            append_lp(&out, type_key(record_get_type(part)));
        break;
    }
    default:
        return "?";
    }
    return out.data ? out.data : "";
}

static const char *c_type(Type *type) {
    TypeKind kind = record_get_kind(type);
    if (kind == T_TUPLE) return return_name(type);
    static const char *names[] = {"void", "int64_t", "double", "bool", "HString"};
    if (kind < T_ARRAY) return names[kind];
    if (kind == T_STRUCT || kind == T_ENUM) return named_type_name(type);
    if (kind == T_ARENA || kind == T_OWNER) return "HArena *";
    if (kind == T_STREAM) return "HStream *";
    if (kind == T_OWNED || kind == T_VIEW) return "HView";
    if (kind == T_OPTION) {
        Buffer out = {0};
        append(&out, "h_tagged_o");
        append_lp(&out, type_key(record_get_element(type)));
        append_lp(&out, type_key(NULL));
        return out.data ? out.data : "";
    }
    if (kind == T_RESULT) {
        Buffer out = {0};
        append(&out, "h_tagged_r");
        append_lp(&out, type_key(record_get_element(type)));
        append_lp(&out, type_key(record_get_failure(type)));
        return out.data ? out.data : "";
    }
    Buffer out = {0};
    append(&out, "h_array_");
    append_lp(&out, type_key(record_get_element(type)));
    append_lp(&out, int_key(record_get_length(type)));
    return out.data ? out.data : "";
}

static const char *specialization_key(Function *function) {
    Function *base = record_get_template(function);
    unsigned generic_count = 0;
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param))
        generic_count++;
    Buffer out = {0};
    append(&out, "G%u_", generic_count);
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param))
        append_lp(&out, type_key(record_array_get_generic_arguments(function, record_get_id(param))));
    unsigned count = 0;
    for (Field *param = record_get_params(function); param; param = record_get_next(param)) count++;
    append(&out, "P%u_", count);
    for (Field *param = record_get_params(function); param; param = record_get_next(param))
        append_lp(&out, type_key(record_get_type(param)));
    append(&out, "R");
    append_lp(&out, type_key(record_get_result(function)));
    return out.data ? out.data : "";
}

static const char *function_name(Function *function) {
    const char *native = record_get_native(function);
    if (native) return native;
    Function *template = record_get_template(function);
    Function *base = template ? template : function;
    Span raw = record_get_name(base);
    Module *module = record_get_module(base);
    bool imported = module && record_get_next(module);
    const char *name = encode_part_n(raw.data, raw.len);
    if (template) {
        const char *suffix = format("_s_%s", lp_text(specialization_key(function)));
        if (imported)
            return format("h_ms_%s_f_%s%s", encode_part(record_get_alias(module)), name, suffix);
        return format("h_fs_%s%s", name, suffix);
    }
    if (imported)
        return format("h_m_%s_f_%s", encode_part(record_get_alias(module)), name);
    return format("h_f_%.*s", (int)raw.len, raw.data);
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

static const char *declare(Code *code, Type *type) {
    const char *name = temp(code);
    line(code, "%s %s;", c_type(type), name);
    return name;
}

static const char *path_basename(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static const char *logical_path(Code *code, const Source *source) {
    if (!source) return "";
    const char *path = record_get_path(source);
    Program *program = code->program;
    if (source == record_get_input(program)) return path_basename(path);
    for (Module *module = record_get_modules(program); module; module = record_get_next(module)) {
        if (record_get_source(module) == source) {
            if (record_get_trusted_library(module))
                return format("stdlib/%s.hlo", record_get_alias(module));
            return path_basename(path);
        }
    }
    return path_basename(path);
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
    const Source *source = span.source ? span.source : record_get_input(code->program);
    const char *rendered = diagnostic_path(code->program, span, message,
                                           logical_path(code, source));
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
    if (record_get_kind(node) == N_ASSIGN) {
        (void)expression(code, node);
        return;
    }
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

static void match_arm(Code *code, Node *arm, const char *value, const char *result) {
    if (record_get_symbol(arm)) {
        const char *name = symbol_name(record_get_symbol(arm));
        line(code, "const %s %s = %s.payload.%s;", c_type(record_get_type(record_get_symbol(arm))), name,
             value, variant_member(arm));
        line(code, "(void)%s;", name);
    }
    block(code, record_get_a(arm), result, false);
}

static void match(Code *code, Node *node, const char *result) {
    const char *subject = freeze(code, record_get_a(node));
    Node *first = NULL, *second = NULL;
    for (Node *arm = record_get_b(node); arm; arm = record_get_next(arm)) {
        if (first_variant(arm)) first = arm;
        else second = arm;
    }
    Node *tag_pattern = first ? first : second;
    line(code, "if (%s.tag == %s) {", subject, variant_tag(tag_pattern));
    code->indent++;
    if (first) match_arm(code, first, subject, result);
    code->indent--;
    line(code, "} else {");
    code->indent++;
    if (second) match_arm(code, second, subject, result);
    code->indent--;
    line(code, "}");
}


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
    const char *invocation = allocates ?
        format("%s(%s, %s, &%s, sizeof(%s), %s)",
               name, first, second, third, element, message) :
        format("%s(%s, %s, %s, %s)", name, first, second, third, message);
    return save(code, record_get_type(node), invocation);
}

static const char *call(Code *code, Node *node) {
    Buffer args = {0};
    const char *destination = storage_destination(code, node);
    const char *name = function_name(record_get_function(node));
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
        (strcmp(name, "h_exists_result") == 0 || strcmp(name, "h_is_file_result") == 0 ||
         strcmp(name, "h_is_directory_result") == 0 || strcmp(name, "h_create_dir_result") == 0 ||
         strcmp(name, "h_create_dir_all_result") == 0 || strcmp(name, "h_remove_file_result") == 0 ||
         strcmp(name, "h_remove_dir_result") == 0 || strcmp(name, "h_rename_result") == 0)) {
        bool pair_arguments = strcmp(name, "h_rename_result") == 0;
        const char *first = freeze(code, record_arguments_get(node, 0));
        const char *second = pair_arguments ? freeze(code, record_arguments_get(node, 1)) : NULL;
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        if (destination) {
            if (pair_arguments)
                line(code, "HIoResult %s = %s_in(%s, %s, %s);", checked, name, destination, first, second);
            else
                line(code, "HIoResult %s = %s_in(%s, %s);", checked, name, destination, first);
        } else if (pair_arguments) {
            line(code, "HIoResult %s = %s(%s, %s);", checked, name, first, second);
        } else {
            line(code, "HIoResult %s = %s(%s);", checked, name, first);
        }
        Buffer error_init = {0};
        for (Field *field = record_get_fields(record_get_failure(record_get_type(node))); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "operation") ? "operation" :
                                 is(record_get_name(field), "kind") ? "kind" :
                                 is(record_get_name(field), "message") ? "message" :
                                 is(record_get_name(field), "code") ? "code" : NULL;
            if (!source) h_fail("internal error: unexpected I/O error field");
            append(&error_init, "%s.%s = %s.%s", error_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "if (%s.ok) {", checked);
        line(code, "    %s.payload.first = %s.flag;", result, checked);
        line(code, "} else {");
        line(code, "    %s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))), error_init.data);
        line(code, "}");
        return result;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_read_dir_result") == 0) {
        const char *path = freeze(code, record_arguments_get(node, 0));
        const char *memory = freeze(code, record_arguments_get(node, 1));
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        line(code, "HDirResult %s = h_read_dir_result(%s, %s);", checked, path, memory);
        Buffer error_init = {0};
        for (Field *field = record_get_fields(record_get_failure(record_get_type(node))); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "operation") ? "operation" :
                                 is(record_get_name(field), "kind") ? "kind" :
                                 is(record_get_name(field), "message") ? "message" :
                                 is(record_get_name(field), "code") ? "code" : NULL;
            if (!source) h_fail("internal error: unexpected I/O error field");
            append(&error_init, "%s.%s = %s.%s", error_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "if (%s.ok) {", checked);
        line(code, "    %s.payload.first = %s.entries;", result, checked);
        line(code, "} else {");
        line(code, "    %s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))), error_init.data);
        line(code, "}");
        return result;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_process_run_result") == 0) {
        const char *program = freeze(code, record_arguments_get(node, 0));
        const char *arguments = freeze(code, record_arguments_get(node, 1));
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        if (destination)
            line(code, "HProcessResult %s = h_process_run_result_in(%s, %s, %s);",
                 checked, destination, program, arguments);
        else line(code, "HProcessResult %s = h_process_run_result(%s, %s);",
                  checked, program, arguments);
        Type *status = record_get_element(record_get_type(node));
        Buffer status_init = {0};
        for (Field *field = record_get_fields(status); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "exit_code") ? "exit_code" :
                                 is(record_get_name(field), "signal") ? "signal" : NULL;
            if (!source) h_fail("internal error: unexpected process status field");
            append(&status_init, "%s.%s = %s.%s", status_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        Buffer error_init = {0};
        for (Field *field = record_get_fields(record_get_failure(record_get_type(node))); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "operation") ? "operation" :
                                 is(record_get_name(field), "kind") ? "kind" :
                                 is(record_get_name(field), "message") ? "message" :
                                 is(record_get_name(field), "code") ? "code" : NULL;
            if (!source) h_fail("internal error: unexpected process error field");
            append(&error_init, "%s.%s = %s.%s", error_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "if (%s.ok) {", checked);
        line(code, "    %s.payload.first = (%s){ %s };", result,
             c_type(status), status_init.data);
        line(code, "} else {");
        line(code, "    %s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))), error_init.data);
        line(code, "}");
        return result;
    }
    if (record_get_native(record_get_function(node)) && strcmp(name, "h_metadata_result") == 0) {
        const char *path = freeze(code, record_arguments_get(node, 0));
        const char *checked = temp(code);
        const char *result = save(code, record_get_type(node), "{0}");
        if (destination)
            line(code, "HMetadataResult %s = h_metadata_result_in(%s, %s);",
                 checked, destination, path);
        else line(code, "HMetadataResult %s = h_metadata_result(%s);", checked, path);
        Type *metadata = record_get_element(record_get_type(node));
        Buffer metadata_init = {0};
        for (Field *field = record_get_fields(metadata); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "size") ? "size" :
                                 is(record_get_name(field), "permissions") ? "permissions" :
                                 is(record_get_name(field), "is_file") ? "is_file" :
                                 is(record_get_name(field), "is_directory") ? "is_directory" :
                                 is(record_get_name(field), "modified_time_ms") ? "modified_time_ms" :
                                 is(record_get_name(field), "accessed_time_ms") ? "accessed_time_ms" :
                                 is(record_get_name(field), "changed_time_ms") ? "changed_time_ms" : NULL;
            if (!source) h_fail("internal error: unexpected file metadata field");
            append(&metadata_init, "%s.%s = %s.%s", metadata_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        Buffer error_init = {0};
        for (Field *field = record_get_fields(record_get_failure(record_get_type(node))); field; field = record_get_next(field)) {
            const char *source = is(record_get_name(field), "operation") ? "operation" :
                                 is(record_get_name(field), "kind") ? "kind" :
                                 is(record_get_name(field), "message") ? "message" :
                                 is(record_get_name(field), "code") ? "code" : NULL;
            if (!source) h_fail("internal error: unexpected I/O error field");
            append(&error_init, "%s.%s = %s.%s", error_init.len ? ", " : "",
                   field_name(record_get_name(field)), checked, source);
        }
        line(code, "%s.tag = %s.ok ? H_TAG_FIRST : H_TAG_SECOND;", result, checked);
        line(code, "if (%s.ok) {", checked);
        line(code, "    %s.payload.first = (%s){ %s };", result,
             c_type(metadata), metadata_init.data);
        line(code, "} else {");
        line(code, "    %s.payload.second = (%s){ %s };", result,
             c_type(record_get_failure(record_get_type(node))), error_init.data);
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
                                 is(record_get_name(field), "message") ? "message" :
                                 is(record_get_name(field), "code") ? "code" : NULL;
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
         strcmp(name, "h_read_line") == 0 || strcmp(name, "h_file_read_line") == 0 ||
         strcmp(name, "h_process_env") == 0)) {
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
        } else if (strcmp(name, "h_process_env") == 0) {
            if (destination)
                line(code, "HCheckedString %s = h_process_env_in(%s, %s);", checked, destination, first);
            else line(code, "HCheckedString %s = h_process_env(%s);", checked, first);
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
        if (kind == T_INT || kind == T_FLOAT)
            value = format("h_format_%s(%s, %s)", kind == T_INT ? "int" : "float", storage, value);
        else if (kind == T_BOOL)
            value = format("h_format_bool(%s)", value);
        append(&parts, "%s%s", count++ ? ", " : "", save(code, record_get_type(node), value));
    }
    return arena ? format("h_interpolate_in(%s, (HString[]){%s}, %" PRId64 ")", arena, parts.data, count) :
        format("h_interpolate((HString[]){%s}, %" PRId64 ")", parts.data, count);
}

static void copy_tuple_text(Code *code, Type *shape, const char *slot, const char *destination,
                            unsigned *index) {
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) {
        if (record_get_contains_text(record_get_type(part)))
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

static bool branch_series_complete(Node *node) {
    if (record_get_stops(node)) return true;
    if (!record_get_b(node)) return false;
    if (record_get_stops(record_get_b(node))) return false;
    return true;
}

static bool branch_or_control_complete(Node *node);

static bool conditional_expr_complete(Node *node) {
    if (!record_get_c(node)) return false;
    if (!branch_or_control_complete(record_get_b(node))) return false;
    return branch_or_control_complete(record_get_c(node));
}

static bool match_expr_complete(Node *node) {
    Node *arm = record_get_b(node);
    if (!arm) return false;
    for (; arm; arm = record_get_next(arm))
        if (!branch_series_complete(record_get_a(arm))) return false;
    return true;
}

static bool branch_or_control_complete(Node *node) {
    if (!node) return false;
    NodeKind kind = record_get_kind(node);
    if (kind == N_IF_EXPR) return conditional_expr_complete(node);
    if (kind == N_MATCH_EXPR) return match_expr_complete(node);
    return branch_series_complete(node);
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
        return symbol_name(record_get_symbol(node));
    case N_CALL: return call(code, node);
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
        const char *result = declare(code, record_get_type(node));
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
    case N_MATCH_EXPR: case N_IF_EXPR: {
        const char *result = NULL;
        if (record_get_kind(record_get_type(node)) != T_VOID) {
            bool complete = record_get_kind(node) == N_MATCH_EXPR ?
                match_expr_complete(node) : conditional_expr_complete(node);
            result = complete ? declare(code, record_get_type(node)) :
                save(code, record_get_type(node), "{0}");
        }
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
        if (arena->cleanup != CLEAN_LEXICAL || (!record_get_borrow_source(arena->scope_symbol) && !record_get_moved(arena->scope_symbol)))
            line(code, "h_arena_destroy(%s);", arena->scope_name);
    }
}

static void loop_body(Code *code, Node *node) {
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

static void snapshot_shape(Code *code, Node *pattern, Type *shape, const char *record,
                           unsigned *index, TupleSlot ***tail) {
    Node *target = record_get_a(pattern);
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part), target = record_get_next(target)) {
        TupleSlot *slot = allocate(sizeof(*slot));
        slot->ts_target = target;
        slot->ts_snapshot = save(code, record_get_type(part), format("%s.f%u", record, (*index)++));
        **tail = slot;
        *tail = &slot->ts_next;
    }
}

static void snapshot_return(Code *code, Node *group, TupleSlot ***tail) {
    for (Node *item = record_get_a(group); item; item = record_get_next(item)) {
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
        const char *record = expression(code, record_get_b(node));
        unsigned index = 0;
        snapshot_shape(code, record_get_a(node), record_get_type(record_get_b(node)), record, &index, &tail);
        for (TupleSlot *slot = slots; slot; slot = slot->ts_next) {
            if (is(record_get_span(slot->ts_target), "_")) { line(code, "(void)%s;", slot->ts_snapshot); continue; }
            const char *name = symbol_name(record_get_symbol(slot->ts_target));
            line(code, "const %s %s = %s;", c_type(record_get_type(record_get_symbol(slot->ts_target))),
                 name, slot->ts_snapshot);
            line(code, "(void)%s;", name);
        }
        break;
    }
    case N_BIND: {
        const char *initial = expression(code, record_get_a(node));
        const char *name = symbol_name(record_get_symbol(node));
        bool owner = owns_arena(record_get_type(record_get_symbol(node)));
        if (owner) track_owner(code, owner_slot(record_get_type(record_get_symbol(node)), name), record_get_symbol(node));
        line(code, "%s%s %s = %s;", record_get_mutable(node) || owner ? "" : "const ", c_type(record_get_type(record_get_symbol(node))), name, initial);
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
        loop_body(code, node);
        break;
    }
    case N_RANGE: {
        const char *first = freeze(code, record_get_a(node));
        const char *last = freeze(code, record_get_b(node));
        const char *index = symbol_name(record_get_symbol(node));
        line(code, "for (int64_t %s = %s; %s < %s; ++%s) {", index, first, index, last, index);
        code->indent++;
        loop_body(code, node);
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
        teardown(code, NULL);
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
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part))
        append(out, "    %s f%u;\n", c_type(record_get_type(part)), (*index)++);
}

typedef struct {
    Function **funcs;
    size_t func_count, func_cap;
    Type **types;
    size_t type_count, type_cap;
} Reach;

static bool reach_contains_func(Reach *reach, Function *function) {
    for (size_t i = 0; i < reach->func_count; i++)
        if (reach->funcs[i] == function) return true;
    return false;
}

static bool reach_contains_type(Reach *reach, Type *type) {
    for (size_t i = 0; i < reach->type_count; i++)
        if (reach->types[i] == type) return true;
    return false;
}

static bool function_is_emitted(Function *function) {
    if (!record_get_body(function)) return false;
    if (!record_get_template(function) && is_specialization_template(function)) return false;
    return true;
}

static void reach_add_func(Reach *reach, Function *function) {
    if (!function || !record_get_body(function) || !function_is_emitted(function)) return;
    if (reach_contains_func(reach, function)) return;
    if (reach->func_count >= reach->func_cap) h_fail("internal error: reachable function overflow");
    reach->funcs[reach->func_count++] = function;
}

static void reach_add_type(Reach *reach, Type *type) {
    if (!type || reach_contains_type(reach, type)) return;
    if (reach->type_count >= reach->type_cap) h_fail("internal error: reachable type overflow");
    reach->types[reach->type_count++] = type;
}

static void reach_scan_type(Reach *reach, Type *type) {
    TypeKind kind = record_get_kind(type);
    if (kind == T_ARRAY || kind == T_OWNED || kind == T_VIEW) {
        reach_add_type(reach, record_get_element(type));
        return;
    }
    if (kind == T_OPTION || kind == T_RESULT) {
        reach_add_type(reach, record_get_element(type));
        if (record_get_failure(type)) reach_add_type(reach, record_get_failure(type));
        return;
    }
    if (kind == T_STRUCT || kind == T_TUPLE) {
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            reach_add_type(reach, record_get_type(field));
    }
}

static void reach_scan_node(Reach *reach, Node *node, unsigned depth);

static void reach_scan_tree(Reach *reach, Node *node, unsigned depth) {
    if (!node) return;
    if (depth > 1024) h_fail("internal error: reachability traversal depth");
    for (Node *item = node; item; item = record_get_next(item))
        reach_scan_node(reach, item, depth);
}

static void reach_scan_node(Reach *reach, Node *node, unsigned depth) {
    Type *type = record_get_type(node);
    if (type) reach_add_type(reach, type);
    Type *annotation = record_get_annotation(node);
    if (annotation) reach_add_type(reach, annotation);
    Symbol *symbol = record_get_symbol(node);
    if (symbol && record_get_type(symbol)) reach_add_type(reach, record_get_type(symbol));
    if (record_get_kind(node) == N_CALL) {
        Function *target = record_get_function(node);
        if (target) {
            reach_add_func(reach, target);
            if (record_get_result(target)) reach_add_type(reach, record_get_result(target));
            for (Field *param = record_get_params(target); param; param = record_get_next(param))
                reach_add_type(reach, record_get_type(param));
        }
    }
    for (int i = 0; i < 8; i++) {
        Type *generic = record_array_get_generic_arguments(node, i);
        if (generic) reach_add_type(reach, generic);
    }
    reach_scan_tree(reach, record_get_a(node), depth + 1);
    reach_scan_tree(reach, record_get_b(node), depth + 1);
    reach_scan_tree(reach, record_get_c(node), depth + 1);
}

static void reach_scan_function(Reach *reach, Function *function) {
    if (record_get_result(function)) reach_add_type(reach, record_get_result(function));
    for (Field *param = record_get_params(function); param; param = record_get_next(param)) {
        reach_add_type(reach, record_get_type(param));
        Node *initial = record_get_default_value(param);
        if (initial) reach_scan_tree(reach, initial, 0);
    }
    for (Symbol *symbol = record_get_symbols(function); symbol; symbol = record_get_next(symbol))
        reach_add_type(reach, record_get_type(symbol));
    reach_scan_tree(reach, record_get_body(function), 0);
}

static bool host_abi_root(const char *name) {
    return         !strcmp(name, "h_f_compiler_check_core") ||
        !strcmp(name, "h_f_model_arena_create") ||
        !strcmp(name, "h_f_model_arena_release") ||
        !strcmp(name, "h_f_model_array_get") ||
        !strcmp(name, "h_f_model_array_set") ||
        !strcmp(name, "h_f_model_field_get") ||
        !strcmp(name, "h_f_model_field_set") ||
        !strcmp(name, "h_f_model_field_string_index") ||
        !strcmp(name, "h_f_model_field_string_set") ||
        !strcmp(name, "h_f_model_graph_alloc") ||
        !strcmp(name, "h_f_model_graph_create") ||
        !strcmp(name, "h_f_model_graph_grow") ||
        !strcmp(name, "h_f_model_handles_capacity") ||
        !strcmp(name, "h_f_model_handles_count") ||
        !strcmp(name, "h_f_model_handles_create") ||
        !strcmp(name, "h_f_model_handles_grow") ||
        !strcmp(name, "h_f_model_handles_lookup") ||
        !strcmp(name, "h_f_model_handles_record") ||
        !strcmp(name, "h_f_model_handles_register") ||
        !strcmp(name, "h_f_model_record_copy") ||
        !strcmp(name, "h_f_model_record_new") ||
        !strcmp(name, "h_f_model_span_get_int") ||
        !strcmp(name, "h_f_model_span_set") ||
        !strcmp(name, "h_f_model_span_text") ||
        !strcmp(name, "h_f_model_span_text_set") ||
        !strcmp(name, "h_f_model_string_get") ||
        !strcmp(name, "h_f_model_strings_create") ||
        !strcmp(name, "h_f_model_strings_grow") ||
        !strcmp(name, "h_f_model_strings_room");
}

static Reach build_reachability(Program *program) {
    size_t funcs = 0, types = 0;
    for (Function *f = record_get_functions(program); f; f = record_get_next(f)) funcs++;
    for (Type *t = record_get_types(program); t; t = record_get_next(t)) types++;
    Reach reach = {
        .funcs = allocate((funcs ? funcs : 1) * sizeof(*reach.funcs)),
        .func_count = 0, .func_cap = funcs ? funcs : 1,
        .types = allocate((types ? types : 1) * sizeof(*reach.types)),
        .type_count = 0, .type_cap = types ? types : 1,
    };
    reach_add_func(&reach, record_get_entry(program));
    if (record_get_internal(program)) {
        for (Function *candidate = record_get_functions(program); candidate; candidate = record_get_next(candidate))
            if (record_get_body(candidate) && host_abi_root(function_name(candidate)))
                reach_add_func(&reach, candidate);
    }
    for (size_t i = 0; i < reach.func_count; i++)
        reach_scan_function(&reach, reach.funcs[i]);
    for (size_t i = 0; i < reach.type_count; i++)
        reach_scan_type(&reach, reach.types[i]);
    return reach;
}

static bool type_emittable(Type *type) {
    if (type_has_generic(type)) return false;
    TypeKind kind = record_get_kind(type);
    if (kind == T_STRUCT || kind == T_ENUM) return true;
    if (kind == T_ARRAY) return record_get_length(type) != 0;
    return kind == T_OPTION || kind == T_RESULT;
}

static bool type_dep_ready(Type *dep, Type **emittable, size_t count, bool *done) {
    if (!dep) return true;
    for (size_t i = 0; i < count; i++)
        if (emittable[i] == dep) return done[i];
    return true;
}

static bool type_deps_ready(Type *type, Type **emittable, size_t count, bool *done) {
    TypeKind kind = record_get_kind(type);
    if (kind == T_ARRAY) return type_dep_ready(record_get_element(type), emittable, count, done);
    if (kind == T_OPTION || kind == T_RESULT) {
        if (!type_dep_ready(record_get_element(type), emittable, count, done)) return false;
        return type_dep_ready(record_get_failure(type), emittable, count, done);
    }
    if (kind == T_STRUCT)
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            if (!type_dep_ready(record_get_type(field), emittable, count, done)) return false;
    return true;
}

static int compare_function_names(const void *left, const void *right) {
    const Function *a = *(const Function *const *)left;
    const Function *b = *(const Function *const *)right;
    return strcmp(function_name((Function *)a), function_name((Function *)b));
}

static int compare_type_names(const void *left, const void *right) {
    const Type *a = *(const Type *const *)left;
    const Type *b = *(const Type *const *)right;
    return strcmp(c_type((Type *)a), c_type((Type *)b));
}

void generate(Program *program, Buffer *output) {
    Reach reach = build_reachability(program);
    qsort(reach.funcs, reach.func_count, sizeof(*reach.funcs), compare_function_names);
    Type **emittable = allocate((reach.type_count ? reach.type_count : 1) * sizeof(*emittable));
    size_t emittable_count = 0;
    for (size_t i = 0; i < reach.type_count; i++)
        if (type_emittable(reach.types[i])) emittable[emittable_count++] = reach.types[i];
    qsort(emittable, emittable_count, sizeof(*emittable), compare_type_names);
    bool *done = allocate((emittable_count ? emittable_count : 1) * sizeof(*done));
    memset(done, 0, (emittable_count ? emittable_count : 1) * sizeof(*done));
    Type **ordered_types = allocate((emittable_count ? emittable_count : 1) * sizeof(*ordered_types));
    for (size_t step = 0; step < emittable_count; step++) {
        Type *chosen = NULL;
        for (size_t i = 0; i < emittable_count; i++) {
            if (!done[i] && type_deps_ready(emittable[i], emittable, emittable_count, done)) {
                chosen = emittable[i];
                done[i] = true;
                break;
            }
        }
        if (!chosen) h_fail("internal error: cyclic or unresolved C type dependency");
        ordered_types[step] = chosen;
    }

    Buffer types = {0}, declarations = {0}, functions = {0};
    bool tag_enum = false;
    for (size_t i = 0; i < emittable_count; i++) {
        Type *type = ordered_types[i];
        bool tagged = record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT;
        if (tagged && !tag_enum) {
            append(&types, "typedef enum { H_TAG_FIRST, H_TAG_SECOND } HTag;\n\n");
            tag_enum = true;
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
    for (size_t fi = 0; fi < reach.func_count; fi++) {
        Function *function = reach.funcs[fi];
        if (!record_get_body(function) || record_get_kind(record_get_result(function)) != T_TUPLE ||
            (!record_get_template(function) && is_specialization_template(function))) continue;
        bool emitted = false;
        for (size_t pi = 0; pi < fi; pi++) {
            Function *prior = reach.funcs[pi];
            if (record_get_body(prior) && record_get_kind(record_get_result(prior)) == T_TUPLE &&
                (record_get_template(prior) || !is_specialization_template(prior)) &&
                strcmp(c_type(record_get_result(prior)), c_type(record_get_result(function))) == 0) {
                emitted = true;
                break;
            }
        }
        if (emitted) continue;
        append(&types, "typedef struct {\n");
        unsigned index = 0;
        emit_return_fields(&types, record_get_result(function), &index);
        append(&types, "} %s;\n\n", c_type(record_get_result(function)));
    }
    Code code = {.program = program, .out = &functions, .indent = 1};
    for (size_t fi = 0; fi < reach.func_count; fi++) {
        Function *function = reach.funcs[fi];
        if (!record_get_body(function) ||
            (!record_get_template(function) && is_specialization_template(function))) continue;
        record_set_temp_id(program, 0);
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
    if (program->internal) append(output, "#include \"helio_host.h\"\n");
    else append(output, "#include \"helio_rt.h\"\n");
    append(output, "\n%s%s\n%s", types.data ? types.data : "", declarations.data, functions.data);
    append(output, "int main(int argc, char **argv) {\n    h_start(argc, argv);\n");
    if (entry_int) append(output, "    return h_status(%s());\n", function_name(record_get_entry(program)));
    else append(output, "    %s();\n    return 0;\n", function_name(record_get_entry(program)));
    append(output, "}\n");
}
