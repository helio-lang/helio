#include "helio_host.h"
#include "helio.h"

// A bridge for the hosted frontend. The seed grammar is linked only into Stage 0.
typedef struct {
    Program *program;
    const Source *bridge_source;
    HBuffer line_starts;
    int64_t slots[4];
} ParseBridge;

static ParseBridge *bridge;

void h_f_parse_source(HString source);

static Span compiler_span(int64_t start, int64_t width) {
    const Source *source = bridge->bridge_source;
    if (start < 0 || (uint64_t)start > record_get_text(source).len || width < 0 ||
        (uint64_t)width > record_get_text(source).len - (size_t)start + 1)
        h_fail("internal error: invalid source span");

    size_t low = 0, high = bridge->line_starts.len / sizeof(size_t);
    const size_t *offsets = (const size_t *)bridge->line_starts.data;
    while (high - low > 1) {
        size_t mid = low + (high - low) / 2;
        if (offsets[mid] <= (uint64_t)start) low = mid;
        else high = mid;
    }
    return (Span){record_get_text(source).data + start, (size_t)width,
                  (int)(low + 1), (int)((size_t)start - offsets[low] + 1), source};
}

static int64_t handle(void *record, HandleKind kind) {
    return host_handle(record, kind);
}

static void *record(int64_t id, HandleKind kind) {
    return host_record(id, kind);
}

void h_compiler_parse_error(int64_t start, int64_t width, HString message) {
    error(bridge->program, compiler_span(start, width), "%.*s", (int)message.len, message.data);
}

int64_t h_compiler_parse_get(int64_t slot) {
    return bridge->slots[h_index(slot, 4, "internal error: invalid parser slot")];
}

void h_compiler_parse_set(int64_t slot, int64_t value) {
    bridge->slots[h_index(slot, 4, "internal error: invalid parser slot")] = value;
}

bool h_compiler_valid_float(int64_t start, int64_t width) {
    return valid_float(compiler_span(start, width));
}

int64_t h_compiler_node(HString tag, int64_t start, int64_t width) {
    Span name = {.data = tag.data, .len = tag.len};
    for (int i = N_BLOCK; i <= N_FOREACH; i++) {
        if (is(name, node_kind_name((NodeKind)i))) {
            Node *node = record_new_record(REC_NODE);
            record_set_kind(node, i);
            record_set_span(node, compiler_span(start, width));
            return handle(node, HANDLE_NODE);
        }
    }
    h_fail("internal error: invalid AST node kind");
    return 0;
}

void h_compiler_node_children(int64_t id, int64_t a, int64_t b, int64_t c) {
    Node *node = record(id, HANDLE_NODE);
    record_set_a(node, record(a,HANDLE_NODE));
    record_set_b(node, record(b,HANDLE_NODE));
    record_set_c(node, record(c,HANDLE_NODE));
}

void h_compiler_node_link(int64_t id, int64_t next) {
    Node *node = record(id, HANDLE_NODE);
    record_set_next(node, record(next,HANDLE_NODE));
}

void h_compiler_node_detail(int64_t id, int64_t op, int64_t type, bool mutable) {
    Node *node = record(id, HANDLE_NODE);
    record_set_op(node, (int)op);
    record_set_annotation(node, record(type,HANDLE_TYPE));
    record_set_mutable(node, mutable);
}

void h_compiler_node_name(int64_t id, int64_t start, int64_t width) {
    Node *node = record(id, HANDLE_NODE);
    record_set_name(node, compiler_span(start,width));
}

void h_compiler_node_receiver(int64_t id) {
    Node *node = record(id, HANDLE_NODE);
    record_set_parsing_receiver(node, true);
}

void h_compiler_branch_statement(int64_t id) {
    Node *node = record(id, HANDLE_NODE);
    record_set_kind(node, record_get_kind(node)==N_MATCH_EXPR?N_MATCH_STMT:N_IF_STMT);
}

int64_t h_compiler_named_type(int64_t start, int64_t width) {
    return handle(named_type(bridge->program, compiler_span(start, width)), HANDLE_TYPE);
}
void h_compiler_generic_type(int64_t start, int64_t width) {
    declare_generic_type(bridge->program, compiler_span(start, width));
}
void h_compiler_generic_default(int64_t id) {
    Type *param = record_get_generic_params(bridge->program);
    while (record_get_next(param)) param = record_get_next(param);
    record_set_default_type(param, record(id,HANDLE_TYPE));
    if (type_has_generic(record_get_default_type(param)))
        error(bridge->program, record_get_name(param), "type parameter default must be concrete");
    if (!generic_value_type(record_get_default_type(param), 0))
        error(bridge->program, record_get_name(param), "type parameter default must be an unscoped value type");
}
void h_compiler_call_type_arg(int64_t call_id, int64_t type_id) {
    Node *call = record(call_id, HANDLE_NODE);
    unsigned count = record_get_op(call);
    if (count == 8) error(bridge->program, record_get_span(call), "generic function supports at most 8 type arguments");
    record_array_set_generic_arguments(call, count, record(type_id,HANDLE_TYPE));
    record_set_op(call, count+1);
}
bool h_compiler_parse_generic_struct(int64_t start, int64_t width) {
    return find_generic_struct(bridge->program, compiler_span(start, width)) != NULL;
}
bool h_compiler_parse_local_module(int64_t start, int64_t width) {
    return local_module_import(bridge->program, compiler_span(start, width));
}
int64_t h_compiler_type_generic_arity(int64_t id) {
    Type *type = record(id, HANDLE_TYPE);
    int64_t count = 0;
    for (Type *param = record_get_generic_params(type); param; param = record_get_next(param)) count++;
    return count;
}
void h_compiler_type_generic_params(int64_t id) {
    record_set_generic_params(((Type*)record(id,HANDLE_TYPE)), record_get_generic_params(bridge->program));
}
int64_t h_compiler_generic_begin(int64_t base, int64_t start, int64_t width) {
    Type *pending = record_new_record(REC_TYPE);
    record_set_template(pending, record(base,HANDLE_TYPE));
    record_set_name(pending, compiler_span(start,width));
    return handle(pending, HANDLE_TYPE);
}
void h_compiler_generic_arg(int64_t pending_id, int64_t argument) {
    Type *pending = record(pending_id, HANDLE_TYPE);
    int64_t count = record_get_type_arg_count(pending);
    if (count == 8)
        error(bridge->program, record_get_name(pending), "generic type supports at most 8 arguments");
    record_array_set_type_args(pending, count, record(argument, HANDLE_TYPE));
    record_set_type_arg_count(pending, count + 1);
}
int64_t h_compiler_generic_end(int64_t pending_id) {
    Type *pending = record(pending_id, HANDLE_TYPE);
    Type *type_args[8] = {0};
    for (int i = 0; i < 8; i++) type_args[i] = record_array_get_type_args(pending, i);
    Type *type = instantiate_generic_struct(bridge->program, record_get_template(pending),
                                            type_args, record_get_type_arg_count(pending),
                                            record_get_name(pending));
    return handle(type, HANDLE_TYPE);
}

int64_t h_compiler_array_type(int64_t element, int64_t length, int64_t start, int64_t width) {
    Type *type = array_type(bridge->program, record(element, HANDLE_TYPE), length);
    if (!record_get_name(type).data) record_set_name(type, compiler_span(start,width));
    return handle(type, HANDLE_TYPE);
}

int64_t h_compiler_return_shape(int64_t start, int64_t width) {
    Type *shape = record_new_record(REC_TYPE);
    record_set_kind(shape, T_TUPLE);
    record_set_name(shape, compiler_span(start,width));
    return handle(shape, HANDLE_TYPE);
}

void h_compiler_return_part(int64_t shape_id, int64_t part_id, int64_t start, int64_t width) {
    Type *shape = record(shape_id, HANDLE_TYPE);
    Type *part = record(part_id, HANDLE_TYPE);
    if (record_get_kind(part) != T_TUPLE && record_get_kind(part) != T_INT && record_get_kind(part) != T_FLOAT &&
        record_get_kind(part) != T_BOOL && record_get_kind(part) != T_STRING)
        error(bridge->program, compiler_span(start, width),
              "multiple return leaves must be int, float, bool, or string");
    Field *last = NULL;
    for (Field *item = record_get_fields(shape); item; item = record_get_next(item)) last = item;
    Field *field = record_new_record(REC_FIELD);
    record_set_type(field, part);
    if (last) record_set_next(last, field); else record_set_fields(shape, field);
}

bool h_compiler_type_is_void(int64_t id) {
    Type *type = record(id, HANDLE_TYPE);
    return record_get_kind(type) == T_VOID;
}

bool h_compiler_parse_is_scoped(int64_t id) {
    return type_forbids_copy(record(id, HANDLE_TYPE));
}
bool h_compiler_parse_is_generic(int64_t id) {
    return record_get_kind(record(id, HANDLE_TYPE)) == T_GENERIC;
}
bool h_compiler_parse_has_generic(int64_t id) {
    return type_has_generic(record(id, HANDLE_TYPE));
}
bool h_compiler_parse_is_open_array(int64_t id) {
    Type *type = record(id, HANDLE_TYPE);
    return record_get_kind(type) == T_ARRAY && record_get_length(type) == 0;
}

int64_t h_compiler_parse_tagged_type(int64_t element, int64_t failure, int64_t start, int64_t width) {
    Type *type = tagged_type(bridge->program, record(element, HANDLE_TYPE),
                             record(failure, HANDLE_TYPE), compiler_span(start, width));
    return handle(type, HANDLE_TYPE);
}

int64_t h_compiler_parse_buffer_type(bool owned, int64_t element) {
    Type *type = scoped_type(bridge->program, owned ? T_OWNED : T_VIEW, record(element, HANDLE_TYPE));
    return handle(type, HANDLE_TYPE);
}

bool h_compiler_type_declared(int64_t id) {
    Type *type = record(id, HANDLE_TYPE);
    return record_get_declared(type);
}

void h_compiler_declare_type(int64_t id, int64_t start, int64_t width) {
    Type *type = record(id, HANDLE_TYPE);
    record_set_declared(type, true);
    record_set_name(type, compiler_span(start,width));
}
void h_compiler_type_public(int64_t id, bool public) { record_set_public(((Type*)record(id,HANDLE_TYPE)), public); }
void h_compiler_mark_enum(int64_t id) { record_set_kind(record(id, HANDLE_TYPE), T_ENUM); }

void h_compiler_type_fields(int64_t id, int64_t first) {
    Type *type = record(id, HANDLE_TYPE);
    record_set_fields(type, record(first,HANDLE_FIELD));
    finalize_generic_struct_instances(bridge->program, type);
    record_set_generic_params(bridge->program, NULL);
}

bool h_compiler_has_field(int64_t first, int64_t start, int64_t width) {
    Span name = compiler_span(start, width);
    for (Field *field = record(first, HANDLE_FIELD); field; field = record_get_next(field))
        if (same(record_get_name(field), name)) return true;
    return false;
}

int64_t h_compiler_field(int64_t start, int64_t width, int64_t type) {
    Field *field = record_new_record(REC_FIELD);
    record_set_name(field, compiler_span(start, width));
    record_set_type(field, record(type, HANDLE_TYPE));
    return handle(field, HANDLE_FIELD);
}

void h_compiler_field_link(int64_t id, int64_t next) {
    Field *field = record(id, HANDLE_FIELD);
    record_set_next(field, record(next,HANDLE_FIELD));
}

void h_compiler_field_default(int64_t id, int64_t value) {
    Field *field = record(id, HANDLE_FIELD);
    record_set_default_value(field, record(value,HANDLE_NODE));
}

void h_compiler_field_lifetime(int64_t id, int64_t start, int64_t width) {
    Field *field = record(id, HANDLE_FIELD);
    record_set_lifetime_name(field, compiler_span(start,width));
}

void h_compiler_require_new_function(int64_t start, int64_t width) {
    require_new_function(bridge->program, compiler_span(start, width));
}
void h_compiler_native_begin(int64_t start, int64_t width) {
    native_begin(bridge->program, compiler_span(start, width));
}
void h_compiler_native_function(int64_t start, int64_t width, int64_t params, int64_t result) {
    native_declaration(bridge->program, compiler_span(start, width),
                       record(params, HANDLE_FIELD),
                       result ? record(result, HANDLE_TYPE) : primitive(bridge->program, T_VOID));
}

void h_compiler_import(int64_t start, int64_t width) {
    import_module(bridge->program, compiler_span(start, width));
}
void h_compiler_import_path(int64_t start, int64_t width) { import_path(bridge->program, compiler_span(start, width)); }
int64_t h_compiler_module_type(int64_t ms, int64_t mw, int64_t ns, int64_t nw) {
    return handle(module_type(bridge->program, compiler_span(ms, mw), compiler_span(ns, nw)), HANDLE_TYPE);
}

void h_compiler_function(int64_t start, int64_t width, int64_t params, int64_t result, int64_t lifetime, int64_t body, bool public) {
    Function *function = record_new_record(REC_FUNCTION);
    record_set_name(function, compiler_span(start,width));
    record_set_params(function, record(params,HANDLE_FIELD));
    record_set_result(function, result?record(result,HANDLE_TYPE):primitive(bridge->program,T_VOID));
    record_set_generic_params(function, record_get_generic_params(bridge->program));
    if (lifetime) record_set_result_lifetime_name(function, compiler_span(lifetime>>32,lifetime&0xffffffffu));
    record_set_body(function, record(body,HANDLE_NODE));
    record_set_public(function, public);
    record_set_module(function, module_for_source(bridge->program,bridge->bridge_source));
    Function *last = NULL;
    for (Function *item = record_get_functions(bridge->program); item; item = record_get_next(item)) last = item;
    if (last) record_set_next(last, function); else record_set_functions(bridge->program, function);
    record_set_generic_params(bridge->program, NULL);
}

void parse(Program *p, const Source *source) {
    if (bridge) h_fail("internal error: nested parser session");
    ParseBridge state = {.program = p, .bridge_source = source};

    size_t first = 0;
    h_buffer_push(&state.line_starts, &first, sizeof(first));
    for (size_t i = 1; i <= record_get_text(source).len; i++) {
        if (record_get_text(source).data[i - 1] == '\n') h_buffer_push(&state.line_starts, &i, sizeof(i));
    }
    bridge = &state;
    h_f_parse_source(record_get_text(source));
    bridge = NULL;
}

void h_compiler_reset_parser(void) { bridge = NULL; }
