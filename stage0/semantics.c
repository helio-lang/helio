/* Thin hosted adapters from C seed-era provider names to Helio helpers. */
#include "helio_host.h"
#include "helio.h"

#ifdef HELIO_HOSTED
static int64_t program_handle(Program *program) {
    return host_handle((void *)program, HANDLE_PROGRAM);
}
static int64_t type_handle(Type *type) {
    return type ? host_handle((void *)type, HANDLE_TYPE) : 0;
}
static int64_t source_handle(const Source *source) {
    return source ? host_handle((void *)source, HANDLE_SOURCE) : 0;
}
static Type *type_from_handle(int64_t id) { return (Type *)(intptr_t)id; }
static Field *field_from_handle(int64_t id) { return (Field *)(intptr_t)id; }
static int64_t span_start(Span span) {
    if (!span.source || span.line < 1 || span.col < 1) return 0;
    HString text = record_get_text(span.source);
    const char *base = text.data ? text.data : "";
    size_t at = 0;
    int line = 1;
    while (line < span.line && at < text.len) {
        if (base[at++] == '\n') line++;
    }
    if (line != span.line) return 0;
    size_t column = (size_t)(span.col - 1);
    if (column > text.len - at) return 0;
    return (int64_t)(at + column);
}
static HString span_hstring(Span span) {
    return span.data ? h_string(span.data, span.len) : h_string("", 0);
}

Type *named_type(Program *program, Span name) {
    int64_t id = h_f_sem_type_named(program_handle(program), source_handle(name.source),
        span_start(name), (int64_t)name.len, name.line, name.col);
    return type_from_handle(id);
}

Type *find_generic_struct(Program *program, Span name) {
    int64_t id = h_f_sem_type_find_generic_struct(program_handle(program),
        source_handle(name.source), span_start(name), (int64_t)name.len,
        name.line, name.col);
    return type_from_handle(id);
}

Type *declare_generic_type(Program *program, Span name) {
    int64_t id = h_f_sem_type_declare_generic(program_handle(program),
        source_handle(name.source), span_start(name), (int64_t)name.len,
        name.line, name.col);
    return type_from_handle(id);
}

bool type_uses_generic(Type *type, Type *parameter) {
    return h_f_sem_type_uses_generic(type_handle(type), type_handle(parameter)) != 0;
}

bool type_has_generic(Type *type) {
    return h_f_sem_type_has_generic(type_handle(type)) != 0;
}

Type *specialize_type(Program *program, Type *type, Type **arguments) {
    int64_t args[8] = {0};
    for (int i = 0; i < 8; i++) args[i] = arguments && arguments[i] ? type_handle(arguments[i]) : 0;
    int64_t id = h_f_sem_specialize_type_ids(program_handle(program), type_handle(type),
        args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
    return type_from_handle(id);
}

bool generic_value_type(Type *type, unsigned depth) {
    return h_f_sem_type_generic_value(type_handle(type), (int64_t)depth) != 0;
}

void finalize_generic_struct_instances(Program *program, Type *base) {
    h_f_sem_finalize_generic_struct_instances(program_handle(program), type_handle(base));
}

Type *instantiate_generic_struct(Program *program, Type *base, Type **arguments,
                                  unsigned count, Span site) {
    int64_t args[8] = {0};
    for (int i = 0; i < 8; i++) args[i] = arguments && i < (int)count && arguments[i] ? type_handle(arguments[i]) : 0;
    int64_t id = h_f_sem_instantiate_generic_struct_ids(program_handle(program),
        type_handle(base), args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7],
        (int64_t)count, source_handle(site.source), span_start(site), (int64_t)site.len,
        site.line, site.col);
    return type_from_handle(id);
}

Type *module_type(Program *program, Span module_name, Span name) {
    int64_t id = h_f_sem_type_module(program_handle(program), source_handle(module_name.source),
        span_start(module_name), (int64_t)module_name.len, module_name.line, module_name.col,
        span_start(name), (int64_t)name.len, name.line, name.col);
    return type_from_handle(id);
}

Type *array_type(Program *program, Type *element, int64_t length) {
    return type_from_handle(h_f_sem_type_array(program_handle(program), type_handle(element), length));
}

Type *scoped_type(Program *program, TypeKind kind, Type *element) {
    return type_from_handle(h_f_sem_type_scoped(program_handle(program), (int64_t)kind, type_handle(element)));
}

bool type_is_scoped(const Type *type) {
    return h_f_sem_type_is_scoped(type_handle((Type *)type)) != 0;
}

bool type_is_move_only(const Type *type) {
    return h_f_sem_type_is_move_only(type_handle((Type *)type)) != 0;
}

bool type_forbids_copy(const Type *type) {
    return h_f_sem_type_forbids_copy(type_handle((Type *)type)) != 0;
}

Type *tagged_type(Program *program, Type *element, Type *failure, Span span) {
    int64_t id = h_f_sem_type_tagged(program_handle(program), type_handle(element),
        type_handle(failure), source_handle(span.source), span_start(span), (int64_t)span.len,
        span.line, span.col, span_hstring(span));
    return type_from_handle(id);
}

Field *find_field(Type *type, Span name) {
    int64_t id = h_f_sem_find_field(type_handle(type), span_hstring(name));
    return field_from_handle(id);
}

bool is_specialization_template(Function *function) {
    return h_f_sem_is_specialization_template(function ? host_handle((void *)function, HANDLE_FUNCTION) : 0) != 0;
}
#endif
