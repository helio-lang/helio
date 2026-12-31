#include "helio_host.h"
#include "helio.h"

static Function *find_qualified_function(Program *p, Module *module, Span name) {
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate))
        if (record_get_module(candidate) == module && same(function_export_name(candidate), name))
            return candidate;
    return NULL;
}

static Function *qualified_math_function(Program *p, Node *node) {
    if (!has_math_import(p, record_get_name(node).source)) error(p, record_get_name(node), "unknown module 'math'");
    static const char *const native[] = {
        "sqrt", "floor", "ceil", "round", "sin", "cos", "pow", "fabs", "to_int", "to_float"
    };
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate)) {
        if (!same(record_get_name(candidate), record_get_span(node))) continue;
        if (record_get_math(p) && record_get_name(candidate).source == record_get_math(p)) return candidate;
        for (size_t i = 0; i < sizeof(native) / sizeof(*native); i++)
            if (is(record_get_name(candidate), native[i]) && record_get_native(candidate)) return candidate;
    }
    return NULL;
}

// Public intrinsics are reached through their imported module. Receiver
// syntax remains a language form and resolves the same checked native.
static const char *receiver_function_name(Span member) {
    if (is(member, "parse_int")) return "parse_int";
    if (is(member, "parse_float")) return "parse_float";
    if (is(member, "byte")) return "text.byte";
    if (is(member, "slice")) return "text.slice";
    return NULL;
}

static bool zero_argument_member(Span member) {
    static const char *const members[] = {
        "parse_int", "parse_float", "capacity", "pop", "len", "string", "clear",
        "to_int", "to_float", "abs", "isqrt", "sqrt", "floor", "ceil", "round",
        "sin", "cos"
    };
    for (size_t i = 0; i < sizeof(members) / sizeof(members[0]); i++)
        if (is(member, members[i])) return true;
    return false;
}

static bool is_buffer_handle(Program *p, Type *type) {
    return type && record_get_kind(type) == T_OWNED && record_get_element(type) == record_get_buffer_type(p);
}

// Resolve the built-in receiver operation for a member name and receiver type.
// Explicit-argument byte/slice keep their own slots; zero-argument operations
// select their checked native by receiver type.
static const char *receiver_operation(Program *p, Span member, Type *type) {
    if (is(member, "parse_int")) return "parse_int";
    if (is(member, "parse_float")) return "parse_float";
    if (is(member, "byte")) return "text.byte";
    if (is(member, "slice")) return "text.slice";
    if (is(member, "capacity"))
        return is_buffer_handle(p, type) ? "buffer.capacity" : "array.capacity";
    if (is(member, "pop"))
        return is_buffer_handle(p, type) ? "buffer.pop" : "array.pop";
    if (is(member, "len"))
        return is_buffer_handle(p, type) ? "buffer.len" : NULL;
    if (is(member, "string"))
        return is_buffer_handle(p, type) ? "buffer.string" : NULL;
    if (is(member, "clear"))
        return is_buffer_handle(p, type) ? "buffer.clear" : NULL;
    if (is(member, "to_int")) return "to_int";
    if (is(member, "to_float")) return "to_float";
    if (is(member, "abs"))
        return type && record_get_kind(type) == T_FLOAT ? "compiler_member_fabs" : "compiler_member_abs_int";
    if (is(member, "isqrt")) return "compiler_member_isqrt";
    if (is(member, "sqrt")) return "compiler_member_sqrt";
    if (is(member, "floor")) return "compiler_member_floor";
    if (is(member, "ceil")) return "compiler_member_ceil";
    if (is(member, "round")) return "compiler_member_round";
    if (is(member, "sin")) return "compiler_member_sin";
    if (is(member, "cos")) return "compiler_member_cos";
    return NULL;
}

static Function *unqualified_call(Program *p, Node *node) {
    const char *receiver = record_get_parsing_receiver(node) ? receiver_function_name(record_get_span(node)) : NULL;
    Function *target = receiver ?
        find_function(p, (Span){.data = receiver, .len = strlen(receiver)}) :
        find_function(p, record_get_span(node));
    if (!target) return NULL;
    if (record_get_math(p) && record_get_span(node).source == record_get_math(p)) return target;
    if (record_get_native(target) && receiver) return target;
    if (record_get_native(target) && strncmp(record_get_native(target), "h_compiler_", 11) != 0 &&
        !(record_get_internal(p) && record_get_span(node).len >= 9 && strncmp(record_get_span(node).data, "compiler_", 9) == 0))
        return NULL;
    if (record_get_math(p) && record_get_name(target).source == record_get_math(p)) return NULL;
    return target;
}

static bool generic_function_accepts(Type *actual, Type *parameter, Function *target) {
    if (generic_value_type(actual, 0)) return true;
    return (record_get_kind(actual) == T_OWNED || record_get_kind(actual) == T_VIEW) &&
           !type_uses_generic(record_get_result(target), parameter);
}

static void prepare_generic_call(Program *p, Node *call, Function *target) {
    unsigned arity = 0;
    for (Type *param = record_get_generic_params(target); param; param = record_get_next(param)) arity++;
    if ((unsigned)record_get_op(call) > arity)
        error(p, record_get_span(call), "wrong number of function type arguments: expected at most %u, got %d",
              arity, record_get_op(call));
    for (Type *param = record_get_generic_params(target); param && record_get_id(param) < (unsigned)record_get_op(call); param = record_get_next(param))
        if (!generic_function_accepts(record_array_get_generic_arguments(call, record_get_id(param)), param, target))
            error(p, record_get_span(call), "generic type argument cannot escape its arena");
}

static void complete_generic_call(Program *p, Node *call, Function *target) {
    for (Type *param = record_get_generic_params(target); param; param = record_get_next(param)) {
        int64_t id = record_get_id(param);
        Type *slot = record_array_get_generic_arguments(call, id);
        if (!slot) {
            slot = record_get_default_type(param);
            record_array_set_generic_arguments(call, id, slot);
        }
        if (!slot)
            error(p, record_get_span(call), "cannot infer type argument '%.*s'", (int)record_get_name(param).len, record_get_name(param).data);
        if (!generic_function_accepts(slot, param, target))
            error(p, record_get_span(call), "generic type argument cannot escape its arena");
    }
}

static bool parameter_generics_bound(Type *type, Type **arguments) {
    if (record_get_kind(type) == T_GENERIC) {
        Type *argument = record_get_id(type) < 8 ? arguments[record_get_id(type)] : NULL;
        return argument != NULL && !type_has_generic(argument);
    }
    if (record_get_generic_params(type)) return false;
    if (record_get_template(type)) {
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            if (!parameter_generics_bound(record_array_get_type_args(type, i), arguments)) return false;
        return true;
    }
    if (record_get_kind(type) == T_ARRAY || record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT ||
        record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW)
        return parameter_generics_bound(record_get_element(type), arguments) &&
               (!record_get_failure(type) || parameter_generics_bound(record_get_failure(type), arguments));
    return true;
}

// Contextual constructors need a concrete expected parameter type. Use type
// arguments already fixed on this call (explicit or inferred from earlier
// arguments) when every generic placeholder in the parameter is bound.
static Type *call_parameter_type(Program *p, Node *call, Type *parameter) {
    if (!type_has_generic(parameter) || !record_get_function(call) || !record_get_generic_params(record_get_function(call)))
        return parameter;
    Type *arguments[8] = {0};
    for (Type *param = record_get_generic_params(record_get_function(call)); param; param = record_get_next(param))
        if (record_get_id(param) < 8) arguments[record_get_id(param)] = record_array_get_generic_arguments(call, record_get_id(param));
    if (!parameter_generics_bound(parameter, arguments)) return parameter;
    return specialize_type(p, parameter, arguments);
}

#ifndef HELIO_HOSTED
/* Recognize the removed owned-array-to-view call conversion so diagnostics
   can point at array.slice(source). Buffers keep their explicit handle APIs
   and their ordinary type-mismatch diagnostic. */
static bool owned_view_argument(Program *p, Type *actual, Type *expected) {
    return actual && expected && actual->kind == T_OWNED && expected->kind == T_VIEW &&
           actual->element != p->buffer_type && expected->element != p->buffer_type &&
           (actual->element == expected->element || expected->element->kind == T_GENERIC);
}
#endif

typedef struct Borrow {
    Symbol *b_symbol;
    struct Borrow *b_next;
} Borrow;

typedef struct BorrowFrame {
    Borrow *bf_saved;
    struct BorrowFrame *bf_outer;
} BorrowFrame;

typedef struct {
    Program *program;
    Symbol *scope;
#ifndef HELIO_HOSTED
    Function *function;
    Symbol *boundary;
    unsigned loops;
    unsigned stream_depth, loop_stream_depth;
    int64_t scope_depth, loop_depth;
#endif
    unsigned expression_depth;
    Borrow *borrows;
    BorrowFrame *borrow_frames;
} Check;

static void begin_borrows(Check *ctx) {
    BorrowFrame *frame = allocate(sizeof(*frame));
    *frame = (BorrowFrame){ctx->borrows, ctx->borrow_frames};
    ctx->borrows = NULL;
    ctx->borrow_frames = frame;
}

static void borrow_expression(Check *ctx, Node *node) {
    if (!ctx->borrow_frames || !node) return;
    if (record_get_kind(node) == N_CALL && record_get_function(node) && record_get_native(record_get_function(node)) &&
        is(record_get_name(record_get_function(node)), "array.slice") && record_get_a(node)) {
        borrow_expression(ctx, record_get_a(node));
        return;
    }
    if (record_get_kind(node) != N_NAME || !record_get_symbol(node) ||
        (record_get_kind(record_get_type(record_get_symbol(node))) != T_OWNED && record_get_kind(record_get_type(record_get_symbol(node))) != T_ARRAY)) return;
    Borrow *borrow = allocate(sizeof(*borrow));
    *borrow = (Borrow){record_get_symbol(node), ctx->borrows};
    ctx->borrows = borrow;
    record_add_borrow_count(record_get_symbol(node), 1);
}

static void end_borrows(Check *ctx) {
    BorrowFrame *frame = ctx->borrow_frames;
    if (!frame) h_fail("internal error: missing borrow frame");
    for (Borrow *borrow = ctx->borrows; borrow; borrow = borrow->b_next) {
        if (!record_get_borrow_count(borrow->b_symbol)) h_fail("internal error: invalid borrow count");
        record_add_borrow_count(borrow->b_symbol, -1);
    }
    ctx->borrows = frame->bf_saved;
    ctx->borrow_frames = frame->bf_outer;
}

static void check_unborrowed_mutation(Program *p, Symbol *symbol, Span span) {
    if (symbol && record_get_borrow_count(symbol))
        error(p, span, record_get_kind(record_get_type(symbol)) == T_OWNED ?
              "cannot mutate an owned array while it is borrowed" :
              "cannot mutate an array while it is borrowed");
}

static void check_unborrowed_move(Program *p, Symbol *symbol, Span span) {
    if (symbol && record_get_borrow_count(symbol))
        error(p, span, "cannot move an owned handle while it is borrowed");
}

static int argument_count(Node *node) {
    int count = 0;
    for (Node *arg = node; arg; arg = record_get_next(arg)) count++;
    return count;
}

static bool module_receiver_shape(Span module, Span member, Node *arguments) {
    if (is(module, "array")) return is(member, "slice");
    if (!is(module, "text")) return false;
    if (is(member, "byte")) return argument_count(arguments) != 2;
    if (is(member, "slice")) return argument_count(arguments) != 3;
    return false;
}

// Resolve receiver syntax that shares a spelling with a module-qualified call.
// A local binding named `array` makes `array.slice(...)` a text receiver unless
// a local module owns the basename; otherwise it remains the array library call.
// For `text.byte` and `text.slice`, the module arity keeps qualified calls
// usable when a local binding named `text` exists.
static void resolve_module_receiver(Check *ctx, Node *node) {
    if (!record_get_name(node).data || !module_receiver_shape(record_get_name(node), record_get_span(node), record_get_a(node)) ||
        local_module_import(ctx->program, record_get_name(node))) return;
    for (Symbol *symbol = ctx->scope; symbol; symbol = record_get_next(symbol)) {
        if (!same(record_get_name(symbol), record_get_name(node))) continue;
        Node *receiver = record_new_record(REC_NODE);
        record_set_kind(receiver, N_NAME);
        record_set_span(receiver, record_get_name(node));
        record_set_parent(receiver, node);
        record_set_next(receiver, record_get_a(node));
        record_set_a(node, receiver);
        record_set_name(node, (Span){0});
        record_set_parsing_receiver(node, true);
        return;
    }
}

// A local binding with the same name as a module retains zero-argument
// receiver form for that binding. Explicit arguments continue to denote the
// qualified library call.
static void resolve_text_receiver(Check *ctx, Node *node) {
    resolve_module_receiver(ctx, node);
    if (!record_get_name(node).data || record_get_a(node) || !zero_argument_member(record_get_span(node))) return;
    for (Symbol *symbol = ctx->scope; symbol; symbol = record_get_next(symbol)) {
        if (!same(record_get_name(symbol), record_get_name(node))) continue;
        Node *receiver = record_new_record(REC_NODE);
        record_set_kind(receiver, N_NAME);
        record_set_span(receiver, record_get_name(node));
        record_set_parent(receiver, node);
        record_set_a(node, receiver);
        record_set_name(node, (Span){0});
        record_set_parsing_receiver(node, true);
        return;
    }
}

static void automatic_collection(Node *node) {
    record_set_collection_form(node, COLLECTION_AUTOMATIC);
    record_set_origin_depth(node, 1); // Private storage has no lexical capability.
}

// Mutable bindings carry a conservative depth until all definitions are known.
static bool defer_escape(Node *node, int64_t depth) {
    if (depth < 1 || record_get_arena(node) || !record_get_type(node) || !type_is_scoped(record_get_type(node))) return false;
    record_set_deferred_escape(node, true);
    return true;
}

// Resolve owner fields before checking any uses, including forward references.
static void resolve_owner_fields(Program *p) {
    for (Type *t = record_get_types(p); t; t = record_get_next(t)) {
        for (Field *f = record_get_fields(t); f; f = record_get_next(f)) {
            if (record_get_kind(record_get_type(f)) != T_OWNER) continue;
            if (record_get_owner_field(t)) error(p, record_get_name(f), "struct can have only one arena owner");
            record_set_owner_field(t, f);
        }
    }
    for (Type *t = record_get_types(p); t; t = record_get_next(t)) {
        if ((record_get_element(t) && record_get_owner_field(record_get_element(t))) || (record_get_failure(t) && record_get_owner_field(record_get_failure(t))))
            error(p, record_get_name(t).data ? record_get_name(t) : record_get_name(record_get_element(t)), "owner struct cannot be a container element");
        for (Field *f = record_get_fields(t); f; f = record_get_next(f)) {
            if (record_get_owner_field(record_get_type(f))) error(p, record_get_name(f), "owner structs cannot be nested");
            if (!record_get_lifetime_name(f).data) {
                if (record_get_kind(record_get_type(f)) == T_STREAM)
                    error(p, record_get_name(f), "field cannot be a stream handle");
                if (type_is_scoped(record_get_type(f))) error(p, record_get_name(f), "field cannot be a scoped value");
                continue;
            }
            if (record_get_kind(record_get_type(f)) != T_OWNED && record_get_kind(record_get_type(f)) != T_VIEW &&
                !(record_get_generic_params(t) && record_get_kind(record_get_type(f)) == T_GENERIC))
                error(p, record_get_name(f), "only owned and view fields may use an in clause");
            if (!record_get_owner_field(t) || !same(record_get_lifetime_name(f), record_get_name(record_get_owner_field(t))))
                error(p, record_get_lifetime_name(f), "field association must name an arena_owner field");
            record_set_lifetime(f, record_get_owner_field(t));
        }
    }
}

static void link_parents(Node *node, Node *parent) {
    for (; node; node = record_get_next(node)) {
        record_set_parent(node, parent);
        link_parents(record_get_a(node), node);
        link_parents(record_get_b(node), node);
        link_parents(record_get_c(node), node);
    }
}

// The direct return consumes the owner and ends the borrow atomically.
static bool returning_owner(Node *name) {
    Node *init = record_get_parent(name);
    if (!init || record_get_kind(init) != N_INIT) return false;
    Node *literal = record_get_parent(init);
    return literal && record_get_kind(literal) == N_STRUCT && record_get_owner_field(record_get_annotation(literal)) &&
           same(record_get_span(init), record_get_name(record_get_owner_field(record_get_annotation(literal)))) &&
           record_get_parent(literal) && record_get_kind(record_get_parent(literal)) == N_RETURN;
}

static void check_owner_literal(Program *p, Node *node, Type *type) {
    Node *owner = NULL;
    for (Node *item = record_get_a(node); item; item = record_get_next(item))
        if (same(record_get_span(item), record_get_name(record_get_owner_field(type)))) owner = record_get_a(item);
    for (Node *item = record_get_a(node); item; item = record_get_next(item)) {
        Field *field = find_field(type, record_get_span(item));
        Node *value = record_get_a(item);
        if (record_get_lifetime(field)) {
            if (!owner || record_get_kind(owner) != N_NAME || !record_get_arena(value) ||
                record_get_borrow_source(record_get_arena(value)) != record_get_symbol(owner))
                error(p, record_get_span(value), "field does not belong to the supplied arena owner");
        } else if (record_get_origin_depth(value)) {
            error(p, record_get_span(value), "scoped value would escape its arena");
        }
    }
}

static void check_owner_projection(Program *p, Node *field, Type *type) {
    if (record_get_kind(record_get_a(field)) != N_NAME)
        error(p, record_get_span(field), "bind the owner struct before accessing its fields");
    if (record_get_kind(type) == T_OWNER)
        error(p, record_get_span(field), "cannot extract an arena owner from its struct");
    if (!type_is_scoped(type)) return;
    Node *use = record_get_parent(field);
    if (use && record_get_a(use) == field) {
        if (record_get_kind(use) == N_INDEX) return;
        if (record_get_kind(use) == N_FIELD && is(record_get_span(use), "len") && record_get_element(type) != record_get_buffer_type(p)) return;
        const char *operation = NULL;
        if (record_get_kind(use) == N_CALL && record_get_function(use) && record_get_native(record_get_function(use))) {
            if (is(record_get_name(record_get_function(use)), "array.capacity")) operation = "array.capacity";
            else if (is(record_get_name(record_get_function(use)), "buffer.len")) operation = "buffer.len";
            else if (is(record_get_name(record_get_function(use)), "buffer.capacity")) operation = "buffer.capacity";
            else if (is(record_get_name(record_get_function(use)), "buffer.string")) operation = "buffer.string";
        } else if ((record_get_kind(use) == N_FIELD && zero_argument_member(record_get_span(use))) ||
                   (record_get_kind(use) == N_CALL && record_get_parsing_receiver(use))) {
            operation = receiver_operation(p, record_get_span(use), type);
        }
        if (operation && (strcmp(operation, "array.capacity") == 0 ||
                          strcmp(operation, "buffer.len") == 0 ||
                          strcmp(operation, "buffer.capacity") == 0 ||
                          strcmp(operation, "buffer.string") == 0)) return;
    }
    error(p, record_get_span(field), "cannot extract an arena-backed field from its owner struct");
}

static void finish_value(Program *p, Node *node, Type *type) {
    if (record_get_kind(type) == T_TUPLE && record_get_kind(node) == N_CALL &&
        (!record_get_parent(node) || !((record_get_kind(record_get_parent(node)) == N_DESTRUCT && record_get_b(record_get_parent(node)) == node) ||
                             (record_get_kind(record_get_parent(node)) == N_RETURN && record_get_a(record_get_parent(node)) == node))))
        error(p, record_get_span(node), "multiple return call requires destructuring or return");
    if (record_get_kind(node) == N_CALL && record_get_fresh_result(record_get_function(node))) {
        record_set_collection_form(node, COLLECTION_FRESH_CALL);
        record_set_origin_depth(node, 1);
    }
    record_set_type(node, type);
    if (record_get_kind(node) == N_STRUCT && record_get_owner_field(type)) check_owner_literal(p, node, type);
    if (record_get_kind(node) == N_FIELD && record_get_owner_field(record_get_type(record_get_a(node))))
        check_owner_projection(p, node, type);
    if (record_get_kind(node) == N_ASSIGN) {
        Node *root = record_get_a(node);
        while (record_get_kind(root) == N_INDEX || record_get_kind(root) == N_FIELD) root = record_get_a(root);
        if (record_get_owner_field(record_get_type(root)) && root != record_get_a(node))
            error(p, record_get_span(node), "replace the whole owner struct instead of a field");
        // A mutable handle may have different origins on different paths.
        if (root == record_get_a(node) && type_is_scoped(record_get_type(root)) && record_get_arena(record_get_symbol(root)) != record_get_arena(record_get_b(node)))
            record_set_arena(record_get_symbol(root), NULL);
    }
    // Index evaluation runs after the handle was read. It must not transfer
    // or replace the struct that keeps that storage alive.
    if (record_get_kind(node) == N_NAME && record_get_owner_field(type) &&
        (!record_get_parent(node) || record_get_kind(record_get_parent(node)) != N_FIELD)) {
        for (Node *child = node; record_get_parent(child); child = record_get_parent(child)) {
            Node *index = record_get_parent(child);
            if (record_get_kind(index) == N_INDEX && record_get_b(index) == child && record_get_kind(record_get_a(index)) == N_FIELD &&
                record_get_symbol(record_get_a(record_get_a(index))) == record_get_symbol(node))
                error(p, record_get_span(node), "cannot move an owner struct during indexing");
        }
    }
}


static void check_owner_access(Check *ctx, Node *node) {
    if (!record_get_symbol(node) || record_get_kind(record_get_type(record_get_symbol(node))) != T_OWNER) return;
    for (Symbol *s = ctx->scope; s; s = record_get_next(s))
        if (record_get_borrow_source(s) == record_get_symbol(node) && !returning_owner(node))
            error(ctx->program, record_get_span(node), "arena owner is borrowed");
}

typedef struct {
    const char *b_name, *b_native;
    TypeKind b_result;
    unsigned b_argc;
    TypeKind b_args[7];
    bool b_internal;
} Builtin;

static Field *append_param(Field *last, Type *type) {
    Field *param = record_new_record(REC_FIELD);
    if (last) record_set_next(last, param);
    record_set_type(param, type);
    return param;
}

static void install_builtin(Program *p, const Builtin *builtin, bool math_private) {
    Function *function = record_new_record(REC_FUNCTION);
    record_set_name(function, (Span){(char *)builtin->b_name, strlen(builtin->b_name), 0, 0, NULL});
    record_set_result(function, primitive(p, builtin->b_result));
    record_set_native(function, builtin->b_native);
    record_set_math_private(function, math_private);
    record_set_next(function, record_get_functions(p));
    record_set_functions(p, function);
    Field *last = NULL;
    for (unsigned arg = 0; arg < builtin->b_argc; arg++) {
        Field *param = append_param(last, primitive(p, builtin->b_args[arg]));
        if (!last) record_set_params(function, param);
        last = param;
    }
}

static void install_typed_builtin(Program *p, const char *name, const char *native,
                                  Type *result, unsigned argc, Type **args) {
    Function *function = record_new_record(REC_FUNCTION);
    record_set_name(function, (Span){(char *)name, strlen(name), 0, 0, NULL});
    record_set_result(function, result);
    record_set_native(function, native);
    record_set_next(function, record_get_functions(p));
    record_set_functions(p, function);
    Field *last = NULL;
    for (unsigned arg = 0; arg < argc; arg++) {
        Field *param = append_param(last, args[arg]);
        if (!last) record_set_params(function, param);
        last = param;
    }
}

static void install_exported_builtin(Program *p, const char *module, const char *name,
                                     const char *public_name, const char *native,
                                     Type *result, unsigned argc, Type **args) {
    install_typed_builtin(p, name, native, result, argc, args);
    record_set_public_name(record_get_functions(p), public_name);
    record_set_builtin_module(record_get_functions(p), module);
}

static void mark_exported_builtin(Program *p, const char *name, const char *public_name,
                                  const char *module) {
    for (Function *function = record_get_functions(p); function; function = record_get_next(function))
        if (record_get_native(function) && is(record_get_name(function), name)) {
            record_set_public_name(function, public_name);
            record_set_builtin_module(function, module);
            return;
        }
    h_fail(format("internal error: missing builtin '%s'", name));
}

void install_math_builtins(Program *p) {
    static const Builtin math[] = {
        {"sqrt", "sqrt", T_FLOAT, 1, {T_FLOAT}, false},
        {"floor", "floor", T_FLOAT, 1, {T_FLOAT}, false},
        {"ceil", "ceil", T_FLOAT, 1, {T_FLOAT}, false},
        {"round", "round", T_FLOAT, 1, {T_FLOAT}, false},
        {"sin", "sin", T_FLOAT, 1, {T_FLOAT}, false},
        {"cos", "cos", T_FLOAT, 1, {T_FLOAT}, false},
        {"pow", "pow", T_FLOAT, 2, {T_FLOAT, T_FLOAT}, false},
        {"fabs", "fabs", T_FLOAT, 1, {T_FLOAT}, false}
    };
    for (size_t i = 0; i < sizeof(math) / sizeof(math[0]); i++) {
        Span name = {.data = math[i].b_name, .len = strlen(math[i].b_name), .source = record_get_math(p)};
        require_new_function(p, name);
        install_builtin(p, &math[i], false);
    }
    const Builtin domain_error = {"negative_isqrt", "h_fail", T_VOID, 0, {0}, false};
    install_builtin(p, &domain_error, true);
}

void install_builtins(Program *p) {
    static const Builtin builtins[] = {
        {"to_int", "h_int_from_float", T_INT, 1, {T_FLOAT}, false},
        {"to_float", "h_float_from_int", T_FLOAT, 1, {T_INT}, false},
        {"compiler_member_abs_int", "h_abs_int", T_INT, 1, {T_INT}, false},
        {"compiler_member_fabs", "fabs", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_isqrt", "h_isqrt", T_INT, 1, {T_INT}, false},
        {"compiler_member_sqrt", "sqrt", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_floor", "floor", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_ceil", "ceil", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_round", "round", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_sin", "sin", T_FLOAT, 1, {T_FLOAT}, false},
        {"compiler_member_cos", "cos", T_FLOAT, 1, {T_FLOAT}, false},
        {"print", "print", T_VOID, 1, {T_VOID}, false},
        {"println", "println", T_VOID, 1, {T_VOID}, false},
        {"eprint", "eprint", T_VOID, 1, {T_VOID}, false},
        {"eprintln", "eprintln", T_VOID, 1, {T_VOID}, false},
        {"read_file", "h_read_file", T_STRING, 1, {T_STRING}, false},
        {"write_file", "h_write_file", T_VOID, 2, {T_STRING, T_STRING}, false},
        {"file_open_read", "h_file_open_read", T_INT, 1, {T_STRING}, false},
        {"file_open_write", "h_file_open_write", T_INT, 1, {T_STRING}, false},
        {"file_open_append", "h_file_open_append", T_INT, 1, {T_STRING}, false},
        {"file_write", "h_file_write", T_VOID, 2, {T_INT, T_STRING}, false},
        {"file_close", "h_file_close", T_VOID, 1, {T_INT}, false},
        {"arg_count", "h_arg_count", T_INT, 0, {0}, false},
        {"arg_at", "h_arg_at", T_STRING, 1, {T_INT}, false},
        {"exit_code", "h_exit_code", T_VOID, 1, {T_INT}, false},
        {"array.push", "h_array_push", T_VOID, 0, {0}, false},
        {"array.pop", "h_array_pop", T_VOID, 0, {0}, false},
        {"array.capacity", "h_array_capacity", T_VOID, 0, {0}, false},
        {"array.alloc", "h_arena_fill", T_VOID, 0, {0}, false},
        {"array.slice", "h_view_slice", T_VOID, 0, {0}, false},
        {"arena.relocate", "h_arena_relocate", T_VOID, 0, {0}, false},
        {"compiler_text_size", "h_text_size", T_INT, 1, {T_STRING}, true},
        {"compiler_text_byte", "h_text_byte", T_INT, 2, {T_STRING, T_INT}, true},
        {"compiler_text_slice", "h_text_slice", T_STRING, 3, {T_STRING, T_INT, T_INT}, true},
        {"compiler_parse_error", "h_compiler_parse_error", T_VOID, 3, {T_INT, T_INT, T_STRING}, true},
        {"compiler_parse_get", "h_compiler_parse_get", T_INT, 1, {T_INT}, true},
        {"compiler_parse_set", "h_compiler_parse_set", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_valid_float", "h_compiler_valid_float", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_node", "h_compiler_node", T_INT, 3, {T_STRING, T_INT, T_INT}, true},
        {"compiler_node_children", "h_compiler_node_children", T_VOID, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_node_link", "h_compiler_node_link", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_node_detail", "h_compiler_node_detail", T_VOID, 4, {T_INT, T_INT, T_INT, T_BOOL}, true},
        {"compiler_node_name", "h_compiler_node_name", T_VOID, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_node_receiver", "h_compiler_node_receiver", T_VOID, 1, {T_INT}, true},
        {"compiler_branch_statement", "h_compiler_branch_statement", T_VOID, 1, {T_INT}, true},
        {"compiler_named_type", "h_compiler_named_type", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_generic_type", "h_compiler_generic_type", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_generic_default", "h_compiler_generic_default", T_VOID, 1, {T_INT}, true},
        {"compiler_call_type_arg", "h_compiler_call_type_arg", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_parse_generic_struct", "h_compiler_parse_generic_struct", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_parse_local_module", "h_compiler_parse_local_module", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_type_generic_arity", "h_compiler_type_generic_arity", T_INT, 1, {T_INT}, true},
        {"compiler_type_generic_params", "h_compiler_type_generic_params", T_VOID, 1, {T_INT}, true},
        {"compiler_generic_begin", "h_compiler_generic_begin", T_INT, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_generic_arg", "h_compiler_generic_arg", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_generic_end", "h_compiler_generic_end", T_INT, 1, {T_INT}, true},
        {"compiler_array_type", "h_compiler_array_type", T_INT, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_parse_is_scoped", "h_compiler_parse_is_scoped", T_BOOL, 1, {T_INT}, true},
        {"compiler_parse_is_generic", "h_compiler_parse_is_generic", T_BOOL, 1, {T_INT}, true},
        {"compiler_parse_has_generic", "h_compiler_parse_has_generic", T_BOOL, 1, {T_INT}, true},
        {"compiler_parse_is_open_array", "h_compiler_parse_is_open_array", T_BOOL, 1, {T_INT}, true},
        {"compiler_parse_tagged_type", "h_compiler_parse_tagged_type", T_INT, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_parse_buffer_type", "h_compiler_parse_buffer_type", T_INT, 2, {T_BOOL, T_INT}, true},
        {"compiler_module_type", "h_compiler_module_type", T_INT, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_type_is_void", "h_compiler_type_is_void", T_BOOL, 1, {T_INT}, true},
        {"compiler_type_declared", "h_compiler_type_declared", T_BOOL, 1, {T_INT}, true},
        {"compiler_declare_type", "h_compiler_declare_type", T_VOID, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_type_public", "h_compiler_type_public", T_VOID, 2, {T_INT, T_BOOL}, true},
        {"compiler_mark_enum", "h_compiler_mark_enum", T_VOID, 1, {T_INT}, true},
        {"compiler_type_fields", "h_compiler_type_fields", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_has_field", "h_compiler_has_field", T_BOOL, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_field", "h_compiler_field", T_INT, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_field_link", "h_compiler_field_link", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_field_default", "h_compiler_field_default", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_field_lifetime", "h_compiler_field_lifetime", T_VOID, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_require_new_function", "h_compiler_require_new_function", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_native_begin", "h_compiler_native_begin", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_native_function", "h_compiler_native_function", T_VOID, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_import_path", "h_compiler_import_path", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_import", "h_compiler_import", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_function", "h_compiler_function", T_VOID, 7, {T_INT, T_INT, T_INT, T_INT, T_INT, T_INT, T_BOOL}, true},
        {"compiler_return_shape", "h_compiler_return_shape", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_return_part", "h_compiler_return_part", T_VOID, 4, {T_INT, T_INT, T_INT, T_INT}, true},
        {"compiler_check_kind", "h_compiler_check_kind", T_STRING, 1, {T_INT}, true},
        {"compiler_check_child", "h_compiler_check_child", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_check_text", "h_compiler_check_text", T_STRING, 1, {T_INT}, true},
        {"compiler_check_op", "h_compiler_check_op", T_STRING, 1, {T_INT}, true},
        {"compiler_check_error", "h_compiler_check_error", T_VOID, 2, {T_INT, T_STRING}, true},
        {"compiler_check_depth", "h_compiler_check_depth", T_INT, 1, {T_BOOL}, true},
        {"compiler_check_primitive", "h_compiler_check_primitive", T_INT, 1, {T_INT}, true},
        {"compiler_check_type", "h_compiler_check_type", T_INT, 2, {T_INT, T_BOOL}, true},
        {"compiler_check_set_type", "h_compiler_check_set_type", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_context_tag", "h_compiler_check_context_tag", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_type_kind", "h_compiler_check_type_kind", T_INT, 1, {T_INT}, true},
        {"compiler_check_type_name", "h_compiler_check_type_name", T_STRING, 1, {T_INT}, true},
        {"compiler_check_element", "h_compiler_check_element", T_INT, 1, {T_INT}, true},
        {"compiler_check_failure", "h_compiler_check_failure", T_INT, 1, {T_INT}, true},
        {"compiler_check_is_scoped", "h_compiler_check_is_scoped", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_is_move_only", "h_compiler_check_is_move_only", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_array", "h_compiler_check_array", T_INT, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_check_math_constant", "h_compiler_check_math_constant", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_binding", "h_compiler_check_binding", T_INT, 1, {T_INT}, true},
        {"compiler_check_set_provenance", "h_compiler_check_set_provenance", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_bind_provenance", "h_compiler_check_bind_provenance", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_automatic_collection", "h_compiler_check_automatic_collection", T_VOID, 1, {T_INT}, true},
        {"compiler_check_memory_provenance", "h_compiler_check_memory_provenance", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_temporary_text", "h_compiler_check_temporary_text", T_INT, 1, {T_INT}, true},
        {"compiler_check_relocate", "h_compiler_check_relocate", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_require_parameter_arena", "h_compiler_check_require_parameter_arena", T_VOID, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_check_call_provenance", "h_compiler_check_call_provenance", T_VOID, 1, {T_INT}, true},
        {"compiler_check_return_arena", "h_compiler_check_return_arena", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_parameter_provenance", "h_compiler_check_parameter_provenance", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_mutable", "h_compiler_check_mutable", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_target", "h_compiler_check_target", T_INT, 1, {T_INT}, true},
        {"compiler_check_open_array_accepts", "h_compiler_check_open_array_accepts", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_check_generic_accepts", "h_compiler_check_generic_accepts", T_BOOL, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_check_parameter_type", "h_compiler_check_parameter_type", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_check_borrow_begin", "h_compiler_check_borrow_begin", T_VOID, 0, {0}, true},
        {"compiler_check_borrow_active", "h_compiler_check_borrow_active", T_BOOL, 0, {0}, true},
        {"compiler_check_borrow_add", "h_compiler_check_borrow_add", T_VOID, 1, {T_INT}, true},
        {"compiler_check_borrow_end", "h_compiler_check_borrow_end", T_VOID, 0, {0}, true},
        {"compiler_check_mutating", "h_compiler_check_mutating", T_VOID, 1, {T_INT}, true},
        {"compiler_check_specialize_call", "h_compiler_check_specialize_call", T_INT, 1, {T_INT}, true},
        {"compiler_check_params", "h_compiler_check_params", T_INT, 1, {T_INT}, true},
        {"compiler_check_result", "h_compiler_check_result", T_INT, 1, {T_INT}, true},
        {"compiler_check_result_lifetime", "h_compiler_check_result_lifetime", T_INT, 1, {T_INT}, true},
        {"compiler_check_native", "h_compiler_check_native", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_stream_type", "h_compiler_check_stream_type", T_INT, 0, {0}, true},
        {"compiler_check_stream_result", "h_compiler_check_stream_result", T_INT, 1, {T_INT}, true},
        {"compiler_check_mark_stream", "h_compiler_check_mark_stream", T_VOID, 1, {T_INT}, true},
        {"compiler_check_is_scoped_stream", "h_compiler_check_is_scoped_stream", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_function_stream_error", "h_compiler_check_function_stream_error", T_BOOL, 1, {T_INT}, true},

        {"compiler_check_receiver", "h_compiler_check_receiver", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_resolve_syntax", "h_compiler_check_resolve_syntax", T_VOID, 1, {T_INT}, true},
        {"compiler_check_receiver_target", "h_compiler_check_receiver_target", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_check_function_name", "h_compiler_check_function_name", T_STRING, 1, {T_INT}, true},
        {"compiler_check_rewrite_member", "h_compiler_check_rewrite_member", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_check_fields", "h_compiler_check_fields", T_INT, 1, {T_INT}, true},
        {"compiler_check_field_next", "h_compiler_check_field_next", T_INT, 1, {T_INT}, true},
        {"compiler_check_field_type", "h_compiler_check_field_type", T_INT, 1, {T_INT}, true},
        {"compiler_check_field_name", "h_compiler_check_field_name", T_STRING, 1, {T_INT}, true},
        {"compiler_check_field_lifetime", "h_compiler_check_field_lifetime", T_INT, 1, {T_INT}, true},
        {"compiler_check_default", "h_compiler_check_default", T_INT, 1, {T_INT}, true},
        {"compiler_check_argument", "h_compiler_check_argument", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_check_bind_argument", "h_compiler_check_bind_argument", T_VOID, 3, {T_INT, T_INT, T_INT}, true},
        {"compiler_check_scope", "h_compiler_check_scope", T_INT, 0, {0}, true},
        {"compiler_check_restore_scope", "h_compiler_check_restore_scope", T_VOID, 1, {T_INT}, true},
        {"compiler_check_bind_span", "h_compiler_check_bind_span", T_INT, 1, {T_INT}, true},
        {"compiler_check_param_span", "h_compiler_check_param_span", T_INT, 1, {T_INT}, true},
        {"compiler_check_function_span", "h_compiler_check_function_span", T_INT, 1, {T_INT}, true},
        {"compiler_check_span_error", "h_compiler_check_span_error", T_VOID, 2, {T_INT, T_STRING}, true},
        {"compiler_check_duplicate", "h_compiler_check_duplicate", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_check_declare", "h_compiler_check_declare", T_VOID, 4, {T_INT, T_INT, T_BOOL, T_INT}, true},
        {"compiler_check_is_var", "h_compiler_check_is_var", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_discard_branch", "h_compiler_check_discard_branch", T_VOID, 1, {T_INT}, true},
        {"compiler_check_body", "h_compiler_check_body", T_INT, 1, {T_INT}, true},
        {"compiler_check_save_params", "h_compiler_check_save_params", T_VOID, 1, {T_INT}, true},
        {"compiler_check_stops", "h_compiler_check_stops", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_set_stops", "h_compiler_check_set_stops", T_VOID, 2, {T_INT, T_BOOL}, true},
        {"compiler_check_scoped_type", "h_compiler_check_scoped_type", T_INT, 2, {T_INT, T_INT}, true},
        {"compiler_check_origin", "h_compiler_check_origin", T_INT, 1, {T_INT}, true},
        {"compiler_check_defer_escape", "h_compiler_check_defer_escape", T_BOOL, 2, {T_INT, T_INT}, true},
        {"compiler_check_set_origin", "h_compiler_check_set_origin", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_binding_depth", "h_compiler_check_binding_depth", T_INT, 2, {T_INT, T_BOOL}, true},
        {"compiler_check_lifetime", "h_compiler_check_lifetime", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_moved", "h_compiler_check_moved", T_BOOL, 1, {T_INT}, true},
        {"compiler_check_mark_moved", "h_compiler_check_mark_moved", T_VOID, 1, {T_INT}, true},
        {"compiler_check_move_snapshot", "h_compiler_check_move_snapshot", T_STRING, 0, {0}, true},
        {"compiler_check_restore_moves", "h_compiler_check_restore_moves", T_VOID, 2, {T_STRING, T_BOOL}, true},
        {"compiler_check_validate_match", "h_compiler_check_validate_match", T_VOID, 2, {T_INT, T_INT}, true},
        {"compiler_check_enum_case", "h_compiler_check_enum_case", T_INT, 1, {T_INT}, true},
        {"compiler_int_text", "h_compiler_int_text", T_STRING, 1, {T_INT}, true},
        {"compiler_emit", "h_compiler_emit", T_STRING, 2, {T_STRING, T_BOOL}, true},
        {"compiler_native", "h_compiler_native", T_INT, 5,
         {T_STRING, T_STRING, T_STRING, T_BOOL, T_BOOL}, true},
        {"compiler_check", "h_compiler_check_cli", T_INT, 1, {T_STRING}, true},
        {"compiler_lsp", "h_compiler_language_server", T_INT, 0, {0}, true},
        {"compiler_bootstrap", "h_compiler_bootstrap", T_INT, 0, {0}, true},
        {"compiler_usage", "h_compiler_usage", T_INT, 0, {0}, true},
        {"compiler_version", "h_compiler_version", T_STRING, 0, {0}, true}
    };
    for (size_t i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
        const Builtin *builtin = &builtins[i];
        if (builtin->b_internal && !record_get_internal(p)) continue;
        install_builtin(p, builtin, false);
    }
    mark_exported_builtin(p, "array.push", "push", "array");
    mark_exported_builtin(p, "array.pop", "pop", "array");
    mark_exported_builtin(p, "array.capacity", "capacity", "array");
    mark_exported_builtin(p, "array.alloc", "alloc", "array");
    mark_exported_builtin(p, "array.slice", "slice", "array");
    mark_exported_builtin(p, "arena.relocate", "relocate", "arena");
    Type *integer = primitive(p, T_INT);
    Type *string = primitive(p, T_STRING);
    Type *arena = record_get_arena_type(p);
    (void)arena;
    Field *io_operation = record_new_record(REC_FIELD);
    Field *io_kind = record_new_record(REC_FIELD);
    Field *io_message = record_new_record(REC_FIELD);
    record_set_name(io_operation, (Span){(char *)"operation", 9, 0, 0, NULL});
    record_set_type(io_operation, string);
    record_set_name(io_kind, (Span){(char *)"kind", 4, 0, 0, NULL});
    record_set_type(io_kind, string);
    record_set_name(io_message, (Span){(char *)"message", 7, 0, 0, NULL});
    record_set_type(io_message, string);
    record_set_next(io_operation, io_kind);
    record_set_next(io_kind, io_message);
    Type *io_error = record_new_record(REC_TYPE);
    record_set_kind(io_error, T_STRUCT);
    record_set_id(io_error, record_bump_type_id(p));
    record_set_name(io_error, (Span){(char *)"IoError", 7, 0, 0, NULL});
    record_set_fields(io_error, io_operation);
    record_set_declared(io_error, true);
    record_set_public(io_error, true);
    record_set_next(io_error, record_get_types(p));
    record_set_types(p, io_error);
    record_set_io_error_type(p, io_error);
    Type *stream = record_new_record(REC_TYPE);
    record_set_kind(stream, T_STREAM);
    record_set_id(stream, record_bump_type_id(p));
    record_set_name(stream, (Span){(char *)"Stream", 6, 0, 0, NULL});
    record_set_declared(stream, true);
    record_set_public(stream, true);
    record_set_next(stream, record_get_types(p));
    record_set_types(p, stream);
    record_set_stream_type(p, stream);
    install_exported_builtin(p, "arena", "arena.new", "new", "h_arena_init", record_get_owner_type(p), 0, NULL);
    install_exported_builtin(p, "arena", "arena.destroy", "destroy", "h_arena_destroy", primitive(p, T_VOID), 1, (Type *[]){record_get_owner_type(p)});
    Type *owned_buffer = scoped_type(p, T_OWNED, record_get_buffer_type(p));
    Type *floating = primitive(p, T_FLOAT);
    Type *option_int = tagged_type(p, integer, NULL, (Span){.data = "text.byte", .len = 9});
    Type *option_string = tagged_type(p, string, NULL, (Span){.data = "text.slice", .len = 10});
    Type *option_float = tagged_type(p, floating, NULL, (Span){.data = "parse_float", .len = 11});
    Type *byte_args[] = {string, integer};
    Type *slice_args[] = {string, integer, integer};
    Type *parse_args[] = {string};
    install_exported_builtin(p, "text", "text.byte", "byte", "h_text_byte_checked", option_int, 2, byte_args);
    install_exported_builtin(p, "text", "text.slice", "slice", "h_text_slice_checked", option_string, 3, slice_args);
    install_exported_builtin(p, "text", "parse_int", NULL, "h_parse_int", option_int, 1, parse_args);
    install_exported_builtin(p, "text", "parse_float", NULL, "h_parse_float", option_float, 1, parse_args);
    install_typed_builtin(p, "read_line", "h_read_line", option_string, 0, NULL);
    Type *file_args[] = {integer};
    install_typed_builtin(p, "file_read_line", "h_file_read_line", option_string, 1, file_args);
    Type *io_read_result = tagged_type(p, string, io_error,
        (Span){.data = "io.read_file_result", .len = 19});
    Type *io_write_result = tagged_type(p, integer, io_error,
        (Span){.data = "io.write_file_result", .len = 20});
    Type *io_read_args[] = {string};
    Type *io_write_args[] = {string, string};
    install_typed_builtin(p, "read_file_result", "h_read_file_result", io_read_result, 1, io_read_args);
    install_typed_builtin(p, "write_file_result", "h_write_file_result", io_write_result, 2, io_write_args);
    Type *stream_open_args[] = {string};
    Type *stream_line_args[] = {stream};
    Type *stream_write_args[] = {stream, string};
    Type *stream_read_result = tagged_type(p, option_string, io_error,
        (Span){.data = "io.stream_read_line", .len = 19});
    Type *stream_write_result = tagged_type(p, integer, io_error,
        (Span){.data = "io.stream_write", .len = 16});
    Type *stream_close_result = tagged_type(p, primitive(p, T_BOOL), io_error,
        (Span){.data = "io.stream_close", .len = 16});
    install_typed_builtin(p, "open_read", "h_stream_open_read", stream, 1, stream_open_args);
    install_typed_builtin(p, "open_write", "h_stream_open_write", stream, 1, stream_open_args);
    install_typed_builtin(p, "open_append", "h_stream_open_append", stream, 1, stream_open_args);
    install_typed_builtin(p, "stream_read_line", "h_stream_read_line_result", stream_read_result, 1, stream_line_args);
    install_typed_builtin(p, "stream_write", "h_stream_write_result", stream_write_result, 2, stream_write_args);
    install_typed_builtin(p, "stream_close", "h_stream_close_result", stream_close_result, 1, stream_line_args);
    Type *buffer_new_args[] = {arena};
    Type *buffer_capacity_args[] = {arena, integer};
    Type *buffer_args[] = {owned_buffer};
    Type *buffer_push_args[] = {owned_buffer, integer};
    Type *buffer_append_args[] = {owned_buffer, string};
    install_exported_builtin(p, "buffer", "buffer.new", "new", "h_buffer_new", owned_buffer, 1, buffer_new_args);
    record_set_result_lifetime(record_get_functions(p), record_get_params(record_get_functions(p)));
    install_exported_builtin(p, "buffer", "buffer.with_capacity", "with_capacity", "h_buffer_with_capacity", owned_buffer, 2, buffer_capacity_args);
    record_set_result_lifetime(record_get_functions(p), record_get_params(record_get_functions(p)));
    install_exported_builtin(p, "buffer", "buffer.len", "len", "h_buffer_len", integer, 1, buffer_args);
    install_exported_builtin(p, "buffer", "buffer.capacity", "capacity", "h_buffer_capacity", integer, 1, buffer_args);
    install_exported_builtin(p, "buffer", "buffer.clear", "clear", "h_buffer_clear", primitive(p, T_VOID), 1, buffer_args);
    install_exported_builtin(p, "buffer", "buffer.pop", "pop", "h_buffer_pop", integer, 1, buffer_args);
    install_exported_builtin(p, "buffer", "buffer.push", "push", "h_buffer_push_byte", primitive(p, T_VOID), 2, buffer_push_args);
    install_exported_builtin(p, "buffer", "buffer.append", "append", "h_buffer_append_text", primitive(p, T_VOID), 2, buffer_append_args);
    install_exported_builtin(p, "buffer", "buffer.string", "string", "h_buffer_string", string, 1, buffer_args);
}

// The source argument list stays intact for evaluation. This table maps
// signature slots to explicit expressions or already checked defaults.
static Node *bound_argument(Node *call, Field *parameter) {
    return record_arguments_get(call, record_get_param_index(parameter));
}

static void bind_argument(Node *call, Field *parameter, Node *argument) {
    if (argument) {
        record_set_parameter(argument, parameter);
        record_arguments_set(call, record_get_param_index(parameter),
            record_get_kind(argument) == N_NAMED_ARG ? record_get_a(argument) : argument);
    } else {
        record_arguments_set(call, record_get_param_index(parameter), record_get_default_value(parameter));
    }
}

static const char *type_name(Type *type) {
    if (record_get_kind(type) == T_TUPLE) {
        Buffer name = {0};
        append(&name, "(");
        for (Field *part = record_get_fields(type); part; part = record_get_next(part))
            append(&name, "%s%s", part == record_get_fields(type) ? "" : ", ", type_name(record_get_type(part)));
        append(&name, ")");
        return name.data;
    }
    if (record_get_kind(type) == T_GENERIC) return format("%.*s", (int)record_get_name(type).len, record_get_name(type).data);
    if (record_get_template(type)) {
        Buffer name = {0};
        append(&name, "%.*s[", (int)record_get_name(type).len, record_get_name(type).data);
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            append(&name, "%s%s", i ? ", " : "", type_name(record_array_get_type_args(type, i)));
        append(&name, "]");
        return name.data;
    }
    if (record_get_kind(type) == T_ARRAY)
        return format("[%s; %" PRId64 "]", type_name(record_get_element(type)), record_get_length(type));
    if (record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW)
        return format("%s[%s]", record_get_kind(type) == T_OWNED ? "owned" : "view", type_name(record_get_element(type)));
    if (record_get_kind(type) == T_OPTION) return format("option[%s]", type_name(record_get_element(type)));
    if (record_get_kind(type) == T_RESULT) return format("result[%s, %s]", type_name(record_get_element(type)), type_name(record_get_failure(type)));
    return format("%.*s", (int)record_get_name(type).len, record_get_name(type).data);
}

static Module *imported_module(Program *p, Span alias) {
    Module *found = NULL;
    for (Import *entry = record_get_imports(p); entry; entry = record_get_next(entry)) {
        Module *module = record_get_module(entry);
        if (!module || record_get_owner(entry) != alias.source) continue;
        Span name = {.data = record_get_alias(module), .len = strlen(record_get_alias(module))};
        if (!same(name, alias)) continue;
        if (found && found != module)
            error(p, alias, "ambiguous module name '%.*s'", (int)alias.len, alias.data);
        found = module;
    }
    return found;
}

static Type *declared_enum(Program *p, Module *module, Span name) {
    if (!module) return NULL;
    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        if (record_get_kind(type) == T_ENUM && !record_get_template(type) &&
            record_get_module(type) == module && same(record_get_name(type), name)) return type;
    return NULL;
}

// Resolve the type named by the qualifier of an enum case. Returns NULL when
// the node is not an enum type reference so ordinary field access can run.
static Type *enum_qualifier_type(Program *p, Node *qualifier) {
    if (record_get_kind(qualifier) == N_NAME) {
        Module *module = module_for_source(p, record_get_span(qualifier).source);
        return declared_enum(p, module, record_get_span(qualifier));
    }
    if (record_get_kind(qualifier) != N_FIELD || record_get_kind(record_get_a(qualifier)) != N_NAME)
        return NULL;
    Node *module_name = record_get_a(qualifier);
    Module *module = imported_module(p, record_get_span(module_name));
    if (!module) return NULL;
    Type *type = declared_enum(p, module, record_get_span(qualifier));
    if (!type) return NULL;
    Module *current = module_for_source(p, record_get_span(qualifier).source);
    if (current != module && record_get_declared(type) && !record_get_public(type))
        error(p, record_get_span(qualifier), "private member '%.*s'",
              (int)record_get_span(qualifier).len, record_get_span(qualifier).data);
    return type;
}

static Type *enum_case_expression(Program *p, Node *node) {
    if (record_get_kind(node) != N_FIELD) return NULL;
    Type *type = enum_qualifier_type(p, record_get_a(node));
    if (!type) return NULL;
    Field *item = find_field(type, record_get_span(node));
    if (!item)
        error(p, record_get_span(node), "unknown enum case '%.*s' for %s",
              (int)record_get_span(node).len, record_get_span(node).data, type_name(type));
    unsigned ordinal = 0;
    for (Field *field = record_get_fields(type); field && field != item; field = record_get_next(field))
        ordinal++;
    record_set_annotation(node, type);
    record_set_op(node, (int)ordinal);
    return type;
}

static void validate_enum_match_patterns(Program *p, Node *match, Type *type) {
    for (Node *arm = record_get_b(match); arm; arm = record_get_next(arm)) {
        if (!record_get_c(arm))
            error(p, record_get_span(arm), "enum match arm requires an enum case pattern such as %.*s.%.*s",
                  (int)record_get_name(type).len, record_get_name(type).data,
                  (int)record_get_span(arm).len, record_get_span(arm).data);
        if (record_get_b(arm) || record_get_name(arm).data)
            error(p, record_get_span(arm), "enum match pattern does not accept a payload");
        Type *pattern_type = enum_qualifier_type(p, record_get_c(arm));
        if (!pattern_type)
            error(p, record_get_span(arm), "enum match arm requires an enum case pattern");
        if (pattern_type != type)
            error(p, record_get_span(arm), "enum case belongs to %s, not %s",
                  type_name(pattern_type), type_name(type));
        Field *item = find_field(type, record_get_span(arm));
        if (!item)
            error(p, record_get_span(arm), "unknown enum case '%.*s' for %s",
                  (int)record_get_span(arm).len, record_get_span(arm).data, type_name(type));
        for (Node *prior = record_get_b(match); prior != arm; prior = record_get_next(prior))
            if (same(record_get_span(prior), record_get_span(arm)))
                error(p, record_get_span(arm), "duplicate match case");
        unsigned ordinal = 0;
        for (Field *field = record_get_fields(type); field && field != item; field = record_get_next(field))
            ordinal++;
        record_set_type(arm, type);
        record_set_op(arm, (int)ordinal);
    }
    unsigned ordinal = 0;
    for (Field *field = record_get_fields(type); field; field = record_get_next(field), ordinal++) {
        bool present = false;
        for (Node *arm = record_get_b(match); arm; arm = record_get_next(arm))
            if ((unsigned)record_get_op(arm) == ordinal) present = true;
        if (!present)
            error(p, record_get_span(match), "match pattern is not exhaustive: missing %.*s.%.*s",
                  (int)record_get_name(type).len, record_get_name(type).data,
                  (int)record_get_name(field).len, record_get_name(field).data);
    }
}

static void reject_bare_generic_struct(Program *p, Type *type, Span site, unsigned depth) {
    if (!type || depth > 64) return;
    if (record_get_kind(type) == T_STRUCT && record_get_module(type) &&
        module_for_source(p, site.source) != record_get_module(type) &&
        !(record_get_template(type) ? record_get_public(record_get_template(type)) : record_get_public(type)))
        error(p, site, "private member '%.*s'", (int)record_get_name(type).len, record_get_name(type).data);
    if (record_get_kind(type) == T_STRUCT && record_get_generic_params(type) && !record_get_template(type))
        error(p, site, "generic struct requires type arguments");
    if (record_get_kind(type) == T_ARRAY || record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT) {
        reject_bare_generic_struct(p, record_get_element(type), site, depth + 1);
        reject_bare_generic_struct(p, record_get_failure(type), site, depth + 1);
    }
    if (record_get_template(type))
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            reject_bare_generic_struct(p, record_array_get_type_args(type, i), site, depth + 1);
}

static void reject_bare_generic_annotations(Program *p, Node *node) {
    if (!node) return;
    reject_bare_generic_struct(p, record_get_annotation(node), record_get_span(node), 0);
    reject_bare_generic_annotations(p, record_get_a(node));
    reject_bare_generic_annotations(p, record_get_b(node));
    reject_bare_generic_annotations(p, record_get_c(node));
    reject_bare_generic_annotations(p, record_get_next(node));
}

// Move snapshots only contain the visible move-only bindings, innermost first.
static HString move_snapshot(Symbol *scope) {
    size_t count = 0;
    for (Symbol *symbol = scope; symbol; symbol = record_get_next(symbol))
        if (type_is_move_only(record_get_type(symbol))) count++;
    if (!count) return h_string("", 0);
    char *bits = h_allocate(count);
    size_t i = 0;
    for (Symbol *symbol = scope; symbol; symbol = record_get_next(symbol))
        if (type_is_move_only(record_get_type(symbol))) bits[i++] = record_get_moved(symbol);
    return h_string(bits, count);
}

static void restore_moves(Symbol *scope, HString bits, bool merge) {
    if (!bits.len) return;
    size_t i = 0;
    for (Symbol *symbol = scope; symbol; symbol = record_get_next(symbol))
        if (type_is_move_only(record_get_type(symbol)))
            record_set_moved(symbol, bits.data[i++]||(merge&&record_get_moved(symbol)));
}

static Node *pattern_child_node(Node *node) {
    return record_get_kind(node) == N_ARM ? record_get_b(node) : record_get_a(node);
}

static bool pattern_first_variant(Node *node) {
    return is(record_get_span(node), "some") || is(record_get_span(node), "ok");
}

static Type *tag_payload(Program *p, Node *node, Type *type) {
    if (record_get_kind(type) == T_OPTION) {
        if (is(record_get_span(node), "some")) return record_get_element(type);
        if (is(record_get_span(node), "none")) return NULL;
    }
    if (record_get_kind(type) == T_RESULT) {
        if (is(record_get_span(node), "ok")) return record_get_element(type);
        if (is(record_get_span(node), "err")) return record_get_failure(type);
    }
    error(p, record_get_span(node), "invalid variant '%.*s' for %s",
          (int)record_get_span(node).len, record_get_span(node).data, type_name(type));
    return NULL;
}

static const char *variant_spelling(Type *type, bool first) {
    if (record_get_kind(type) == T_OPTION) return first ? "some" : "none";
    return first ? "ok" : "err";
}

static Type *variant_payload(Type *type, bool first) {
    if (record_get_kind(type) == T_OPTION) return first ? record_get_element(type) : NULL;
    return first ? record_get_element(type) : record_get_failure(type);
}

static void check_pattern_variant(Program *p, Node *node, Type *type) {
    Type *payload = tag_payload(p, node, type);
    Node *child = pattern_child_node(node);
    bool binding = record_get_name(node).data != NULL;
    // A bare `none` payload is a binding named none for non-option payloads,
    // but the nested `none` variant when the payload itself is an option.
    if (payload && record_get_kind(payload) == T_OPTION && binding && !child && is(record_get_name(node), "none")) {
        Node *nested = record_new_record(REC_NODE);
        record_set_kind(nested, N_PATTERN);
        record_set_span(nested, record_get_name(node));
        if (record_get_kind(node) == N_ARM) record_set_b(node, nested);
        else record_set_a(node, nested);
        record_set_name(node, (Span){0});
        child = nested;
        binding = false;
    }
    if (!payload) {
        if (binding || child)
            error(p, record_get_span(node), "pattern does not accept a payload binding");
        record_set_type(node, NULL);
        return;
    }
    if (!binding && !child)
        error(p, record_get_span(node), "pattern requires a payload binding");
    record_set_type(node, payload);
    if (child) check_pattern_variant(p, child, payload);
}

static Node *pattern_overlap(Node *a, Node *b, Type *type) {
    if (pattern_first_variant(a) != pattern_first_variant(b)) return NULL;
    Node *ca = pattern_child_node(a);
    Node *cb = pattern_child_node(b);
    if (!ca || !cb) return b;
    Type *payload = variant_payload(type, pattern_first_variant(a));
    return pattern_overlap(ca, cb, payload);
}

typedef struct PatternRef {
    Node *pr_node;
    Node *pr_owner;
    struct PatternRef *pr_next;
} PatternRef;

static PatternRef *pattern_ref(Node *node, Node *owner) {
    PatternRef *ref = allocate(sizeof(*ref));
    *ref = (PatternRef){node, owner, NULL};
    return ref;
}

static char *missing_nested_pattern(Program *p, Type *type, PatternRef *refs, Node **span) {
    for (int pass = 0; pass < 2; pass++) {
        bool first = pass == 0;
        bool present = false, covers = false;
        PatternRef *children = NULL, **tail = &children;
        for (PatternRef *ref = refs; ref; ref = ref->pr_next) {
            if (pattern_first_variant(ref->pr_node) != first) continue;
            present = true;
            Node *child = pattern_child_node(ref->pr_node);
            if (!child) covers = true;
            else { *tail = pattern_ref(child, ref->pr_owner); tail = &(*tail)->pr_next; }
        }
        if (!present) {
            if (span && !*span && refs) *span = refs->pr_node;
            return format("%s", variant_spelling(type, first));
        }
        Type *payload = variant_payload(type, first);
        if (!payload || covers) continue;
        Node *inner_span = NULL;
        char *inner = missing_nested_pattern(p, payload, children, &inner_span);
        if (inner) {
            if (span) *span = inner_span ? inner_span : (refs ? refs->pr_node : NULL);
            return format("%s(%s)", variant_spelling(type, first), inner);
        }
    }
    return NULL;
}

static void validate_match_patterns(Program *p, Node *match, Type *type) {
    if (record_get_kind(type) == T_ENUM) {
        validate_enum_match_patterns(p, match, type);
        return;
    }
    for (Node *arm = record_get_b(match); arm; arm = record_get_next(arm))
        check_pattern_variant(p, arm, type);
    for (Node *a = record_get_b(match); a; a = record_get_next(a))
        for (Node *b = record_get_next(a); b; b = record_get_next(b)) {
            Node *conflict = pattern_overlap(a, b, type);
            if (!conflict) continue;
            bool duplicate = !pattern_child_node(a) && !pattern_child_node(b);
            if (duplicate) error(p, record_get_span(b), "duplicate match case");
            error(p, record_get_span(conflict), "overlapping match pattern");
        }
    bool has_first = false, has_second = false;
    for (Node *arm = record_get_b(match); arm; arm = record_get_next(arm)) {
        if (pattern_first_variant(arm)) has_first = true;
        else has_second = true;
    }
    if (!has_first || !has_second)
        error(p, record_get_span(match), "match requires both %s cases",
              record_get_kind(type) == T_OPTION ? "some and none" : "ok and err");
    for (int pass = 0; pass < 2; pass++) {
        bool first = pass == 0;
        Type *payload = variant_payload(type, first);
        if (!payload) continue;
        PatternRef *children = NULL, **tail = &children;
        bool present = false, covers = false;
        for (Node *arm = record_get_b(match); arm; arm = record_get_next(arm)) {
            if (pattern_first_variant(arm) != first) continue;
            present = true;
            Node *child = pattern_child_node(arm);
            if (!child) covers = true;
            else { *tail = pattern_ref(child, arm); tail = &(*tail)->pr_next; }
        }
        if (!present || covers) continue;
        Node *span = NULL;
        char *missing = missing_nested_pattern(p, payload, children, &span);
        if (missing)
            error(p, span ? record_get_span(span) : record_get_span(match),
                  "match pattern is not exhaustive: missing %s(%s)",
                  variant_spelling(type, first), missing);
    }
}

#ifndef HELIO_HOSTED
static const char *seed_rule(const char *operation, int lhs, int rhs, bool flag) {
    if (strcmp(operation, "type") == 0) return flag ? "" : "type mismatch";
    if (strcmp(operation, "assign") == 0) return flag ? "" : "cannot assign through a val binding";
    if (strcmp(operation, "duplicate") == 0) return flag ? "duplicate binding" : "";
    if (strcmp(operation, "print") == 0)
        return lhs >= T_INT && lhs <= T_STRING ? "" : "print expects a primitive value";
    if (strcmp(operation, "unary !") == 0) return lhs == T_BOOL ? "" : "expected bool operand";
    if (strcmp(operation, "unary +") == 0 || strcmp(operation, "unary -") == 0)
        return lhs == T_INT || lhs == T_FLOAT ? "" : "expected numeric operand";
    if (strcmp(operation, "unary ~") == 0)
        return lhs == T_INT ? "" : "bitwise complement requires an int operand";
    if (!flag) return "type mismatch";
    bool numeric = lhs == T_INT || lhs == T_FLOAT;
    if (strcmp(operation, "+") == 0 && lhs == T_STRING) return "";
    if (strcmp(operation, "&&") == 0 || strcmp(operation, "||") == 0)
        return lhs == T_BOOL ? "" : "logical operator requires bool operands";
    if (strcmp(operation, "==") == 0 || strcmp(operation, "!=") == 0)
        return lhs >= T_INT && lhs <= T_STRING ? "" : "equality requires primitive operands";
    if (strcmp(operation, "<") == 0 || strcmp(operation, ">") == 0 ||
        strcmp(operation, "<=") == 0 || strcmp(operation, ">=") == 0)
        return numeric || lhs == T_STRING ? "" : "ordering requires numbers or strings";
    if (strcmp(operation, "%") == 0)
        return rhs == T_INT ? "" : "remainder requires int operands";
    if (strcmp(operation, "&") == 0 || strcmp(operation, "|") == 0 ||
        strcmp(operation, "^") == 0 || strcmp(operation, "<<") == 0 || strcmp(operation, ">>") == 0)
        return lhs == T_INT ? "" : "bitwise operators require int operands";
    return numeric ? "" : "arithmetic requires numeric operands";
}

static const char *rule(const char *operation, Type *lhs, Type *rhs, bool flag) {
    int left = lhs ? lhs->kind : T_VOID;
    int right = rhs ? rhs->kind : T_VOID;
    return seed_rule(operation, left, right, flag);
}

static void require_type(Check *ctx, Span span, Type *actual, Type *expected) {
    if (expected->kind == T_ARRAY && expected->length == 0 && actual->kind == T_ARRAY &&
        actual->length > 0 && actual->element == expected->element) return;
    const char *reason = rule("type", actual, expected, actual == expected);
    if (*reason) error(ctx->program, span, "%s: expected %s, got %s",
                       reason, type_name(expected), type_name(actual));
}

static Symbol *lookup(Symbol *first, Symbol *end, Span name) {
    for (Symbol *symbol = first; symbol != end; symbol = symbol->next)
        if (same(symbol->name, name)) return symbol;
    return NULL;
}

static Symbol *bind(Check *ctx, Span name, Type *type, bool mutable) {
    bool duplicate = lookup(ctx->scope, ctx->boundary, name) != NULL;
    const char *reason = rule("duplicate", type, NULL, duplicate);
    if (*reason) error(ctx->program, name, "%s", reason);
    if (type->kind == T_VOID) error(ctx->program, name, "binding cannot have type void");
    Symbol *symbol = record_new_record(REC_SYMBOL);
    record_set_name(symbol, name);
    record_set_type(symbol, type);
    record_set_mutable(symbol, mutable);
    record_set_id(symbol, record_bump_symbol_id(ctx->program));
    record_set_next(symbol, ctx->scope);
    record_set_scope_depth(symbol, ctx->scope_depth);
    if (type->kind == T_ARENA) symbol->arena = symbol;
    ctx->scope = symbol;
    return symbol;
}

static Type *value_expected(Check *ctx, Node *node, Type *expected);
static Type *value(Check *ctx, Node *node) { return value_expected(ctx, node, NULL); }
static void statement(Check *ctx, Node *node);

static bool contextual_constructor(Span name) {
    return is(name, "some") || is(name, "none") || is(name, "ok") || is(name, "err");
}

static const char *contextual_hint(Span name) {
    if (is(name, "some")) return "tag option[T].some(value)";
    if (is(name, "none")) return "tag option[T].none()";
    if (is(name, "ok")) return "tag result[T, E].ok(value)";
    return "tag result[T, E].err(value)";
}

static void move_value(Check *ctx, Node *node, Type *type) {
    if (!type_is_move_only(type) || node->kind != N_NAME) return;
    if (node->symbol->stream_scoped)
        error(ctx->program, node->span,
              "scoped stream handle cannot be copied, moved, or closed manually");
    check_unborrowed_move(ctx->program, node->symbol, node->span);
    if (node->symbol->scope_depth < ctx->loop_depth)
        error(ctx->program, node->span, "cannot move an outer owned handle in a repeating loop");
    node->symbol->moved = true;
}

static void check_escape(Check *ctx, Node *node, int64_t depth) {
    if (node->origin_depth > depth && !defer_escape(node, depth))
        error(ctx->program, node->span, "scoped value would escape its arena");
}

static void temporary_text(Check *ctx, Node *node) {
    for (Symbol *symbol = ctx->scope; symbol; symbol = symbol->next) {
        if (symbol->type->kind == T_ARENA) {
            node->arena = symbol->arena;
            node->origin_depth = symbol->origin_depth;
            return;
        }
    }
}

static void discard_value(Check *ctx, Node *node) {
    value(ctx, node);
    if (node->kind == N_STREAM)
        error(ctx->program, node->span,
              "scoped stream result cannot be discarded; match it, bind it, or propagate with ?");
}

static Type *block_type_expected(Check *ctx, Node *block, bool function_body,
                                 bool wants_value, Type *expected) {
    Check inner = *ctx;
    if (!function_body) {
        inner.boundary = inner.scope;
        inner.scope_depth++;
    }
    for (Node *item = block->a; item; item = item->next) {
        statement(&inner, item);
        if (item->stops) block->stops = true;
    }
    Type *type = primitive(ctx->program, T_VOID);
    if (block->b) {
        if (wants_value) {
            type = value_expected(&inner, block->b, expected);
            if (type->kind == T_ARENA)
                error(ctx->program, block->b->span, "arena name can only be used by alloc");
            if (!(function_body && (ctx->function->result_lifetime || ctx->function->fresh_result)))
                check_escape(&inner, block->b, inner.scope_depth - 1);
            move_value(&inner, block->b, type);
            block->origin_depth = block->b->origin_depth;
        } else if (block->b->kind == N_IF_EXPR || block->b->kind == N_MATCH_EXPR) {
            block->b->kind = block->b->kind == N_MATCH_EXPR ? N_MATCH_STMT : N_IF_STMT;
            statement(&inner, block->b);
        } else {
            discard_value(&inner, block->b);
        }
        if (block->b->stops) block->stops = true;
    }
    return block->type = type;
}

static Type *block_type(Check *ctx, Node *block, bool function_body, bool wants_value) {
    return block_type_expected(ctx, block, function_body, wants_value, NULL);
}

static bool function_accepts_stream_error(Program *p, Function *function) {
    return function->result->kind == T_RESULT && function->result->failure == p->io_error_type;
}

static Type *check_stream(Check *ctx, Node *node) {
    Program *p = ctx->program;
    Type *path_type = value_expected(ctx, node->a, primitive(p, T_STRING));
    require_type(ctx, node->a->span, path_type, primitive(p, T_STRING));
    Check inner = *ctx;
    inner.scope_depth++;
    inner.boundary = inner.scope;
    inner.stream_depth++;
    Symbol *binding = bind(&inner, node->span, p->stream_type, false);
    binding->stream_scoped = true;
    node->symbol = binding;
    block_type(&inner, node->b, true, false);
    Type *result = tagged_type(p, primitive(p, T_BOOL), p->io_error_type, node->span);
    temporary_text(ctx, node);
    return result;
}

#else
// The hosted checker accesses C records through typed handles.
static Check *active_check;

void h_f_check_function(int64_t function);
int64_t h_f_native_text_use(HString native);
void h_f_check_defaults(int64_t function);
void h_f_check_entry(int64_t function);
int64_t h_f_scope_index(HString names, HString wanted);

static Symbol *lookup(Symbol *first, Symbol *end, Span name) {
    if (first == end) return NULL;
    Buffer snapshot = {0};
    for (Symbol *symbol = first; symbol != end; symbol = record_get_next(symbol))
        append(&snapshot, "%.*s\n", (int)record_get_name(symbol).len, record_get_name(symbol).data);
    int64_t index = h_f_scope_index(h_string(snapshot.data, snapshot.len), h_string(name.data, name.len));
    if (index < 0) return NULL;
    for (Symbol *symbol = first; symbol != end; symbol = record_get_next(symbol))
        if (index-- == 0) return symbol;
    h_fail("internal error: invalid scope index");
    return NULL;
}

static Check *current_check(void) {
    if (!active_check) h_fail("internal error: no active checker scope");
    return active_check;
}

static int64_t node_id(Node *node) {
    if (!node) return 0;
    return host_handle(node, HANDLE_NODE);
}

static int64_t type_id(Type *type) {
    if (!type) return 0;
    return host_handle(type, HANDLE_TYPE);
}

static int64_t field_id(Field *field) {
    if (!field) return 0;
    return host_handle(field, HANDLE_FIELD);
}

static void *check_record(int64_t handle, HandleKind kind) {
    return host_required(handle, kind);
}

static bool open_array(Type *type) { return type && record_get_kind(type) == T_ARRAY && record_get_length(type) == 0; }


static bool generic_accepts_inner(Program *p, Node *call, Type *actual, Type *expected) {
    if (record_get_kind(expected) == T_GENERIC) {
        int64_t id = record_get_id(expected);
        Type *slot = record_array_get_generic_arguments(call, id);
        if (!generic_function_accepts(actual, expected, record_get_function(call)))
            error(p, record_get_span(call), "generic type argument cannot escape its arena");
        if (!slot) {
            slot = actual;
            record_array_set_generic_arguments(call, id, slot);
        }
        return slot == actual;
    }
    if (record_get_kind(expected) == T_VIEW || record_get_kind(expected) == T_OWNED) {
        if (record_get_kind(actual) != record_get_kind(expected)) return false;
        if (!type_has_generic(record_get_element(expected))) return record_get_element(actual) == record_get_element(expected);
        return generic_accepts_inner(p, call, record_get_element(actual), record_get_element(expected));
    }
    if (!type_has_generic(expected)) return false;
    if (record_get_kind(actual) != record_get_kind(expected) ||
        (record_get_kind(expected) == T_ARRAY && record_get_length(expected) != 0 && record_get_length(actual) != record_get_length(expected))) return false;
    if (record_get_kind(expected) == T_ARRAY || record_get_kind(expected) == T_OPTION || record_get_kind(expected) == T_RESULT) {
        bool element = type_has_generic(record_get_element(expected)) ?
            generic_accepts_inner(p, call, record_get_element(actual), record_get_element(expected)) :
            record_get_element(actual) == record_get_element(expected);
        if (!element) return false;
        if (record_get_failure(expected))
            return type_has_generic(record_get_failure(expected)) ?
                generic_accepts_inner(p, call, record_get_failure(actual), record_get_failure(expected)) :
                record_get_failure(actual) == record_get_failure(expected);
        return true;
    }
    if (record_get_template(expected)) {
        if (record_get_template(actual) != record_get_template(expected)) return false;
        for (unsigned i = 0; i < record_get_type_arg_count(expected); i++)
            if (type_has_generic(record_array_get_type_args(expected, i)) ?
                !generic_accepts_inner(p, call, record_array_get_type_args(actual, i), record_array_get_type_args(expected, i)) :
                record_array_get_type_args(actual, i) != record_array_get_type_args(expected, i)) return false;
        return true;
    }
    return false;
}

static bool generic_accepts(Program *p, Node *call, Type *actual, Type *expected) {
    return generic_accepts_inner(p, call, actual, expected);
}

static void replace_generic_annotations(Program *p, Node *node, Type **arguments) {
    if (!node) return;
    if (record_get_annotation(node) && type_has_generic(record_get_annotation(node)))
        record_set_annotation(node, specialize_type(p,record_get_annotation(node),arguments));
    for (unsigned i = 0; i < 8; i++)
        if (record_array_get_generic_arguments(node, i) && type_has_generic(record_array_get_generic_arguments(node, i)))
            record_array_set_generic_arguments(node, i, specialize_type(p,record_array_get_generic_arguments(node, i),arguments));
    replace_generic_annotations(p, record_get_a(node), arguments);
    replace_generic_annotations(p, record_get_b(node), arguments);
    replace_generic_annotations(p, record_get_c(node), arguments);
    replace_generic_annotations(p, record_get_next(node), arguments);
}

bool h_compiler_check_generic_accepts(int64_t call_id, int64_t actual_id, int64_t expected_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    return generic_accepts(current_check()->program, call,
                           check_record(actual_id, HANDLE_TYPE), check_record(expected_id, HANDLE_TYPE));
}

int64_t h_compiler_check_parameter_type(int64_t call_id, int64_t parameter_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    Field *parameter = check_record(parameter_id, HANDLE_FIELD);
    return type_id(call_parameter_type(current_check()->program, call, record_get_type(parameter)));
}

void h_compiler_check_borrow_begin(void) {
    begin_borrows(current_check());
}

bool h_compiler_check_borrow_active(void) {
    return current_check()->borrow_frames != NULL;
}

void h_compiler_check_borrow_add(int64_t node_id) {
    borrow_expression(current_check(), check_record(node_id, HANDLE_NODE));
}

void h_compiler_check_borrow_end(void) {
    end_borrows(current_check());
}

void h_compiler_check_mutating(int64_t node_id) {
    Node *node = check_record(node_id, HANDLE_NODE);
    check_unborrowed_mutation(current_check()->program, record_get_symbol(node), record_get_span(node));
}

static Node *copy_node(Node *node) {
    if (!node) return NULL;
    Node *copy = record_new_record(REC_NODE);
    record_copy(copy, node);
    record_set_a(copy, copy_node(record_get_a(node))); record_set_b(copy, copy_node(record_get_b(node)));
    record_set_c(copy, copy_node(record_get_c(node))); record_set_next(copy, copy_node(record_get_next(node)));
    record_set_type(copy, NULL); record_set_symbol(copy, NULL); record_set_function(copy, NULL);
    record_set_arguments(copy, NULL); record_set_parameter(copy, NULL); record_set_arena(copy, NULL);
    record_set_origin_depth(copy, 0); record_set_stops(copy, false);
    return copy;
}

static Field *copy_params(Field *field, Node *call) {
    Field *first = NULL, *last = NULL;
    for (; field; field = record_get_next(field)) {
        Field *copy = record_new_record(REC_FIELD);
        record_copy(copy, field);
        record_set_next(copy, NULL); record_set_param_index(copy, 0);
        Type *call_args[8] = {0};
        for (int i = 0; i < 8; i++) call_args[i] = record_array_get_generic_arguments(call, i);
        if (open_array(record_get_type(field))) {
            Node *argument = record_arguments_get(call, record_get_param_index(field));
            Node *expression = argument && record_get_kind(argument) == N_NAMED_ARG ? record_get_a(argument) : argument;
            if (!expression || record_get_kind(record_get_type(expression)) != T_ARRAY || record_get_length(record_get_type(expression)) == 0 ||
                record_get_element(record_get_type(expression)) !=
                    specialize_type(current_check()->program, record_get_element(record_get_type(field)), call_args))
                error(current_check()->program, expression ? record_get_span(expression) : record_get_span(call),
                      "type mismatch: expected %s, got %s", type_name(record_get_type(field)),
                      expression ? type_name(record_get_type(expression)) : "missing argument");
            record_set_type(copy, record_get_type(expression));
        } else if (type_has_generic(record_get_type(field))) {
            record_set_type(copy, specialize_type(current_check()->program,
                record_get_type(field), call_args));
        }
        if (last) record_set_next(last, copy); else first = copy;
        last = copy;
    }
    return first;
}

static bool same_concrete_signature(Function *function, Function *base, Field *params, Node *call) {
    if (record_get_template(function) != base) return false;
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param))
        if (record_array_get_generic_arguments(function, record_get_id(param)) != record_array_get_generic_arguments(call, record_get_id(param))) return false;
    Field *left = record_get_params(function);
    for (Field *right = params; left && right; left = record_get_next(left), right = record_get_next(right))
        if (record_get_type(left) != record_get_type(right)) return false;
    return !left;
}

bool h_compiler_check_open_array_accepts(int64_t actual_id, int64_t expected_id) {
    Type *actual = check_record(actual_id, HANDLE_TYPE);
    Type *expected = check_record(expected_id, HANDLE_TYPE);
    return open_array(expected) && record_get_kind(actual) == T_ARRAY && record_get_length(actual) > 0 &&
           record_get_element(actual) == record_get_element(expected);
}

int64_t h_compiler_check_specialize_call(int64_t call_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    Function *base = record_get_function(call);
    complete_generic_call(current_check()->program, call, base);
    bool needs = false;
    for (Field *field = record_get_params(base); field; field = record_get_next(field)) if (open_array(record_get_type(field))) needs = true;
    if (record_get_generic_params(base)) needs = true;
    if (!needs) return host_handle(base, HANDLE_FUNCTION);
    Field *params = copy_params(record_get_params(base), call);
    Program *p = current_check()->program;
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate)) {
        if (same_concrete_signature(candidate, base, params, call)) {
            record_set_function(call, candidate);
            return host_handle(candidate, HANDLE_FUNCTION);
        }
    }
    unsigned count = 0;
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate))
        if (record_get_template(candidate) == base) count++;
    if (count >= 128) error(p, record_get_span(call), "specialization limit exceeded (128 per function)");
    Function *special = record_new_record(REC_FUNCTION);
    record_copy(special, base);
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param))
        record_array_set_generic_arguments(special, record_get_id(param), record_array_get_generic_arguments(call, record_get_id(param)));
    record_set_params(special, params); record_set_body(special, copy_node(record_get_body(base))); record_set_symbols(special, NULL);
    record_set_generic_params(special, NULL);
    Type *call_args[8] = {0};
    for (int i = 0; i < 8; i++) call_args[i] = record_array_get_generic_arguments(call, i);
    if (type_has_generic(record_get_result(base)))
        record_set_result(special, specialize_type(p, record_get_result(base), call_args));
    replace_generic_annotations(p, record_get_body(special), call_args);
    record_set_template(special, base); record_set_specialization_id(special, count+1); record_set_next(special, NULL);
    Function *last = NULL;
    for (Function *item = record_get_functions(p); item; item = record_get_next(item)) last = item;
    if (last) record_set_next(last, special); else record_set_functions(p, special);
    record_set_function(call, special);
    return host_handle(special, HANDLE_FUNCTION);
}

HString h_compiler_check_kind(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    const char *name = node_kind_name(record_get_kind(node));
    return h_string(name, strlen(name));
}

int64_t h_compiler_check_child(int64_t handle, int64_t index) {
    Node *node = check_record(handle, HANDLE_NODE);
    Node *children[] = {record_get_a(node), record_get_b(node), record_get_c(node), record_get_next(node)};
    return node_id(children[h_index(index, 4, "internal error: invalid checker child index")]);
}

HString h_compiler_check_text(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return h_string(record_get_span(node).data, record_get_span(node).len);
}

HString h_compiler_check_op(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    const char *op = spelling(record_get_op(node));
    return h_string(op, strlen(op));
}

void h_compiler_check_error(int64_t handle, HString message) {
    Node *node = check_record(handle, HANDLE_NODE);
    error(current_check()->program, record_get_span(node), "%.*s", (int)message.len, message.data);
}

int64_t h_compiler_check_depth(bool enter) {
    Check *ctx = current_check();
    return enter ? ++ctx->expression_depth : --ctx->expression_depth;
}

int64_t h_compiler_check_primitive(int64_t kind) {
    Program *p = current_check()->program;
    return type_id(primitive(p, (TypeKind)h_index(kind, 5, "internal error: invalid primitive kind")));
}

int64_t h_compiler_check_type(int64_t handle, bool annotation) {
    Node *node = check_record(handle, HANDLE_NODE);
    return type_id(annotation ? record_get_annotation(node) : record_get_type(node));
}

void h_compiler_check_set_type(int64_t handle, int64_t type) {
    Node *node = check_record(handle, HANDLE_NODE);
    finish_value(current_check()->program, node, check_record(type, HANDLE_TYPE));
}

void h_compiler_check_context_tag(int64_t handle, int64_t type) {
    Node *node = check_record(handle, HANDLE_NODE);
    record_set_kind(node, N_TAG);
    record_set_annotation(node, check_record(type,HANDLE_TYPE));
    record_set_function(node, NULL);
    record_set_name(node, (Span){0});
    record_set_arguments(node, NULL);
    record_set_parameter(node, NULL);
}

int64_t h_compiler_check_type_kind(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return record_get_kind(type);
}

HString h_compiler_check_type_name(int64_t handle) {
    const char *name = type_name(check_record(handle, HANDLE_TYPE));
    return h_string(name, strlen(name));
}

int64_t h_compiler_check_element(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return type_id(record_get_element(type));
}

int64_t h_compiler_check_failure(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return type_id(record_get_failure(type));
}

bool h_compiler_check_is_scoped(int64_t handle) {
    return type_is_scoped(check_record(handle, HANDLE_TYPE));
}

bool h_compiler_check_is_move_only(int64_t handle) {
    return type_is_move_only(check_record(handle, HANDLE_TYPE));
}

int64_t h_compiler_check_array(int64_t handle, int64_t element, int64_t length) {
    Node *node = check_record(handle, HANDLE_NODE);
    Type *type = array_type(current_check()->program, check_record(element, HANDLE_TYPE), length);
    if (!record_get_name(type).data) record_set_name(type, record_get_span(node));
    return type_id(type);
}

int64_t h_compiler_check_scoped_type(int64_t kind, int64_t element) {
    return type_id(scoped_type(current_check()->program, (TypeKind)kind,
                               host_record(element, HANDLE_TYPE)));
}

bool h_compiler_check_defer_escape(int64_t handle, int64_t depth) {
    return defer_escape(check_record(handle, HANDLE_NODE), depth);
}
int64_t h_compiler_check_origin(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_origin_depth(node);
}

void h_compiler_check_set_origin(int64_t handle, int64_t depth) {
    Node *node = check_record(handle, HANDLE_NODE);
    record_set_origin_depth(node, depth);
}

int64_t h_compiler_check_binding_depth(int64_t handle, bool origin) {
    Node *node = check_record(handle, HANDLE_NODE);
    return origin ? record_get_origin_depth(record_get_symbol(node)) : record_get_scope_depth(record_get_symbol(node));
}

void h_compiler_check_lifetime(int64_t depth, int64_t origin) {
    Symbol *symbol = current_check()->scope;
    record_set_scope_depth(symbol, depth);
    record_set_origin_depth(symbol, origin);
}

bool h_compiler_check_moved(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_moved(record_get_symbol(node));
}

void h_compiler_check_mark_moved(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    check_unborrowed_move(current_check()->program, record_get_symbol(node), record_get_span(node));
    record_set_moved(record_get_symbol(node), true);
}

HString h_compiler_check_move_snapshot(void) {
    return move_snapshot(current_check()->scope);
}

void h_compiler_check_restore_moves(HString bits, bool merge) {
    restore_moves(current_check()->scope, bits, merge);
}

void h_compiler_check_validate_match(int64_t handle, int64_t type) {
    validate_match_patterns(current_check()->program,
                            check_record(handle, HANDLE_NODE),
                            check_record(type, HANDLE_TYPE));
}

int64_t h_compiler_check_enum_case(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return type_id(enum_case_expression(current_check()->program, node));
}

int64_t h_compiler_check_binding(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    record_set_symbol(node, record_get_name(node).data?NULL:lookup(current_check()->scope,NULL,record_get_span(node)));
    check_owner_access(current_check(), node);
    if (record_get_symbol(node)) record_set_arena(node, record_get_arena(record_get_symbol(node)));
    return record_get_symbol(node) ? type_id(record_get_type(record_get_symbol(node))) : 0;
}

/* Compile-time identity, separate from scope depth for sibling arenas. */
void h_compiler_check_set_provenance(int64_t node_handle, int64_t source_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Node *source = check_record(source_handle, HANDLE_NODE);
    record_set_arena(node, record_get_arena(source));
}
void h_compiler_check_bind_provenance(int64_t owner_handle, int64_t source_handle) {
    Node *owner = check_record(owner_handle, HANDLE_NODE);
    Node *source = check_record(source_handle, HANDLE_NODE);
    if (record_get_symbol(owner)) record_set_arena(record_get_symbol(owner), record_get_arena(source));
}
void h_compiler_check_automatic_collection(int64_t handle) {
    automatic_collection(check_record(handle, HANDLE_NODE));
}
void h_compiler_check_memory_provenance(int64_t node_handle, int64_t arena_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Node *arena = check_record(arena_handle, HANDLE_NODE);
    record_set_arena(node, record_get_arena(arena));
}
int64_t h_compiler_check_temporary_text(int64_t node_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    for (Symbol *symbol = current_check()->scope; symbol; symbol = record_get_next(symbol)) {
        if (record_get_kind(record_get_type(symbol)) == T_ARENA) {
            record_set_arena(node, record_get_arena(symbol));
            return record_get_origin_depth(symbol);
        }
    }
    return 0;
}
void h_compiler_check_relocate(int64_t source_handle, int64_t destination_handle) {
    Node *source = check_record(source_handle, HANDLE_NODE);
    Node *destination = check_record(destination_handle, HANDLE_NODE);
    Symbol *from = record_get_symbol(source), *to = record_get_symbol(destination);
    if (record_get_borrow_source(from)) error(current_check()->program, record_get_span(source), "cannot relocate a borrowed arena");
    if (from == to || record_get_scope_depth(from) != record_get_scope_depth(to) + 1)
        error(current_check()->program, record_get_span(source), "relocation destination must be the enclosing arena");
    for (Symbol *symbol = current_check()->scope; symbol; symbol = record_get_next(symbol)) {
        if (symbol != from && record_get_arena(symbol) == from) {
            record_set_arena(symbol, to);
            record_set_origin_depth(symbol, record_get_origin_depth(to));
        }
    }
    record_set_moved(from, true);
}
void h_compiler_check_require_parameter_arena(int64_t node_handle, int64_t parameter_handle,
                                              int64_t arena_argument_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Field *parameter = check_record(parameter_handle, HANDLE_FIELD);
    Node *arena_argument = check_record(arena_argument_handle, HANDLE_NODE);
    if (record_get_lifetime(parameter) && record_get_arena(node) != record_get_arena(arena_argument))
        error(current_check()->program, record_get_span(node), "value is not associated with required arena '%.*s'",
              (int)record_get_name(record_get_lifetime(parameter)).len, record_get_name(record_get_lifetime(parameter)).data);
}
void h_compiler_check_call_provenance(int64_t call_handle) {
    Node *call = check_record(call_handle, HANDLE_NODE);
    if (!record_get_result_lifetime(record_get_function(call))) return;
    Node *argument = bound_argument(call, record_get_result_lifetime(record_get_function(call)));
    if (!argument) h_fail("internal error: missing arena argument");
    record_set_arena(call, record_get_arena(argument));
    record_set_origin_depth(call, record_get_origin_depth(argument));
}
void h_compiler_check_return_arena(int64_t expression_handle, int64_t function_handle) {
    Node *expression = check_record(expression_handle, HANDLE_NODE);
    Function *function = check_record(function_handle, HANDLE_FUNCTION);
    Symbol *wanted = record_get_result_lifetime(function) ?
        lookup(record_get_symbols(function), NULL, record_get_name(record_get_result_lifetime(function))) : NULL;
    if (!wanted || record_get_arena(expression) != record_get_arena(wanted))
        error(current_check()->program, record_get_span(expression),
              "returned value is not valid for the declared arena '%.*s'",
              record_get_result_lifetime(function) ? (int)record_get_name(record_get_result_lifetime(function)).len : 0,
              record_get_result_lifetime(function) ? record_get_name(record_get_result_lifetime(function)).data : "");
}
void h_compiler_check_parameter_provenance(int64_t parameter_handle, int64_t arena_handle) {
    Field *parameter = check_record(parameter_handle, HANDLE_FIELD);
    Field *arena = check_record(arena_handle, HANDLE_FIELD);
    Symbol *value = lookup(current_check()->scope, NULL, record_get_name(parameter));
    Symbol *capability = lookup(current_check()->scope, NULL, record_get_name(arena));
    if (!value || !capability) h_fail("internal error: missing parameter provenance");
    record_set_arena(value, record_get_arena(capability));
}

bool h_compiler_check_math_constant(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return math_constant_node(current_check()->program, node) != NULL;
}

bool h_compiler_check_mutable(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_symbol(node) && record_get_mutable(record_get_symbol(node));
}

int64_t h_compiler_check_target(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    Program *p = current_check()->program;
    resolve_text_receiver(current_check(), node);
    if (record_get_name(node).data) {
        if (is(record_get_name(node), "math")) {
            record_set_function(node, qualified_math_function(p,node));
        } else {
            Module *module = find_module(p, record_get_name(node));
            Function *candidate = find_qualified_function(p, module, record_get_span(node));
            if (candidate) {
                if (!record_get_public(candidate))
                    error(p, record_get_span(node), "private member '%.*s'", (int)record_get_span(node).len, record_get_span(node).data);
                record_set_function(node, candidate);
            }
        }
        if (!record_get_function(node)) error(p, record_get_span(node), "unknown export '%.*s'", (int)record_get_span(node).len, record_get_span(node).data);
    } else record_set_function(node, unqualified_call(p,node));
    if (record_get_function(node)) prepare_generic_call(p, node, record_get_function(node));
    return host_handle(record_get_function(node), HANDLE_FUNCTION);
}

int64_t h_compiler_check_params(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return field_id(record_get_params(function));
}

int64_t h_compiler_check_result(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return type_id(record_get_result(function));
}

int64_t h_compiler_check_result_lifetime(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return field_id(record_get_result_lifetime(function));
}

bool h_compiler_check_native(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return record_get_native(function) != NULL;
}

bool h_compiler_check_receiver(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_parsing_receiver(node);
}

void h_compiler_check_resolve_syntax(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    resolve_text_receiver(current_check(), node);
}

int64_t h_compiler_check_receiver_target(int64_t handle, int64_t type_handle) {
    Check *ctx = current_check();
    Program *p = ctx->program;
    Node *node = check_record(handle, HANDLE_NODE);
    Type *type = check_record(type_handle, HANDLE_TYPE);
    const char *operation = receiver_operation(p, record_get_span(node), type);
    if (!operation) return 0;
    Function *target = find_function(p, (Span){.data = operation, .len = strlen(operation)});
    if (!target) return 0;
    record_set_function(node, target);
    return host_handle(target, HANDLE_FUNCTION);
}

HString h_compiler_check_function_name(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return h_string(record_get_name(function).data, record_get_name(function).len);
}

bool h_compiler_check_rewrite_member(int64_t handle, int64_t type_handle) {
    Program *p = current_check()->program;
    Node *node = check_record(handle, HANDLE_NODE);
    Type *type = check_record(type_handle, HANDLE_TYPE);
    if (!zero_argument_member(record_get_span(node)) || !receiver_operation(p, record_get_span(node), type))
        return false;
    record_set_kind(node, N_CALL);
    record_set_parsing_receiver(node, true);
    record_set_name(node, (Span){0});
    return true;
}

int64_t h_compiler_check_fields(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return field_id(record_get_fields(type));
}

int64_t h_compiler_check_field_next(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return field_id(record_get_next(field));
}

int64_t h_compiler_check_field_type(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return type_id(record_get_type(field));
}

HString h_compiler_check_field_name(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return h_string(record_get_name(field).data ? record_get_name(field).data : "", record_get_name(field).len);
}

int64_t h_compiler_check_field_lifetime(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return field_id(record_get_lifetime(field));
}

int64_t h_compiler_check_default(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return node_id(record_get_default_value(field));
}

int64_t h_compiler_check_argument(int64_t call, int64_t parameter) {
    return node_id(bound_argument(check_record(call, HANDLE_NODE), check_record(parameter, HANDLE_FIELD)));
}

void h_compiler_check_bind_argument(int64_t call, int64_t parameter, int64_t argument) {
    bind_argument(check_record(call, HANDLE_NODE), check_record(parameter, HANDLE_FIELD),
                  host_record(argument, HANDLE_NODE));
}

int64_t h_compiler_check_scope(void) {
    Symbol *scope = current_check()->scope;
    if (!scope) return 0;
    return host_handle(scope, HANDLE_SYMBOL);
}

void h_compiler_check_restore_scope(int64_t scope) {
    current_check()->scope = host_record(scope, HANDLE_SYMBOL);
}

static int64_t span_record(Span span) {
    void *record = record_new_record(REC_SPAN);
    record_set_span(record, span);
    return host_handle(record, HANDLE_SPAN);
}

int64_t h_compiler_check_bind_span(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    if ((record_get_kind(node) == N_ARM || record_get_kind(node) == N_PATTERN) && !record_get_name(node).data) return 0;
    Span binding = record_get_kind(node) == N_RANGE || record_get_kind(node) == N_FOREACH ||
                   record_get_kind(node) == N_ARM || record_get_kind(node) == N_PATTERN ?
        record_get_name(node) : record_get_span(node);
    return span_record(binding);
}

int64_t h_compiler_check_param_span(int64_t handle) {
    Field *parameter = check_record(handle, HANDLE_FIELD);
    return span_record(record_get_name(parameter));
}

int64_t h_compiler_check_function_span(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return span_record(record_get_name(function));
}

void h_compiler_check_span_error(int64_t handle, HString message) {
    Span span = record_get_span(check_record(handle, HANDLE_SPAN));
    error(current_check()->program, span, "%.*s", (int)message.len, message.data);
}

bool h_compiler_check_duplicate(int64_t handle, int64_t boundary) {
    Span span = record_get_span(check_record(handle, HANDLE_SPAN));
    Symbol *end = host_record(boundary, HANDLE_SYMBOL);
    return lookup(current_check()->scope, end, span) != NULL;
}

void h_compiler_check_declare(int64_t handle, int64_t type, bool mutable, int64_t owner) {
    Check *ctx = current_check();
    Span name = record_get_span(check_record(handle, HANDLE_SPAN));
    Type *binding_type = check_record(type, HANDLE_TYPE);
    Symbol *symbol = record_new_record(REC_SYMBOL);
    record_set_name(symbol, name);
    record_set_type(symbol, binding_type);
    record_set_mutable(symbol, mutable);
    record_set_id(symbol, record_bump_symbol_id(ctx->program));
    record_set_next(symbol, ctx->scope);
    if (record_get_kind(binding_type) == T_ARENA) record_set_arena(symbol, symbol);
    ctx->scope = symbol;
    if (owner) {
        Node *node = check_record(owner, HANDLE_NODE);
        if (record_get_kind(node) == N_ARENA && record_get_b(node)) record_set_borrow_source(symbol, record_get_symbol(record_get_b(node)));
        record_set_symbol(node, symbol);
    }
}

bool h_compiler_check_is_var(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_mutable(node);
}

void h_compiler_check_discard_branch(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    record_set_kind(node, record_get_kind(node)==N_MATCH_EXPR?N_MATCH_STMT:N_IF_STMT);
}

int64_t h_compiler_check_body(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return node_id(record_get_body(function));
}

void h_compiler_check_save_params(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    record_set_symbols(function, current_check()->scope);
}

bool h_compiler_check_stops(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_stops(node);
}

void h_compiler_check_set_stops(int64_t handle, bool stops) {
    Node *node = check_record(handle, HANDLE_NODE);
    record_set_stops(node, stops);
}

int64_t h_compiler_check_stream_type(void) {
    return type_id(record_get_stream_type(current_check()->program));
}

int64_t h_compiler_check_stream_result(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    Program *p = current_check()->program;
    return type_id(tagged_type(p, primitive(p, T_BOOL), record_get_io_error_type(p), record_get_span(node)));
}

void h_compiler_check_mark_stream(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    if (!record_get_symbol(node)) h_fail("internal error: missing stream binding");
    record_set_stream_scoped(record_get_symbol(node), true);
}

bool h_compiler_check_is_scoped_stream(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return record_get_kind(node) == N_NAME && record_get_symbol(node) && record_get_stream_scoped(record_get_symbol(node));
}

bool h_compiler_check_function_stream_error(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    Program *p = current_check()->program;
    return record_get_kind(record_get_result(function)) == T_RESULT && record_get_failure(record_get_result(function)) == record_get_io_error_type(p);
}

#endif

#ifndef HELIO_HOSTED
static bool seed_open_array(Type *type) { return type && type->kind == T_ARRAY && type->length == 0; }

static bool seed_generic_accepts_inner(Check *ctx, Node *call, Type *actual, Type *expected) {
    Program *p = ctx->program;
    if (expected->kind == T_GENERIC) {
        Type **slot = &call->generic_arguments[expected->id];
        if (!generic_function_accepts(actual, expected, call->function))
            error(p, call->span, "generic type argument cannot escape its arena");
        if (!*slot) *slot = actual;
        return *slot == actual;
    }
    if (expected->kind == T_VIEW || expected->kind == T_OWNED) {
        if (actual->kind != expected->kind) return false;
        if (!type_has_generic(expected->element)) return actual->element == expected->element;
        return seed_generic_accepts_inner(ctx, call, actual->element, expected->element);
    }
    if (!type_has_generic(expected)) return false;
    if (actual->kind != expected->kind ||
        (expected->kind == T_ARRAY && expected->length != 0 && actual->length != expected->length)) return false;
    if (expected->kind == T_ARRAY || expected->kind == T_OPTION || expected->kind == T_RESULT) {
        bool element = type_has_generic(expected->element) ?
            seed_generic_accepts_inner(ctx, call, actual->element, expected->element) :
            actual->element == expected->element;
        if (!element) return false;
        if (expected->failure)
            return type_has_generic(expected->failure) ?
                seed_generic_accepts_inner(ctx, call, actual->failure, expected->failure) :
                actual->failure == expected->failure;
        return true;
    }
    if (expected->template) {
        if (actual->template != expected->template) return false;
        for (unsigned i = 0; i < expected->type_arg_count; i++)
            if (type_has_generic(expected->type_args[i]) ?
                !seed_generic_accepts_inner(ctx, call, actual->type_args[i], expected->type_args[i]) :
                actual->type_args[i] != expected->type_args[i]) return false;
        return true;
    }
    return false;
}

static bool seed_generic_accepts(Check *ctx, Node *call, Type *actual, Type *expected) {
    return seed_generic_accepts_inner(ctx, call, actual, expected);
}

static void seed_replace_generic_annotations(Program *p, Node *node, Type **arguments) {
    if (!node) return;
    if (node->annotation && type_has_generic(node->annotation))
        node->annotation = specialize_type(p, node->annotation, arguments);
    for (unsigned i = 0; i < 8; i++)
        if (node->generic_arguments[i] && type_has_generic(node->generic_arguments[i]))
            node->generic_arguments[i] = specialize_type(p, node->generic_arguments[i], arguments);
    seed_replace_generic_annotations(p, node->a, arguments);
    seed_replace_generic_annotations(p, node->b, arguments);
    seed_replace_generic_annotations(p, node->c, arguments);
    seed_replace_generic_annotations(p, node->next, arguments);
}

static Node *seed_copy_node(Node *node) {
    if (!node) return NULL;
    Node *copy = record_new_record(REC_NODE);
    record_copy(copy, node);
    copy->a = seed_copy_node(node->a); copy->b = seed_copy_node(node->b);
    copy->c = seed_copy_node(node->c); copy->next = seed_copy_node(node->next);
    copy->type = NULL; copy->symbol = NULL; copy->function = NULL;
    copy->arguments = NULL; copy->parameter = NULL; copy->arena = NULL;
    copy->origin_depth = 0; copy->stops = false;
    return copy;
}

static Field *seed_copy_params(Program *program, Field *field, Node *call) {
    Field *first = NULL, **tail = &first;
    for (; field; field = field->next) {
        Field *copy = record_new_record(REC_FIELD); record_copy(copy, field); copy->next = NULL; copy->param_index = 0;
        if (seed_open_array(field->type)) {
            Node *argument = record_arguments_get(call, field->param_index);
            Node *expression = argument && argument->kind == N_NAMED_ARG ? argument->a : argument;
            if (!expression || expression->type->kind != T_ARRAY || expression->type->length == 0 ||
                expression->type->element !=
                    specialize_type(program, field->type->element, call->generic_arguments))
                h_fail("internal error: invalid array specialization");
            copy->type = expression->type;
        } else if (type_has_generic(field->type)) {
            copy->type = specialize_type(program, field->type,
                                         call->generic_arguments);
        }
        *tail = copy; tail = &copy->next;
    }
    return first;
}

static Function *seed_specialize(Check *ctx, Node *call, Function *base) {
    complete_generic_call(ctx->program, call, base);
    bool needs = false;
    for (Field *field = base->params; field; field = field->next) if (seed_open_array(field->type)) needs = true;
    if (base->generic_params) needs = true;
    if (!needs) return base;
    Field *params = seed_copy_params(ctx->program, base->params, call);
    for (Function *candidate = ctx->program->functions; candidate; candidate = candidate->next) {
        if (candidate->template != base) continue;
        bool same_types = true;
        for (Type *param = base->generic_params; param; param = param->next)
            if (candidate->generic_arguments[param->id] != call->generic_arguments[param->id]) same_types = false;
        if (!same_types) continue;
        Field *a = candidate->params, *b = params;
        while (a && b && a->type == b->type) { a = a->next; b = b->next; }
        if (!a && !b) return candidate;
    }
    unsigned count = 0;
    for (Function *candidate = ctx->program->functions; candidate; candidate = candidate->next)
        if (candidate->template == base) count++;
    if (count >= 128) error(ctx->program, call->span, "specialization limit exceeded (128 per function)");
    Function *copy = record_new_record(REC_FUNCTION); record_copy(copy, base);
    for (Type *param = base->generic_params; param; param = param->next)
        copy->generic_arguments[param->id] = call->generic_arguments[param->id];
    copy->params = params; copy->body = seed_copy_node(base->body); copy->symbols = NULL;
    copy->generic_params = NULL;
    if (type_has_generic(base->result))
        copy->result = specialize_type(ctx->program, base->result, call->generic_arguments);
    seed_replace_generic_annotations(ctx->program, copy->body, call->generic_arguments);
    copy->template = base; copy->specialization_id = count + 1; copy->next = NULL;
    Function **tail = &ctx->program->functions; while (*tail) tail = &(*tail)->next; *tail = copy;
    return copy;
}

static void check_match_subject(Check *ctx, Node *node, Type *type) {
    Program *p = ctx->program;
    if (type->kind != T_OPTION && type->kind != T_RESULT && type->kind != T_ENUM)
        error(p, node->a->span, "match requires an option, result, or enum");
    move_value(ctx, node->a, type);
    validate_match_patterns(p, node, type);
}

static Type *tag_value(Check *ctx, Node *node) {
    Program *p = ctx->program;
    Type *type = node->annotation;
    if (type->kind != T_OPTION && type->kind != T_RESULT)
        error(p, node->span, "tag requires an option or result type");
    Type *payload = tag_payload(p, node, type);
    if ((payload != NULL) != (node->a != NULL))
        error(p, node->span, "%s", payload ? "variant requires a payload" : "variant does not accept a payload");
    if (payload) {
        require_type(ctx, node->a->span, value_expected(ctx, node->a, payload), payload);
        move_value(ctx, node->a, payload);
        node->origin_depth = node->a->origin_depth;
    }
    return type;
}

static Type *contextual_tag(Check *ctx, Node *node, Type *expected) {
    Program *p = ctx->program;
    Span name = node->span;
    if (!expected)
        error(p, name, "contextual constructor '%.*s' requires an expected option or result type; use %s",
              (int)name.len, name.data, contextual_hint(name));
    if (expected->kind != T_OPTION && expected->kind != T_RESULT)
        error(p, name, "contextual constructor '%.*s' requires an option or result type, got %s; use %s",
              (int)name.len, name.data, type_name(expected), contextual_hint(name));
    bool has_payload = is(name, "some") || is(name, "ok") || is(name, "err");
    unsigned count = 0;
    for (Node *arg = node->a; arg; arg = arg->next) {
        if (arg->kind == N_NAMED_ARG)
            error(p, arg->span, "contextual constructor '%.*s' does not accept named arguments",
                  (int)name.len, name.data);
        count++;
    }
    if (has_payload && count != 1) {
        if (!count) error(p, name, "variant requires a payload");
        error(p, name, "contextual constructor '%.*s' expects one argument",
              (int)name.len, name.data);
    }
    if (!has_payload && count != 0)
        error(p, name, "variant does not accept a payload");
    node->kind = N_TAG;
    node->annotation = expected;
    node->function = NULL;
    node->name = (Span){0};
    node->arguments = NULL;
    node->parameter = NULL;
    return tag_value(ctx, node);
}

static void bind_match_pattern(Check *ctx, Node *pattern, int64_t origin) {
    if (pattern->name.data) {
        pattern->symbol = bind(ctx, pattern->name, pattern->type, false);
        if (type_is_scoped(pattern->type)) pattern->symbol->origin_depth = origin;
    }
    Node *child = pattern_child_node(pattern);
    if (child) bind_match_pattern(ctx, child, origin);
}

static Type *match_arm_type(Check *ctx, Node *arm, bool wants_value, int64_t origin,
                            Type *expected) {
    Check inner = *ctx;
    inner.boundary = inner.scope;
    inner.scope_depth++;
    bind_match_pattern(&inner, arm, origin);
    return block_type_expected(&inner, arm->a, true, wants_value, expected);
}

static Type *conditional_type_expected(Check *ctx, Node *node, bool wants_value, Type *expected) {
    Program *p = ctx->program;
    bool match = node->kind == N_MATCH_EXPR || node->kind == N_MATCH_STMT;
    Type *subject = value(ctx, node->a);
    if (match) check_match_subject(ctx, node, subject);
    else require_type(ctx, node->a->span, subject, primitive(p, T_BOOL));

    HString before = move_snapshot(ctx->scope);
    if (match) {
        HString combined = {0};
        bool have_combined = false;
        bool have_type = false, all_stop = true;
        Type *branch_type = NULL, *last_type = primitive(p, T_VOID);
        int64_t max_depth = 0;
        for (Node *arm = node->b; arm; arm = arm->next) {
            restore_moves(ctx->scope, before, false);
            Type *arm_type = match_arm_type(ctx, arm, wants_value, node->a->origin_depth, expected);
            Node *body = arm->a;
            last_type = arm_type;
            bool stops = body->stops;
            if (!stops) {
                all_stop = false;
                if (wants_value) {
                    if (have_type) require_type(ctx, body->span, arm_type, branch_type);
                    else { branch_type = arm_type; have_type = true; }
                }
                if (body->origin_depth > max_depth) max_depth = body->origin_depth;
            }
            HString after = move_snapshot(ctx->scope);
            if (!stops) {
                if (!have_combined) { combined = after; have_combined = true; }
                else {
                    restore_moves(ctx->scope, combined, true);
                    combined = move_snapshot(ctx->scope);
                }
            }
        }
        if (have_combined) restore_moves(ctx->scope, combined, false);
        node->stops = all_stop;
        if (!wants_value) return node->type = primitive(p, T_VOID);
        node->origin_depth = max_depth;
        return node->type = have_type ? branch_type : last_type;
    }
    Node *yes_body = node->b;
    Type *yes = block_type_expected(ctx, yes_body, false, wants_value, expected);
    Node *no_body = node->c;
    if (!no_body) {
        if (wants_value) error(p, node->span, "if expression requires an else branch");
        if (yes_body->stops) restore_moves(ctx->scope, before, false);
        return node->type = primitive(p, T_VOID);
    }
    HString after_yes = move_snapshot(ctx->scope);
    restore_moves(ctx->scope, before, false);
    Type *no;
    if (no_body->kind == N_BLOCK) no = block_type_expected(ctx, no_body, false, wants_value, expected);
    else no = conditional_type_expected(ctx, no_body, wants_value, expected);
    if (!yes_body->stops) restore_moves(ctx->scope, after_yes, !no_body->stops);
    node->stops = yes_body->stops && no_body->stops;
    if (!wants_value) return node->type = primitive(p, T_VOID);
    if (!yes_body->stops && !no_body->stops) require_type(ctx, no_body->span, no, yes);
    int64_t yes_depth = yes_body->stops ? 0 : yes_body->origin_depth;
    int64_t no_depth = no_body->stops ? 0 : no_body->origin_depth;
    node->origin_depth = yes_depth > no_depth ? yes_depth : no_depth;
    return node->type = yes_body->stops ? no : yes;
}

static Type *conditional_type(Check *ctx, Node *node, bool wants_value) {
    return conditional_type_expected(ctx, node, wants_value, NULL);
}

static Type *binary_type(Check *ctx, Span span, int op, Type *left, Type *right) {
    if (left->kind == T_ENUM || right->kind == T_ENUM) {
        if (left != right) require_type(ctx, span, right, left);
        if (op != EQ && op != NE)
            error(ctx->program, span, "enum values support only == and !=");
        return primitive(ctx->program, T_BOOL);
    }
    const char *reason = rule(spelling(op), left, right, left == right);
    if (*reason) {
        if (left != right) require_type(ctx, span, right, left);
        error(ctx->program, span, "%s", reason);
    }
    switch (op) {
    case EQ: case NE: case '<': case '>': case LE: case GE: case AND: case OR:
        return primitive(ctx->program, T_BOOL);
    default:
        return left;
    }
}

static Type *array_call(Check *ctx, Node *node, const char *operation, Type *prechecked_owner) {
    Program *p = ctx->program;
    Node *owner = node->a, *item = owner ? owner->next : NULL;
    if (!owner || owner->kind == N_NAMED_ARG ||
        (strcmp(operation, "array.push") == 0) != (item != NULL) ||
        (item && (item->kind == N_NAMED_ARG || item->next)))
        error(p, node->span, "expected array.push(array, value), array.pop(array) or array.capacity(array)");
    Type *type = prechecked_owner ? prechecked_owner : value(ctx, owner);
    if (type->kind != T_OWNED || type->element == p->buffer_type)
        error(p, owner->span, "expected an owned typed array");
    if (strcmp(operation, "array.capacity") == 0) return primitive(p, T_INT);
    if (owner->kind != N_NAME || !owner->symbol->mutable)
        error(p, owner->span, "array mutation requires a var binding");
    if (!item) { check_unborrowed_mutation(p, owner->symbol, owner->span); return type->element; }
    check_unborrowed_mutation(p, owner->symbol, owner->span);
    require_type(ctx, item->span, value_expected(ctx, item, type->element), type->element);
    check_escape(ctx, item, 0);
    if (owner->symbol->moved) error(p, owner->span, "array moved during push");
    return primitive(p, T_VOID);
}

static Type *memory_call(Check *ctx, Node *node, bool allocates) {
    Program *p = ctx->program;
    Node *first = node->a, *second = first ? first->next : NULL, *third = second ? second->next : NULL;
    if (allocates) {
        if (second && !third && first->kind != N_NAMED_ARG && second->kind != N_NAMED_ARG) {
            Type *count = value(ctx, first);
            if (count->kind == T_ARENA) error(p, node->span, "expected three positional arguments");
            require_type(ctx, first->span, count, primitive(p, T_INT));
            Type *element = value(ctx, second);
            if (element->kind == T_VOID || type_forbids_copy(element))
                error(p, second->span, "buffer element must be a value type");
            automatic_collection(node);
            return scoped_type(p, T_OWNED, element);
        }
        if (!third || third->next || first->kind == N_NAMED_ARG ||
            second->kind == N_NAMED_ARG || third->kind == N_NAMED_ARG)
            error(p, node->span, "expected three positional arguments");
        Type *base = value(ctx, first);
        if (base->kind != T_ARENA || first->kind != N_NAME)
            error(p, first->span, "alloc requires a lexical arena name");
        Type *integer_type = primitive(p, T_INT);
        require_type(ctx, second->span, value(ctx, second), integer_type);
        Type *last = value(ctx, third);
        node->origin_depth = first->origin_depth;
        node->arena = first->arena;
        if (last->kind == T_VOID || type_forbids_copy(last))
            error(p, third->span, "buffer element must be a value type");
        return scoped_type(p, T_OWNED, last);
    }

    bool full = first && !second;
    if (!first || first->kind == N_NAMED_ARG ||
        (!full && (!second || !third || third->next ||
                   second->kind == N_NAMED_ARG || third->kind == N_NAMED_ARG))) {
        if (full && first && first->kind == N_NAMED_ARG) full = false;
        error(p, node->span, "expected array.slice(source) or array.slice(source, start, end)");
    }
    bool own_frame = !ctx->borrow_frames;
    if (own_frame) begin_borrows(ctx);
    Type *base = value(ctx, first);
    if (base->kind != T_OWNED && base->kind != T_VIEW)
        error(p, first->span, "slice requires an owned handle or view");
    if (full && base->element == p->buffer_type)
        error(p, first->span, "array.slice(source) requires an owned array or view");
    borrow_expression(ctx, first);
    if (!full) {
        Type *integer_type = primitive(p, T_INT);
        require_type(ctx, second->span, value(ctx, second), integer_type);
        Type *last = value(ctx, third);
        require_type(ctx, third->span, last, integer_type);
    }
    node->origin_depth = first->origin_depth;
    node->arena = first->arena;
    if (own_frame) end_borrows(ctx);
    return scoped_type(p, T_VIEW, base->element);
}

static Type *relocate_call(Check *ctx, Node *node) {
    Program *p = ctx->program;
    Node *source = node->a, *destination = source ? source->next : NULL;
    if (!source || !destination || destination->next || source->kind == N_NAMED_ARG ||
        destination->kind == N_NAMED_ARG)
        error(p, node->span, "relocate expects two positional arena names");
    Type *from_type = value(ctx, source);
    Type *to_type = value(ctx, destination);
    if (from_type->kind != T_ARENA || to_type->kind != T_ARENA ||
        source->kind != N_NAME || destination->kind != N_NAME)
        error(p, node->span, "relocate expects two lexical arena names");
    Symbol *from = source->symbol, *to = destination->symbol;
    if (from->borrow_source) error(p, source->span, "cannot relocate a borrowed arena");
    if (from == to || from->scope_depth != to->scope_depth + 1)
        error(p, node->span, "relocation destination must be the enclosing arena");
    for (Symbol *symbol = ctx->scope; symbol; symbol = symbol->next) {
        if (symbol != from && symbol->arena == from) {
            symbol->arena = to;
            symbol->origin_depth = to->origin_depth;
        }
    }
    from->moved = true;
    return primitive(p, T_VOID);
}

static bool callee_is(Function *target, const char *name) {
    return target && target->native && is(target->name, name);
}

static Type *call(Check *ctx, Node *node, Type *expected, Type *prechecked_receiver) {
    Program *p = ctx->program;
    resolve_text_receiver(ctx, node);
    Function *target = NULL;
    const char *operation = NULL;
    bool receiver_call = node->parsing_receiver;
    bool borrow_open = false;
    if (receiver_call) {
        Node *receiver = node->a;
        if (!receiver)
            error(p, node->span, "unknown field '%.*s'", (int)node->span.len, node->span.data);
        begin_borrows(ctx);
        borrow_open = true;
        if (!prechecked_receiver) prechecked_receiver = value(ctx, receiver);
        operation = receiver_operation(p, node->span, prechecked_receiver);
        if (!operation)
            error(p, node->span, "unknown field '%.*s'", (int)node->span.len, node->span.data);
        target = find_function(p, (Span){.data = operation, .len = strlen(operation)});
        if (!target) h_fail(format("internal error: missing receiver operation '%s'", operation));
    } else if (node->name.data) {
        if (is(node->name, "math")) {
            target = qualified_math_function(p, node);
        } else {
            Module *module = find_module(p, node->name);
            target = find_qualified_function(p, module, node->span);
            if (target && !target->public)
                error(p, node->span, "private member '%.*s'", (int)node->span.len, node->span.data);
        }
        if (!target) error(p, node->span, "unknown export '%.*s'", (int)node->span.len, node->span.data);
    } else target = unqualified_call(p, node);
    if (!target) {
        if (!node->name.data && contextual_constructor(node->span))
            return contextual_tag(ctx, node, expected);
        error(p, node->span, "undefined function '%.*s'", (int)node->span.len, node->span.data);
    }
    node->function = target;
    prepare_generic_call(p, node, target);
    const char *array_operation = NULL;
    if (callee_is(target, "array.push")) array_operation = "array.push";
    else if (callee_is(target, "array.pop")) array_operation = "array.pop";
    else if (callee_is(target, "array.capacity")) array_operation = "array.capacity";
    if (array_operation) {
        Type *result = array_call(ctx, node, array_operation, prechecked_receiver);
        if (borrow_open) end_borrows(ctx);
        return result;
    }
    if (callee_is(target, "array.alloc") || (callee_is(target, "array.slice") && !node->parsing_receiver))
        return memory_call(ctx, node, callee_is(target, "array.alloc"));
    Node *arg = node->a;
    if ((!arg && callee_is(target, "buffer.new")) ||
        (arg && !arg->next && arg->kind != N_NAMED_ARG && callee_is(target, "buffer.with_capacity"))) {
        if (arg) {
            Type *capacity = value(ctx, arg);
            if (capacity->kind == T_ARENA) error(p, node->span, "wrong argument count");
            require_type(ctx, arg->span, capacity, primitive(p, T_INT));
        }
        automatic_collection(node);
        return target->result;
    }
    if (callee_is(target, "arena.relocate")) return relocate_call(ctx, node);
    Field *positional = target->params;
    bool named = false;
    bool receiver_pending = receiver_call;
    if (!borrow_open) begin_borrows(ctx);
    for (Node *arg = node->a; arg; arg = arg->next) {
        Field *parameter = positional;
        Node *expression = arg;
        if (arg->kind == N_NAMED_ARG) {
            named = true;
            Span name = arg->span;
            for (parameter = target->params; parameter && !same(parameter->name, name); parameter = parameter->next) {}
            if (!parameter)
                error(p, name, "unknown parameter '%.*s'", (int)name.len, name.data);
            if (bound_argument(node, parameter))
                error(p, name, "duplicate argument for parameter '%.*s'", (int)name.len, name.data);
            expression = arg->a;
        } else {
            if (named) error(p, arg->span, "positional argument after named argument");
            if (!parameter) error(p, node->span, "wrong argument count");
            positional = parameter->next;
        }
        Type *expected_type = call_parameter_type(p, node, parameter->type);
        Type *actual;
        if (receiver_pending) {
            actual = prechecked_receiver;
            receiver_pending = false;
        } else {
            actual = value_expected(ctx, expression, expected_type);
        }
        if (target->native && parameter->type->kind == T_VOID) {
            const char *reason = rule("print", actual, NULL, false);
            if (*reason) error(p, expression->span, "%s", reason);
        } else {
            if (owned_view_argument(p, actual, expected_type))
                error(p, expression->span,
                      "type mismatch: expected %s, got %s; use array.slice(...) to create a read-only view",
                      type_name(expected_type), type_name(actual));
            if (!seed_generic_accepts(ctx, node, actual, parameter->type))
                require_type(ctx, expression->span, actual, parameter->type);
            bool buffer_borrow = target->native &&
                (callee_is(target, "buffer.len") || callee_is(target, "buffer.capacity") ||
                 callee_is(target, "buffer.clear") || callee_is(target, "buffer.pop") ||
                 callee_is(target, "buffer.push") ||
                 callee_is(target, "buffer.append") || callee_is(target, "buffer.string")) &&
                parameter->type == scoped_type(p, T_OWNED, p->buffer_type);
            bool stream_borrow = target->native &&
                (callee_is(target, "stream_read_line") || callee_is(target, "stream_write")) &&
                parameter->type->kind == T_STREAM;
            if (!buffer_borrow && !stream_borrow)
                move_value(ctx, expression, actual);
        }
        bind_argument(node, parameter, arg);
    }
    end_borrows(ctx);
    for (Field *parameter = named ? target->params : positional; parameter; parameter = parameter->next) {
        if (bound_argument(node, parameter)) continue;
        if (!parameter->default_value) {
            Span name = parameter->name;
            if (!name.data) error(p, node->span, "wrong argument count");
            error(p, node->span, "missing required argument '%.*s'", (int)name.len, name.data);
        }
        bind_argument(node, parameter, NULL);
    }
    for (Field *parameter = target->params; parameter; parameter = parameter->next) {
        if (!parameter->lifetime) continue;
        Node *argument = bound_argument(node, parameter);
        Node *arena = bound_argument(node, parameter->lifetime);
        if (argument->arena != arena->arena)
            error(p, argument->span, "value is not associated with required arena '%.*s'",
                  (int)parameter->lifetime->name.len, parameter->lifetime->name.data);
    }
    Node *push_arg = record_arguments_get(node, 1);
    if (callee_is(target, "buffer.push") && push_arg && push_arg->kind == N_INT) {
        errno = 0;
        char *end = NULL;
        intmax_t byte = strtoimax(push_arg->span.data, &end, 10);
        if (errno == ERANGE || end != push_arg->span.data + push_arg->span.len ||
            byte < 0 || byte > 255)
            error(p, push_arg->span, "buffer byte must be in 0..255");
    }
    target = seed_specialize(ctx, node, target);
    node->function = target;
    if (target->result_lifetime) {
        Node *arena = bound_argument(node, target->result_lifetime);
        node->arena = arena->arena;
        node->origin_depth = arena->origin_depth;
    }
    if (callee_is(target, "text.slice")) {
        Node *slice_arg = record_arguments_get(node, 0);
        node->arena = slice_arg->arena;
        node->origin_depth = slice_arg->origin_depth;
    }
    return target->result;
}

static Type *aggregate(Check *ctx, Node *node, Type *expected) {
    Program *p = ctx->program;
    if (node->kind == N_ARRAY) {
        if (!node->a) error(p, node->span, "empty array literals are unsupported");
        Type *element_type = expected && expected->kind == T_ARRAY ? expected->element : NULL;
        Type *element = value_expected(ctx, node->a, element_type);
        if (element->kind == T_VOID) error(p, node->a->span, "array element cannot be void");
        if (type_forbids_copy(element)) error(p, node->a->span, "array element cannot be a scoped value");
        int64_t length = 1;
        for (Node *item = node->a->next; item; item = item->next) {
            require_type(ctx, item->span, value_expected(ctx, item, element_type), element);
            length++;
        }
        Type *type = array_type(p, element, length);
        if (!type->name.data) type->name = node->span;
        return type;
    }
    Type *type = node->annotation;
    if (type->kind != T_STRUCT) error(p, node->span, "expected a struct type");
    for (Node *item = node->a; item; item = item->next) {
        Field *field = find_field(type, item->span);
        if (!field) error(p, item->span, "unknown struct field");
        for (Node *previous = node->a; previous != item; previous = previous->next)
            if (same(previous->span, item->span)) error(p, item->span, "duplicate field initializer");
        require_type(ctx, item->a->span, value_expected(ctx, item->a, field->type), field->type);
        move_value(ctx, item->a, field->type);
    }
    for (Field *field = type->fields; field; field = field->next) {
        bool found = false;
        for (Node *item = node->a; item; item = item->next)
            if (same(item->span, field->name)) found = true;
        if (!found) error(p, node->span, "missing field '%.*s'", (int)field->name.len, field->name.data);
    }
    return type;
}

static Node *assignment_root_node(Node *node) {
    while ((node->kind == N_INDEX && (node->a->type->kind == T_ARRAY || node->a->type->kind == T_OWNED)) ||
           (node->kind == N_FIELD && node->a->type->kind == T_STRUCT))
        node = node->a;
    return node->kind == N_NAME ? node : NULL;
}

static Type *value_expected(Check *ctx, Node *node, Type *expected) {
    Program *p = ctx->program;
    if (++ctx->expression_depth > 1024) error(p, node->span, "expression nesting exceeds 1024 nodes");
    Type *type = NULL;
    switch (node->kind) {
    case N_INT: type = primitive(p, T_INT); break;
    case N_REAL: type = primitive(p, T_FLOAT); break;
    case N_BOOL: type = primitive(p, T_BOOL); break;
    case N_STRING: case N_TEXT: type = primitive(p, T_STRING); break;
    case N_INTERPOLATION:
        for (Node *part = node->a; part; part = part->next) {
            TypeKind kind = value(ctx, part)->kind;
            if (kind < T_INT || kind > T_STRING)
                error(p, part->span, "interpolation requires int, float, bool, or string");
        }
        type = primitive(p, T_STRING);
        temporary_text(ctx, node);
        break;
    case N_NAME:
        node->symbol = node->name.data ? NULL : lookup(ctx->scope, NULL, node->span);
        check_owner_access(ctx, node);
        if (!node->symbol && math_constant_node(p, node)) {
            type = primitive(p, T_FLOAT);
            break;
        }
        if (!node->symbol)
            error(p, node->span, "undefined binding '%.*s'", (int)node->span.len, node->span.data);
        if (node->symbol->moved)
            error(p, node->span, "use of moved %s '%.*s'",
                  (node->symbol->type->kind == T_ARENA || node->symbol->type->kind == T_OWNER) ? "arena owner" :
                  node->symbol->type->owner_field ? "owner struct" :
                  node->symbol->type->kind == T_OWNED ? "owned handle" :
                  node->symbol->type->kind == T_STREAM ? "stream handle" : "tagged value",
                  (int)node->span.len, node->span.data);
        node->origin_depth = node->symbol->origin_depth;
        node->arena = node->symbol->arena;
        type = node->symbol->type;
        break;
    case N_CALL:
        type = call(ctx, node, expected, NULL);
        break;
    case N_TAG:
        type = tag_value(ctx, node);
        break;
    case N_STREAM:
        type = check_stream(ctx, node);
        break;
    case N_TRY: {
        if (ctx->stream_depth > 0 && !function_accepts_stream_error(p, ctx->function))
            error(p, node->span, "early exit from a stream scope requires a result[..., io.IoError] return type");
        Type *wrapped = value(ctx, node->a);
        if (wrapped->kind != T_OPTION && wrapped->kind != T_RESULT)
            error(p, node->span, "? requires an option or result");
        move_value(ctx, node->a, wrapped);
        node->origin_depth = node->a->origin_depth;
        if (node->b) {
            Type *fallback = value_expected(ctx, node->b, ctx->function->result);
            if (!ctx->function->fresh_result) check_escape(ctx, node->b, 0);
            require_type(ctx, node->b->span, fallback, ctx->function->result);
        } else {
            Type *target = ctx->function->result;
            if (target->kind != wrapped->kind ||
                (wrapped->kind == T_RESULT && target->failure != wrapped->failure))
                error(p, node->span, "? cannot propagate %s from a function returning %s",
                      type_name(wrapped), type_name(target));
        }
        type = wrapped->element;
        break;
    }
    case N_IF_EXPR: case N_MATCH_EXPR:
        type = conditional_type_expected(ctx, node, true, expected);
        break;
    case N_ARRAY: case N_STRUCT:
        type = aggregate(ctx, node, expected);
        break;
    case N_INDEX: {
        Type *base = value(ctx, node->a);
        if (base->kind != T_ARRAY && base->kind != T_OWNED && base->kind != T_VIEW)
            error(p, node->span, "indexing requires an array, owned handle, or view");
        require_type(ctx, node->b->span, value(ctx, node->b), primitive(p, T_INT));
        type = base->element;
        break;
    }
    case N_FIELD: {
        Type *enum_type = enum_case_expression(p, node);
        if (enum_type) { type = enum_type; break; }
        Type *base = value(ctx, node->a);
        if (base->kind == T_ENUM)
            error(p, node->span, "enum values do not have fields");
        bool buffer_handle = is_buffer_handle(p, base);
        if (!buffer_handle &&
            (base->kind == T_STRING || base->kind == T_ARRAY || base->kind == T_OWNED || base->kind == T_VIEW) &&
            is(node->span, "len")) {
            type = primitive(p, T_INT);
        } else {
            Field *field = find_field(base, node->span);
            if (field) {
                type = field->type;
            } else if (zero_argument_member(node->span) && receiver_operation(p, node->span, base)) {
                node->kind = N_CALL;
                node->parsing_receiver = true;
                node->name = (Span){0};
                type = call(ctx, node, expected, base);
            } else {
                error(p, node->span, "unknown field '%.*s'", (int)node->span.len, node->span.data);
            }
        }
        break;
    }
    case N_UNARY: {
        type = value(ctx, node->a);
        const char *reason = node->op == '~' ? (type->kind == T_INT ? "" : "bitwise complement requires an int operand") : rule(format("unary %s", spelling(node->op)), type, NULL, false);
        if (*reason) error(p, node->span, "%s", reason);
        break;
    }
    case N_BINARY: {
        Type *left = value(ctx, node->a);
        Type *right = value(ctx, node->b);
        type = binary_type(ctx, node->span, node->op, left, right);
        if (node->op == '+' && type->kind == T_STRING) temporary_text(ctx, node);
        break;
    }
    case N_ASSIGN: {
        Type *target = value(ctx, node->a);
        Node *root_node = assignment_root_node(node->a);
        Symbol *root = root_node ? root_node->symbol : NULL;
        if (!root) error(p, node->span, "expected an assignable binding, field, or element");
        check_unborrowed_mutation(p, root, root_node->span);
        const char *reason = rule("assign", target, NULL, root->mutable);
        if (*reason) error(p, node->span, "%s", reason);
        Type *actual = value_expected(ctx, node->b, target);
        if (node->op != '=') binary_type(ctx, node->span, node->op == ADD_EQ ? '+' : '-', target, actual);
        require_type(ctx, node->span, actual, target);
        check_escape(ctx, node->b, root->scope_depth);
        type = target;
        if (type_forbids_copy(target)) {
            move_value(ctx, node->b, actual);
            if (type_is_move_only(target)) {
                if (root->moved) error(p, node->span, "cannot move an owned handle into itself");
                type = primitive(p, T_VOID);
            } else {
                node->origin_depth = node->b->origin_depth;
            }
        }
        break;
    }
    default:
        h_fail("internal error: expected value");
    }
    ctx->expression_depth--;
    finish_value(p, node, type);
    return type;
}

static void tuple_values(Check *ctx, Node *group) {
    for (Node *item = group->a; item; item = item->next) {
        if (item->kind == N_TUPLE) { tuple_values(ctx, item); continue; }
        Type *type = value(ctx, item);
        if (type->kind != T_INT && type->kind != T_FLOAT && type->kind != T_BOOL &&
            type->kind != T_STRING)
            error(ctx->program, item->span,
                  "tuple assignment requires int, float, bool, or string leaves");
    }
}

static bool same_shape(Type *a, Type *b) {
    if (a->kind != b->kind) return false;
    if (a->kind != T_TUPLE) return a == b;
    Field *left = a->fields, *right = b->fields;
    for (; left && right; left = left->next, right = right->next)
        if (!same_shape(left->type, right->type)) return false;
    return !left && !right;
}

static void tuple_return(Check *ctx, Node *group, Type *shape) {
    Node *item = group->a;
    Field *part = shape->fields;
    for (; item && part; item = item->next, part = part->next) {
        if ((item->kind == N_TUPLE) != (part->type->kind == T_TUPLE))
            error(ctx->program, item->span, "tuple shape mismatch");
        if (item->kind == N_TUPLE) tuple_return(ctx, item, part->type);
        else {
            require_type(ctx, item->span, value(ctx, item), part->type);
            check_escape(ctx, item, 0);
        }
    }
    if (item || part) error(ctx->program, group->span, "tuple shape mismatch");
}

static void tuple_call_targets(Check *ctx, Node *pattern, Type *shape, bool declare, bool mutable) {
    Node *target = pattern->a;
    Field *part = shape->fields;
    for (; target && part; target = target->next, part = part->next) {
        if ((target->kind == N_TUPLE) != (part->type->kind == T_TUPLE))
            error(ctx->program, target->span, "tuple shape mismatch");
        if (target->kind == N_TUPLE) { tuple_call_targets(ctx, target, part->type, declare, mutable); continue; }
        if (is(target->span, "_")) continue;
        if (declare) {
            target->type = part->type;
            target->symbol = bind(ctx, target->span, part->type, mutable);
        } else {
            Type *actual = value(ctx, target);
            if (!target->symbol->mutable) error(ctx->program, target->span, "cannot assign to val binding");
            require_type(ctx, target->span, part->type, actual);
        }
    }
    if (target || part) error(ctx->program, pattern->span, "tuple shape mismatch");
}

static void tuple_targets(Check *ctx, Node *pattern, Node *rhs, bool declare, bool mutable) {
    Node *target = pattern->a, *source = rhs->a;
    for (; target && source; target = target->next, source = source->next) {
        if ((target->kind == N_TUPLE) != (source->kind == N_TUPLE))
            error(ctx->program, target->span, "tuple shape mismatch");
        if (target->kind == N_TUPLE) { tuple_targets(ctx, target, source, declare, mutable); continue; }
        if (is(target->span, "_")) continue;
        if (declare) {
            target->type = source->type;
            target->symbol = bind(ctx, target->span, source->type, mutable);
            target->symbol->arena = source->arena;
            target->symbol->origin_depth = mutable && type_is_scoped(source->type) ?
                ctx->scope_depth : source->origin_depth;
        } else {
            Type *actual = value(ctx, target);
            if (!target->symbol->mutable) error(ctx->program, target->span, "cannot assign to val binding");
            require_type(ctx, source->span, source->type, actual);
            check_escape(ctx, source, target->symbol->scope_depth);
        }
    }
    if (target || source) error(ctx->program, pattern->span, "tuple shape mismatch");
}

static void statement(Check *ctx, Node *node) {
    Program *p = ctx->program;
    switch (node->kind) {
    case N_DESTRUCT:
        if (node->b->kind == N_TUPLE) {
            tuple_values(ctx, node->b);
            tuple_targets(ctx, node->a, node->b, node->op != '=', node->mutable);
        } else {
            Type *result = value(ctx, node->b);
            if (result->kind != T_TUPLE) error(p, node->b->span, "destructuring requires a tuple return call or literal");
            tuple_call_targets(ctx, node->a, result, node->op != '=', node->mutable);
        }
        break;
    case N_BIND: {
        Type *actual = value_expected(ctx, node->a, node->annotation);
        if (actual->kind == T_ARENA) error(p, node->a->span, "arena name can only be used by alloc");
        if (node->annotation) require_type(ctx, node->a->span, actual, node->annotation);
        if (is(node->span, "_") && node->a->kind == N_STREAM)
            error(p, node->a->span,
                  "scoped stream result cannot be discarded; match it, bind it, or propagate with ?");
        move_value(ctx, node->a, actual);
        node->symbol = bind(ctx, node->span, actual, node->mutable);
        node->symbol->arena = node->a->arena;
        node->symbol->origin_depth = node->mutable && type_is_scoped(actual) ?
            ctx->scope_depth : node->a->origin_depth;
        break;
    }
    case N_ARENA: {
        Check inner = *ctx;
        inner.scope_depth++;
        inner.boundary = inner.scope;
        if (node->b && value(ctx, node->b)->kind != T_OWNER)
            error(p, node->b->span, "expected arena_owner");
        node->symbol = bind(&inner, node->span, record_get_arena_type(p), false);
        if (node->b) node->symbol->borrow_source = node->b->symbol;
        node->symbol->origin_depth = inner.scope_depth;
        block_type(&inner, node->a, true, false);
        node->stops = node->a->stops;
        break;
    }
    case N_BLOCK:
        block_type(ctx, node, false, false);
        break;
    case N_EXPR:
        if (node->a->kind == N_IF_EXPR || node->a->kind == N_MATCH_EXPR) {
            node->a->kind = node->a->kind == N_MATCH_EXPR ? N_MATCH_STMT : N_IF_STMT;
            conditional_type(ctx, node->a, false);
        } else {
            discard_value(ctx, node->a);
        }
        node->stops = node->a->stops;
        break;
    case N_IF_STMT: case N_MATCH_STMT:
        conditional_type(ctx, node, false);
        break;
    case N_LOOP: case N_RANGE: case N_FOREACH: {
        Check inner = *ctx;
        inner.loops++;
        inner.scope_depth++;
        inner.loop_depth = inner.scope_depth;
        inner.boundary = inner.scope;
        inner.loop_stream_depth = ctx->stream_depth;
        if (node->kind == N_LOOP) {
            Check condition = *ctx;
            condition.loop_depth = inner.loop_depth;
            condition.loop_stream_depth = ctx->stream_depth;
            require_type(&condition, node->a->span, value(&condition, node->a), primitive(p, T_BOOL));
        } else if (node->kind == N_RANGE) {
            Type *integer_type = primitive(p, T_INT);
            require_type(ctx, node->a->span, value(ctx, node->a), integer_type);
            require_type(ctx, node->b->span, value(ctx, node->b), integer_type);
            node->symbol = bind(&inner, node->name, integer_type, false);
        } else {
            Type *collection = value(ctx, node->a);
            if ((collection->kind != T_ARRAY && collection->kind != T_OWNED &&
                 collection->kind != T_VIEW) ||
                (collection->kind != T_ARRAY && collection->element == p->buffer_type))
                error(p, node->a->span, "for iteration requires a fixed array, owned array, or view");
            Type *element = collection->element;
            if (!element || element->kind == T_VOID || type_forbids_copy(element))
                error(p, node->a->span, "for iteration requires copyable array elements");
            begin_borrows(&inner);
            borrow_expression(&inner, node->a);
            node->symbol = bind(&inner, node->name, element, false);
        }
        block_type(&inner, node->c, true, false);
        if (node->kind == N_FOREACH) end_borrows(&inner);
        break;
    }
    case N_BREAK: case N_CONTINUE:
        if (!ctx->loops) error(p, node->span, "%s outside a loop", node->kind == N_BREAK ? "break" : "continue");
        if (ctx->stream_depth > ctx->loop_stream_depth)
            error(p, node->span, "%s cannot exit a scoped stream block",
                  node->kind == N_BREAK ? "break" : "continue");
        node->stops = true;
        break;
    case N_RETURN: {
        if (ctx->function->result->kind == T_TUPLE) {
            if (!node->a) error(p, node->span, "missing return value");
            if (node->a->kind == N_TUPLE) tuple_return(ctx, node->a, ctx->function->result);
            else {
                Type *actual_shape = value(ctx, node->a);
                if (actual_shape->kind != T_TUPLE || !same_shape(actual_shape, ctx->function->result))
                    error(p, node->a->span, "tuple return shape mismatch: expected %s, got %s",
                          type_name(ctx->function->result), type_name(actual_shape));
                check_escape(ctx, node->a, 0);
            }
            node->stops = true;
            break;
        }
        if (node->a && node->a->kind == N_TUPLE)
            error(p, node->a->span, "tuple return requires a multiple return signature");
        if (ctx->stream_depth > 0 && !function_accepts_stream_error(p, ctx->function))
            error(p, node->span, "early exit from a stream scope requires a result[..., io.IoError] return type");
        Type *actual = node->a ? value_expected(ctx, node->a, ctx->function->result) : primitive(p, T_VOID);
        if (node->a) {
            if (ctx->function->result_lifetime) {
                Symbol *wanted = lookup(ctx->function->symbols, NULL, ctx->function->result_lifetime->name);
                if (node->a->arena != wanted->arena)
                    error(p, node->a->span, "returned value is not valid for the declared arena '%.*s'",
                          (int)ctx->function->result_lifetime->name.len,
                          ctx->function->result_lifetime->name.data);
            } else if (!ctx->function->fresh_result) check_escape(ctx, node->a, 0);
        }
        require_type(ctx, node->span, actual, ctx->function->result);
        if (node->a && actual->kind == T_STREAM) move_value(ctx, node->a, actual);
        node->stops = true;
        break;
    }
    default:
        h_fail("internal error: expected statement");
    }
}

#endif

static void order_type(Program *p, Type *type, unsigned depth) {
    if (type_has_generic(type)) return;
    if (record_get_kind(type) == T_ENUM) {
        if (record_get_order(type) <= 0) record_set_order(type, record_bump_order(p));
        return;
    }
    bool tagged = record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT;
    if ((!tagged && record_get_kind(type) != T_ARRAY && record_get_kind(type) != T_STRUCT) || record_get_order(type) > 0) return;
    if (record_get_order(type) < 0) error(p, record_get_name(type), "recursive value type");
    if (depth > 256) error(p, record_get_name(type), "aggregate nesting exceeds 256 levels");
    record_set_order(type, -1);
    if (record_get_kind(type) == T_ARRAY || tagged) {
        order_type(p, record_get_element(type), depth + 1);
        if (record_get_failure(type)) order_type(p, record_get_failure(type), depth + 1);
    }
    else for (Field *field = record_get_fields(type); field; field = record_get_next(field)) order_type(p, record_get_type(field), depth + 1);
    Type *payloads[] = {record_get_element(type), record_get_failure(type)};
    for (unsigned i = 0; i < 2; i++) {
        Type *part = payloads[i];
        if (!part) continue;
        record_set_contains_text(type, record_get_contains_text(type) || record_get_contains_text(part));
        record_set_contains_resource(type, record_get_contains_resource(type) ||
            type_forbids_copy(part) || record_get_contains_resource(part));
    }
    for (Field *field = record_get_fields(type); field; field = record_get_next(field)) {
        Type *field_type = record_get_type(field);
        record_set_contains_text(type, record_get_contains_text(type) || record_get_contains_text(field_type));
        record_set_contains_resource(type, record_get_contains_resource(type) ||
            type_forbids_copy(field_type) || record_get_contains_resource(field_type));
    }
    record_set_order(type, record_bump_order(p));
}

static void tuple_shape_text(Type *shape) {
    if (!shape || record_get_kind(shape) != T_TUPLE) return;
    record_set_contains_text(shape, false);
    for (Field *part = record_get_fields(shape); part; part = record_get_next(part)) {
        if (record_get_kind(record_get_type(part)) == T_TUPLE) tuple_shape_text(record_get_type(part));
        if (record_get_contains_text(record_get_type(part)) || record_get_kind(record_get_type(part)) == T_STRING)
            record_set_contains_text(shape, true);
    }
}

static void resolve_lifetimes(Program *p, Function *function) {
    if (type_is_scoped(record_get_result(function)) && type_has_generic(record_get_result(function)))
        error(p, record_get_name(function), "cannot return a scoped value");
    for (Field *field = record_get_params(function); field; field = record_get_next(field)) {
        if (!record_get_lifetime_name(field).data) continue;
        for (Field *candidate = record_get_params(function); candidate; candidate = record_get_next(candidate))
            if (same(record_get_name(candidate), record_get_lifetime_name(field))) record_set_lifetime(field, candidate);
        if (!record_get_lifetime(field) || record_get_kind(record_get_type(record_get_lifetime(field))) != T_ARENA)
            error(p, record_get_lifetime_name(field), "lifetime association must name an arena parameter");
        if (!type_is_scoped(record_get_type(field)))
            error(p, record_get_name(field), "only arena-backed parameters may use an in clause");
    }
    if (!record_get_result_lifetime_name(function).data) {
        bool fresh = !record_get_internal(p) && record_get_body(function) &&
            record_get_kind(record_get_result(function)) == T_OWNED &&
            !type_has_generic(record_get_result(function));
        record_set_fresh_result(function, fresh);
        if (type_is_scoped(record_get_result(function)) && !record_get_result_lifetime(function) && !record_get_fresh_result(function))
            error(p, record_get_name(function), "cannot return a scoped value");
        return;
    }
    for (Field *candidate = record_get_params(function); candidate; candidate = record_get_next(candidate))
        if (same(record_get_name(candidate), record_get_result_lifetime_name(function))) record_set_result_lifetime(function, candidate);
    if (!record_get_result_lifetime(function) || record_get_kind(record_get_type(record_get_result_lifetime(function))) != T_ARENA)
        error(p, record_get_result_lifetime_name(function), "return lifetime must name an arena parameter");
    if (!type_is_scoped(record_get_result(function)) && record_get_kind(record_get_result(function)) != T_STRING)
        error(p, record_get_name(function), "only arena-backed or temporary string return types may use an in clause");
}

#ifndef HELIO_HOSTED
static void check_constant(Check *ctx, Node *node) {
    Program *p = ctx->program;
    if (++ctx->expression_depth > 1024) error(p, node->span, "expression nesting exceeds 1024 nodes");
    switch (node->kind) {
    case N_INT: case N_REAL: case N_BOOL: case N_STRING: case N_TEXT:
        break;
    case N_TAG:
        if (node->a) check_constant(ctx, node->a);
        break;
    case N_UNARY:
        check_constant(ctx, node->a);
        break;
    case N_FIELD:
        if (!enum_case_expression(p, node)) check_constant(ctx, node->a);
        break;
    case N_BINARY: case N_INDEX:
        check_constant(ctx, node->a);
        check_constant(ctx, node->b);
        break;
    case N_IF_EXPR:
        check_constant(ctx, node->a);
        check_constant(ctx, node->b);
        if (node->c) check_constant(ctx, node->c);
        break;
    case N_BLOCK:
        if (node->a) error(p, node->a->span, "default value must be a constant expression");
        if (!node->b) error(p, node->span, "default branch must produce a constant value");
        check_constant(ctx, node->b);
        break;
    case N_ARRAY: case N_STRUCT: case N_INTERPOLATION:
        for (Node *item = node->a; item; item = item->next)
            check_constant(ctx, node->kind == N_STRUCT ? item->a : item);
        break;
    case N_NAME:
        if (math_constant_node(p, node)) break;
        /* fall through */
    default:
        error(p, node->span, "default value must be a constant expression");
    }
    ctx->expression_depth--;
}
#endif

/* A parameter can both reach a result and be retained independently.
   Demand flows backwards from uses to all definitions of a binding. */
enum { TEXT_LOCAL = 0, TEXT_RETURNED = 1, TEXT_RETAINED = 2, TEXT_TO_RESULT = 4 };

static unsigned native_text_use(const char *name) {
#ifdef HELIO_HOSTED
    return (unsigned)h_f_native_text_use(h_string(name, strlen(name)));
#else
    if (!strcmp(name, "h_text_slice_checked") || !strcmp(name, "h_text_slice")) return TEXT_RETURNED;
    static const char *const readers[] = {
        "print", "println", "eprint", "eprintln", "h_text_byte_checked", "h_parse_int", "h_parse_float",
        "h_buffer_append_text", "h_read_file", "h_write_file", "h_read_file_result",
        "h_write_file_result", "h_file_open_read", "h_file_open_write",
        "h_file_open_append", "h_file_write", "h_stream_open_read",
        "h_stream_open_write", "h_stream_open_append", "h_stream_read_line_result",
        "h_stream_write_result", "h_stream_close_result"
    };
    for (size_t i = 0; i < sizeof(readers) / sizeof(*readers); i++)
        if (!strcmp(name, readers[i])) return TEXT_LOCAL;
    return TEXT_RETAINED;
#endif
}

typedef struct {
    Function *plan_fn;
    unsigned depth;
    bool first, changed, fallback, reporting;
    struct Pending *work;
    Program *program;
} StoragePlan;

static void plan_function_storage(Program *program, Function *function, unsigned depth);

static TextDemand argument_use(StoragePlan *plan, Function *callee, Node *arg, TextDemand result, TextDemand local) {
    Node *value = record_get_kind(arg) == N_NAMED_ARG ? record_get_a(arg) : arg;
    if (!record_get_type(value)) return (TextDemand){TEXT_RETAINED, 0};
    if (!record_get_contains_text(record_get_type(value))) return local;
    unsigned use;
    if (record_get_native(callee)) use = native_text_use(record_get_native(callee));
    else {
        // Recursion and unusually deep call chains keep the safe lifetime.
        if (!record_get_body(callee) || record_get_planning_storage(callee) || plan->depth >= 32 || !record_get_parameter(arg))
            return (TextDemand){TEXT_RETAINED, 0};
        plan_function_storage(plan->program, callee, plan->depth + 1);
        Field *param = record_get_params(callee);
        while (param && record_get_param_index(param) != record_get_param_index(record_get_parameter(arg))) param = record_get_next(param);
        use = param ? record_get_text_flags(param) : TEXT_RETAINED;
    }
    TextDemand demand = (use & TEXT_RETURNED) ? result : local;
    demand.flags |= use & TEXT_RETAINED;
    return demand;
}

typedef struct StorageLoop {
    Node *node;
    unsigned depth;
    struct StorageLoop *outer;
} StorageLoop;
// Keep producer identity independent of lexical capability checks. Edges
// describe possible definitions, including back edges and pre-move aliases.
typedef struct Pending {
    Origin *p_origin;
    Node *p_source;
    struct Pending *p_next;
} Pending;

static void add_source(Pending **work, Origin *origin, Node *source) {
    for (Producer *p = record_get_sources(origin); p; p = record_get_next(p))
        if (record_get_source(p) == source) return;
    Producer *p = record_new_record(REC_PRODUCER);
    record_set_source(p, source);
    record_set_next(p, record_get_sources(origin));
    record_set_sources(origin, p);
    Pending *item = allocate(sizeof(*item));
    *item = (Pending){origin, source, *work};
    *work = item;
}

static void flows(Origin *from, Origin *to) {
    Flow *edge = record_new_record(REC_FLOW);
    record_set_target(edge, to);
    record_set_next(edge, record_get_uses(from));
    record_set_uses(from, edge);
}

static void bind_origin(Node *value, Symbol *symbol, unsigned depth) {
    if (!symbol || !type_is_scoped(record_get_type(symbol))) return;
    record_set_binding(record_get_origin(symbol), true);
    record_set_loop_depth(record_get_origin(symbol), depth);
    flows(record_get_origin(value), record_get_origin(symbol));
}

static bool automatic_source(Node *node) {
    return record_get_collection_form(node) == COLLECTION_AUTOMATIC || record_get_collection_form(node) == COLLECTION_FRESH_CALL;
}

static void collection_flow(Node *node, Pending **work, unsigned depth) {
    Node *a = record_get_a(node), *b = record_get_b(node);
    if (record_get_kind(node) == N_BIND) {
        bind_origin(a, record_get_symbol(node), depth);
        return;
    }
    if (record_get_kind(node) == N_ASSIGN && record_get_kind(a) == N_NAME && type_is_scoped(record_get_type(a)))
        flows(record_get_origin(b), record_get_origin(record_get_symbol(a)));
    if (record_get_kind(node) == N_MATCH_EXPR || record_get_kind(node) == N_MATCH_STMT)
        for (Node *arm = b; arm; arm = record_get_next(arm)) {
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (record_get_symbol(pattern)) bind_origin(a, record_get_symbol(pattern), depth);
        }
    if (!record_get_type(node) || !type_is_scoped(record_get_type(node))) return;
    Origin *out = record_get_origin(node);
    switch (record_get_kind(node)) {
    case N_CALL: {
        const char *name = record_get_native(record_get_function(node));
        if (name && !strcmp(name, "h_view_slice")) {
            flows(record_get_origin(a), out);
            break;
        }
        if (name && (!strcmp(name, "h_arena_fill") || !strcmp(name, "h_buffer_new") ||
                          !strcmp(name, "h_buffer_with_capacity"))) {
            record_set_loop_depth(out, depth);
            if (record_get_collection_form(node) != COLLECTION_AUTOMATIC) {
                record_set_collection_form(node, COLLECTION_EXPLICIT);
                record_set_placement(node, STORAGE_EXPLICIT);
            }
        } else if (record_get_collection_form(node) == COLLECTION_FRESH_CALL) {
            record_set_loop_depth(out, depth);
        }
        // Include explicit result contracts so mixed joins cannot appear automatic.
        add_source(work, out, node);
        break;
    }
    case N_NAME:
        if (record_get_symbol(node) && record_get_binding(record_get_origin(record_get_symbol(node)))) flows(record_get_origin(record_get_symbol(node)), out);
        else add_source(work, out, node); // Incoming handle.
        break;
    case N_IF_EXPR:
        flows(record_get_origin(record_get_c(node)), out);
        flows(record_get_origin(b), out);
        break;
    case N_MATCH_EXPR:
        for (Node *arm = b; arm; arm = record_get_next(arm)) {
            flows(record_get_origin(record_get_a(arm)), out);
        }
        break;
    case N_ASSIGN: case N_BLOCK:
        if (b && !record_get_stops(node)) flows(record_get_origin(b), out);
        break;
    case N_TRY: case N_TAG: case N_NAMED_ARG:
        if (record_get_kind(node) == N_TAG && a && !type_is_scoped(record_get_type(a)) && record_get_contains_text(record_get_type(a)))
            add_source(work, out, node); // An alternate payload can carry lexical text.
        if (a) flows(record_get_origin(a), out);
        break;
    default: add_source(work, out, node); break;
    }
}

static void propagate_sources(Pending *work) {
    while (work) {
        Pending *item = work;
        work = item->p_next;
        // Each binding constrains every reaching allocation, even after a move.
        if (record_get_binding(item->p_origin) && automatic_source(item->p_source) &&
            record_get_loop_depth(item->p_origin) < record_get_loop_depth(record_get_origin(item->p_source)))
            record_set_loop_depth(record_get_origin(item->p_source), record_get_loop_depth(item->p_origin));
        for (Flow *edge = record_get_uses(item->p_origin); edge; edge = record_get_next(edge))
            add_source(&work, record_get_target(edge), item->p_source);
    }
}


// Use the same return edges as C emission, including fallback returns. A
// producer can feed several exits, but needs only one caller destination.
static void record_owned_return(Program *program, Function *function, Node *value) {
    if (!value || record_get_stops(value)) return;
    if (!record_get_sources(record_get_origin(value)))
        error(program, record_get_span(value), "cannot prove a fresh owned result");
    for (Producer *p = record_get_sources(record_get_origin(value)); p; p = record_get_next(p)) {
        Node *source = record_get_source(p);
        if (!automatic_source(source))
            error(program, record_get_span(value), "owned result must come from a fresh automatic allocation");
        if (record_get_placement(source) == STORAGE_RESULT) continue;
        record_set_placement(source, STORAGE_RESULT);
        Producer *entry = record_new_record(REC_PRODUCER);
        record_set_source(entry, source);
        record_set_next(entry, record_get_return_sources(function));
        record_set_return_sources(function, entry);
    }
}

static void collect_owned_returns(Program *program, Function *function, Node *node) {
    if (!node) return;
    if (record_get_kind(node) == N_RETURN) record_owned_return(program, function, record_get_a(node));
    if (record_get_kind(node) == N_TRY && record_get_b(node)) record_owned_return(program, function, record_get_b(node));
    for (Node *child = record_get_a(node); child; child = record_get_next(child)) {
        collect_owned_returns(program, function, child);
        if (record_get_kind(node) == N_BLOCK && record_get_stops(child)) return;
    }
    for (Node *child = record_get_b(node); child; child = record_get_next(child))
        collect_owned_returns(program, function, child);
    collect_owned_returns(program, function, record_get_c(node));
    if (node == record_get_body(function)) record_owned_return(program, function, record_get_b(node));
}

// A union of definitions alone can include an overwritten initializer.
// Check that a return can also be reached without completing an unproven
// call. The return value describes fallthrough. Early exits set *returned.
static bool fresh_path(Node *node, bool *returned) {
    if (!node) return true;
    for (Node *item = record_get_a(node); item; item = record_get_next(item))
        if (!fresh_path(item, returned)) return false;
    switch (record_get_kind(node)) {
    case N_CALL:
        return !record_get_fresh_result(record_get_function(node)) || record_get_fresh_proven(record_get_function(node));
    case N_RETURN:
        *returned = true;
        return false;
    case N_BREAK: case N_CONTINUE:
        return false;
    case N_IF_EXPR: case N_IF_STMT: {
        bool yes = fresh_path(record_get_b(node), returned);
        return fresh_path(record_get_c(node), returned) || yes;
    }
    case N_MATCH_EXPR: case N_MATCH_STMT: {
        bool continues = false;
        for (Node *arm = record_get_b(node); arm; arm = record_get_next(arm))
            continues |= fresh_path(record_get_a(arm), returned);
        return continues;
    }
    case N_TRY:
        if (record_get_b(node) && fresh_path(record_get_b(node), returned)) *returned = true;
        return true;
    case N_LOOP: case N_RANGE: case N_FOREACH:
        if (!fresh_path(record_get_b(node), returned)) return false;
        fresh_path(record_get_c(node), returned);
        return true; // The body may execute zero times.
    case N_BINARY:
        if (record_get_op(node) == AND || record_get_op(node) == OR) {
            fresh_path(record_get_b(node), returned);
            return true;
        }
        break;
    default: break;
    }
    return fresh_path(record_get_b(node), returned) && fresh_path(record_get_c(node), returned);
}

// Every edge has already been checked for admissible provenance. Require
// a path to a concrete constructor as well, even for mutual recursion.
static void prove_owned_results(Program *program) {
    bool changed;
    do {
        changed = false;
        for (Function *f = record_get_functions(program); f; f = record_get_next(f)) {
            if (!record_get_fresh_result(f) || record_get_fresh_proven(f) || is_specialization_template(f)) continue;
            bool returned = false;
            if (!fresh_path(record_get_body(f), &returned) && !returned) continue;
            for (Producer *p = record_get_return_sources(f); p; p = record_get_next(p)) {
                Node *source = record_get_source(p);
                if (record_get_collection_form(source) == COLLECTION_AUTOMATIC || record_get_fresh_proven(record_get_function(source))) {
                    record_set_fresh_proven(f, changed=true);
                    break;
                }
            }
        }
    } while (changed);
    for (Function *f = record_get_functions(program); f; f = record_get_next(f))
        if (record_get_fresh_result(f) && !record_get_fresh_proven(f) && !is_specialization_template(f))
            error(program, record_get_name(f), "owned result has no concrete fresh allocation");
}

static TextDemand join_text(TextDemand a, TextDemand b) {
    return (TextDemand){a.flags | b.flags, a.depth < b.depth ? a.depth : b.depth};
}

static void place_local(StoragePlan *plan, Node *node, unsigned depth, StorageLoop *loop) {
    if (depth) {
        while (loop->depth > depth) loop = loop->outer;
        record_set_placement(node, STORAGE_ITERATION);
        record_set_storage_iteration(node, loop->node);
        record_set_needs_storage_arena(loop->node, true);
    } else {
        record_set_placement(node, STORAGE_FUNCTION);
        record_set_needs_storage_arena(plan->plan_fn, true);
    }
}

static void demand_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop);

static void demand_tuple_targets(StoragePlan *plan, Node *pattern, Node *rhs, bool declare,
                                 TextDemand local, StorageLoop *loop) {
    Node *target = record_get_a(pattern), *source = record_get_a(rhs);
    for (; target && source; target = record_get_next(target), source = record_get_next(source)) {
        if (record_get_kind(target) == N_TUPLE) {
            demand_tuple_targets(plan, target, source, declare, local, loop);
            continue;
        }
        if (is(record_get_span(target), "_")) {
            demand_text(plan, source, local, loop);
        } else if (declare) {
            if (plan->first) record_set_text_use(record_get_symbol(target), local);
            demand_text(plan, source, record_get_text_use(record_get_symbol(target)), loop);
        } else {
            TextDemand use = join_text(local, record_get_text_use(record_get_symbol(target)));
            demand_text(plan, target, local, loop);
            demand_text(plan, source, use, loop);
        }
    }
}

// A tuple-returning call carries all text leaves in one caller-selected
// destination. Join every string target's demand so that destination covers
// the longest-lived binding or wildcard in the pattern.
static void demand_tuple_call_targets(StoragePlan *plan, Node *pattern, Type *shape,
                                      bool declare, TextDemand local, StorageLoop *loop,
                                      TextDemand *combined) {
    Node *target = record_get_a(pattern);
    Field *part = record_get_fields(shape);
    for (; target && part; target = record_get_next(target), part = record_get_next(part)) {
        if (record_get_kind(record_get_type(part)) == T_TUPLE) {
            demand_tuple_call_targets(plan, target, record_get_type(part), declare, local, loop, combined);
            continue;
        }
        if (!record_get_contains_text(record_get_type(part))) continue;
        TextDemand use = local;
        if (!is(record_get_span(target), "_")) {
            if (declare) {
                if (plan->first) record_set_text_use(record_get_symbol(target), local);
                use = record_get_text_use(record_get_symbol(target));
            } else {
                use = join_text(local, record_get_text_use(record_get_symbol(target)));
                demand_text(plan, target, local, loop);
            }
        }
        *combined = join_text(*combined, use);
    }
}

static void demand_tuple_return(StoragePlan *plan, Node *group, TextDemand use, StorageLoop *loop) {
    for (Node *item = record_get_a(group); item; item = record_get_next(item)) {
        if (record_get_kind(item) == N_TUPLE) demand_tuple_return(plan, item, use, loop);
        else demand_text(plan, item, use, loop);
    }
}

static void place_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop, bool explicit_arena) {
    if (explicit_arena) record_set_placement(node, STORAGE_EXPLICIT);
    else if (use.flags == TEXT_TO_RESULT && !plan->fallback) record_set_placement(node, STORAGE_RESULT);
    else if (use.flags || plan->fallback) record_set_placement(node, STORAGE_PROCESS);
    else place_local(plan, node, use.depth, loop);
#ifdef HELIO_TEXT_REPORT
    if (plan->reporting) {
        const char *lifetime = record_get_placement(node) == STORAGE_FUNCTION ? "function" :
            record_get_placement(node) == STORAGE_ITERATION ? "iteration" :
            record_get_placement(node) == STORAGE_RESULT ? "result" :
            record_get_placement(node) == STORAGE_EXPLICIT ? "explicit" : "process";
        const char *reason = explicit_arena ? "lexical arena" :
            record_get_placement(node) == STORAGE_RESULT ? "caller destination" :
            record_get_placement(node) != STORAGE_PROCESS ? "local use" : plan->fallback ? "analysis limit" :
            (use.flags & TEXT_RETAINED) ? "retained or unknown" : "returned";
        fprintf(stderr, "%.*s:%d:%d %s text (%s)\n", (int)record_get_name(plan->plan_fn).len,
                record_get_name(plan->plan_fn).data, record_get_span(node).line, record_get_span(node).col, lifetime, reason);
    }
#endif
}

static bool produces_text(Node *call) {
    const char *name = record_get_native(record_get_function(call));
    return record_get_result_arena(record_get_function(call)) ||
        (name && (!strcmp(name, "h_buffer_string") || !strcmp(name, "h_read_file") ||
                  !strcmp(name, "h_read_line") || !strcmp(name, "h_file_read_line") ||
                  !strcmp(name, "h_read_file_result") || !strcmp(name, "h_write_file_result") ||
                  !strcmp(name, "h_stream_read_line_result") ||
                  !strcmp(name, "h_stream_write_result") ||
                  !strcmp(name, "h_stream_close_result")));
}

static bool automatic_owner(Node *owner) {
    if (!record_get_sources(record_get_origin(owner))) return false;
    for (Producer *p = record_get_sources(record_get_origin(owner)); p; p = record_get_next(p))
        if (!automatic_source(record_get_source(p))) return false;
    return true;
}

static Node *indexed_owner(Node *target) {
    while (record_get_kind(target) == N_FIELD || record_get_kind(target) == N_INDEX) {
        if (record_get_kind(target) == N_INDEX && record_get_kind(record_get_type(record_get_a(target))) == T_OWNED)
            return record_get_a(target);
        target = record_get_a(target);
    }
    return NULL;
}

static void demand_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop) {
    if (!node) return;
    if (plan->first) collection_flow(node, &plan->work, loop ? loop->depth : 0);
    if (record_get_deferred_escape(node)) {
        if (plan->first) plan->changed = true;
        else {
            Producer *p = record_get_sources(record_get_origin(node));
            if (!p) error(plan->program, record_get_span(node), "scoped value would escape its arena");
            for (; p; p = record_get_next(p))
                if (!automatic_source(record_get_source(p)))
                    error(plan->program, record_get_span(node), "scoped value would escape its arena");
        }
    }
    if (automatic_source(node)) {
        if (plan->first) plan->changed = true;
        else if (record_get_placement(node) != STORAGE_RESULT) place_local(plan, node, plan->fallback ? 0 : record_get_loop_depth(record_get_origin(node)), loop);
    }
#ifdef HELIO_TEXT_REPORT
    if (plan->reporting) {
        Span fn = record_get_name(plan->plan_fn);
        if (automatic_source(node))
            fprintf(stderr, "%.*s:%d:%d %s collection (omitted arena)\n",
                    (int)fn.len, fn.data, record_get_span(node).line, record_get_span(node).col,
                    record_get_placement(node) == STORAGE_RESULT ? "result" : record_get_placement(node) == STORAGE_ITERATION ? "iteration" : "function");
        if (record_get_collection_form(node) == COLLECTION_EXPLICIT)
            fprintf(stderr, "%.*s:%d:%d explicit collection (arena argument)\n",
                    (int)fn.len, fn.data, record_get_span(node).line, record_get_span(node).col);
        if (record_get_kind(node) == N_BIND) {
            for (Producer *p = record_get_sources(record_get_origin(record_get_symbol(node))); p; p = record_get_next(p))
                fprintf(stderr, "%.*s:%d:%d binding %.*s (producer %d:%d)\n",
                        (int)fn.len, fn.data, record_get_span(node).line, record_get_span(node).col,
                        (int)record_get_name(record_get_symbol(node)).len, record_get_name(record_get_symbol(node)).data,
                        record_get_span(record_get_source(p)).line, record_get_span(record_get_source(p)).col);
        }
    }
#endif
    TextDemand local = {TEXT_LOCAL, loop ? loop->depth : 0};
    TextDemand returned = {record_get_result_arena(plan->plan_fn) ? TEXT_TO_RESULT : TEXT_RETURNED, 0};
    Node *a = record_get_a(node), *b = record_get_b(node);
    if (record_get_type(node) && record_get_contains_text(record_get_type(node)) &&
        ((record_get_kind(node) == N_INDEX && record_get_kind(record_get_type(a)) != T_ARRAY) ||
         (record_get_kind(node) == N_CALL && record_get_native(record_get_function(node)) && is(record_get_name(record_get_function(node)), "array.pop")))) {
        record_set_copy_element(node, true);
        place_text(plan, node, use, loop, false);
        use = local;
    }
    // Constructors propagate the destination to their leaves. Stop at an
    // alias and copy its value before teardown, without changing the lifetime
    // demanded by other uses of the same source (including retaining stores).
    if (use.flags == TEXT_TO_RESULT && record_get_type(node) && record_get_contains_text(record_get_type(node)) &&
        (record_get_kind(node) == N_NAME || record_get_kind(node) == N_FIELD || record_get_kind(node) == N_INDEX ||
         record_get_kind(node) == N_ASSIGN || record_get_kind(node) == N_TRY ||
         (record_get_kind(node) == N_CALL && !produces_text(node)))) {
        record_set_copy_result(node, true);
        use = local;
    }
    switch (record_get_kind(node)) {
    case N_DESTRUCT:
        if (record_get_kind(b) == N_TUPLE)
            demand_tuple_targets(plan, a, b, record_get_op(node) != '=', local, loop);
        else if (record_get_type(b) && record_get_kind(record_get_type(b)) == T_TUPLE) {
            TextDemand use = local;
            demand_tuple_call_targets(plan, a, record_get_type(b), record_get_op(node) != '=', local, loop, &use);
            demand_text(plan, b, use, loop);
        } else demand_text(plan, b, local, loop);
        break;
    case N_TUPLE:
        for (Node *item = a; item; item = record_get_next(item)) demand_text(plan, item, local, loop);
        break;
    case N_BLOCK:
        for (Node *item = a; item; item = record_get_next(item)) demand_text(plan, item, local, loop);
        demand_text(plan, b, use, loop);
        break;
    case N_RETURN:
        if (a && record_get_kind(a) == N_TUPLE) demand_tuple_return(plan, a, returned, loop);
        else demand_text(plan, a, returned, loop);
        break;
    case N_BIND:
        if (plan->first) record_set_text_use(record_get_symbol(node), local);
        demand_text(plan, a, record_get_text_use(record_get_symbol(node)), loop);
        break;
    case N_NAME:
        if (record_get_symbol(node) && record_get_contains_text(record_get_type(record_get_symbol(node)))) {
            Symbol *symbol = record_get_symbol(node);
            TextDemand old = record_get_text_use(symbol);
            TextDemand merged = join_text(old, use);
            if (old.flags != merged.flags || old.depth != merged.depth) {
                record_set_text_use(symbol, merged);
                plan->changed = true;
            }
        }
        break;
    case N_ASSIGN: {
        Node *owner = indexed_owner(a);
        record_set_store_element(node, owner&&record_get_contains_text(record_get_type(b))&&automatic_owner(owner));
        // A projected store may write through a caller-owned handle.
        if (plan->first && owner) plan->changed = true;
        if (record_get_kind(a) == N_NAME) use = join_text(use, record_get_text_use(record_get_symbol(a)));
        else if (!record_get_store_element(node) && !(plan->first && owner)) use.flags |= TEXT_RETAINED;
        demand_text(plan, a, local, loop);
        if (record_get_op(node) == ADD_EQ && record_get_kind(record_get_type(node)) == T_STRING) {
            // += allocates in the emitter and carries no temporary_text provenance.
            bool explicit_arena = false;
            for (Node *scope = record_get_parent(node); scope; scope = record_get_parent(scope))
                if (record_get_kind(scope) == N_ARENA) explicit_arena = true;
            for (Field *p = record_get_params(plan->plan_fn); p; p = record_get_next(p))
                if (record_get_kind(record_get_type(p)) == T_ARENA) explicit_arena = true;
            place_text(plan, node, use, loop, explicit_arena);
            use = local; // concatenation copies both inputs
        }
        demand_text(plan, b, use, loop);
        break;
    }
    case N_IF_STMT: case N_IF_EXPR:
        demand_text(plan, a, local, loop);
        demand_text(plan, b, use, loop);
        demand_text(plan, record_get_c(node), use, loop);
        break;
    case N_MATCH_STMT: case N_MATCH_EXPR: {
        TextDemand subject = local;
        for (Node *arm = b; arm; arm = record_get_next(arm)) {
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (plan->first && record_get_symbol(pattern)) record_set_text_use(record_get_symbol(pattern), local);
            demand_text(plan, record_get_a(arm), use, loop);
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (record_get_symbol(pattern)) subject = join_text(subject, record_get_text_use(record_get_symbol(pattern)));
        }
        demand_text(plan, a, subject, loop);
        break;
    }
    case N_TRY:
        // Propagation is an implicit return. A scoped error needs the same
        // explicit destination proof as an ordinary scoped return.
        if (!b && record_get_failure(record_get_type(a)) && type_is_scoped(record_get_failure(record_get_type(a)))) {
            if (plan->first) plan->changed = true;
            else {
                Field *lifetime = record_get_result_lifetime(plan->plan_fn);
                Symbol *dst = lifetime ? lookup(record_get_symbols(plan->plan_fn), NULL, record_get_name(lifetime)) : NULL;
                for (Producer *p = record_get_sources(record_get_origin(a)); p; p = record_get_next(p)) {
                    Node *source = record_get_source(p);
                    if (!dst || record_get_arena(source) != record_get_arena(dst))
                        error(plan->program, record_get_span(node), "cannot propagate scoped storage from %d:%d outside its arena",
                              record_get_span(source).line, record_get_span(source).col);
                }
            }
        }
        if (!b && !record_get_result_arena(plan->plan_fn) && record_get_failure(record_get_type(a)) && record_get_contains_text(record_get_failure(record_get_type(a))))
            use.flags |= TEXT_RETURNED;
        demand_text(plan, a, use, loop);
        demand_text(plan, b, returned, loop);
        break;
    case N_FIELD: case N_INDEX:
        if (record_get_kind(node) == N_FIELD && record_get_annotation(node) &&
            record_get_kind(record_get_annotation(node)) == T_ENUM) break;
        demand_text(plan, a, record_get_contains_text(record_get_type(node)) ? use : local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_ARRAY: case N_STRUCT: case N_INTERPOLATION:
        if (record_get_kind(node) == N_INTERPOLATION) {
            place_text(plan, node, use, loop, record_get_arena(node) != NULL);
            use = local;
        }
        for (Node *item = a; item; item = record_get_next(item)) demand_text(plan, item, use, loop);
        break;
    case N_BINARY:
        if (record_get_op(node) == '+' && record_get_kind(record_get_type(node)) == T_STRING)
            place_text(plan, node, use, loop, record_get_arena(node) != NULL);
        demand_text(plan, a, local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_CALL: {
        Function *callee = record_get_function(node);
        bool push = record_get_native(callee) && is(record_get_name(callee), "array.push");
        record_set_store_element(node, push&&automatic_owner(a));
        // Wait for origin propagation before marking a pushed value retained.
        if (plan->first && push) plan->changed = true;
        if (record_get_collection_form(node) == COLLECTION_AUTOMATIC || record_get_store_element(node) ||
            (plan->first && push)) {
            for (Node *arg = a; arg; arg = record_get_next(arg)) demand_text(plan, arg, local, loop);
            break;
        }
        if (produces_text(node)) place_text(plan, node, use, loop, false);
        for (Node *arg = a; arg; arg = record_get_next(arg))
            demand_text(plan, arg, argument_use(plan, callee, arg, use, local), loop);
        break;
    }
    case N_LOOP: case N_RANGE: case N_FOREACH: {
        StorageLoop inner = {node, local.depth + 1, loop};
        TextDemand iteration = {TEXT_LOCAL, inner.depth};
        record_set_needs_storage_arena(node, false);
        if (record_get_kind(node) == N_RANGE) {
            demand_text(plan, a, local, loop);
            demand_text(plan, b, local, loop);
        } else if (record_get_kind(node) == N_FOREACH) {
            if (plan->first && record_get_symbol(node)) record_set_text_use(record_get_symbol(node), iteration);
            bool element_text = record_get_symbol(node) && record_get_contains_text(record_get_type(record_get_symbol(node)));
            if (element_text && record_get_kind(record_get_type(a)) != T_ARRAY) {
                record_set_copy_element(node, true);
                place_text(plan, node, record_get_text_use(record_get_symbol(node)), &inner, false);
                demand_text(plan, a, local, loop);
            } else if (element_text) {
                TextDemand use = record_get_text_use(record_get_symbol(node));
                if (use.depth > local.depth) use.depth = local.depth;
                demand_text(plan, a, use, loop);
            } else demand_text(plan, a, local, loop);
        } else demand_text(plan, a, iteration, &inner);
        demand_text(plan, record_get_c(node), iteration, &inner);
        break;
    }
    case N_INIT: case N_TAG: case N_NAMED_ARG: case N_EXPR: case N_UNARY: case N_ARENA:
        demand_text(plan, a, use, loop);
        break;
    case N_STREAM:
        place_text(plan, node, use, loop, record_get_arena(node) != NULL);
        demand_text(plan, a, local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_BREAK: case N_CONTINUE: case N_INT: case N_REAL: case N_STRING: case N_BOOL:
    case N_TEXT: case N_ARM: case N_PATTERN:
        break;
    }
}

static void plan_function_storage(Program *program, Function *function, unsigned depth) {
    if (record_get_storage_planned(function)) return;
    record_set_planning_storage(function, true);
    StoragePlan plan = {.program = program, .plan_fn = function, .depth = depth};
    // Revisit reads across branches, reassignments and loop back edges.
    // Bound compile time on long alias chains by retaining unresolved text.
    TextDemand result = {record_get_contains_text(record_get_result(function)) ? TEXT_RETURNED : TEXT_LOCAL, 0};
    if (record_get_result_arena(function)) result.flags = TEXT_TO_RESULT;
    for (unsigned pass = 0; ; pass++) {
        plan.first = pass == 0;
        plan.fallback = pass == 64;
        record_set_needs_storage_arena(function, false);
        plan.changed = false;
        demand_text(&plan, record_get_body(function), result, NULL);
        if (plan.first) {
            propagate_sources(plan.work);
            if (record_get_fresh_result(function)) collect_owned_returns(program, function, record_get_body(function));
        }
        if (!plan.changed || plan.fallback) break;
    }
#ifdef HELIO_TEXT_REPORT
    plan.first = false;
    plan.reporting = true;
    demand_text(&plan, record_get_body(function), result, NULL);
#endif
    for (Field *field = record_get_params(function); field; field = record_get_next(field)) {
        if (!record_get_contains_text(record_get_type(field))) continue;
        Symbol *param = lookup(record_get_symbols(function), NULL, record_get_name(field));
        record_set_text_flags(field, plan.fallback || !param ? TEXT_RETAINED : record_get_text_flags(param));
    }
    record_set_planning_storage(function, false);
    record_set_storage_planned(function, true);
}

static void check_with_entry(Program *p, bool require_entry) {
    record_set_entry(p, find_function(p,(Span){.data="main",.len=4}));
    if (!record_get_entry(p) && require_entry) error(p, whole(p), "missing main function");
#ifdef HELIO_HOSTED
    Check ctx = {.program = p};
    Check *outer = active_check;
    active_check = &ctx;
    if (record_get_entry(p))
        h_f_check_entry(host_handle(record_get_entry(p), HANDLE_FUNCTION));
#else
    if (record_get_entry(p) &&
        (p->entry->params || (p->entry->result->kind != T_INT && p->entry->result->kind != T_VOID)))
        error(p, p->entry->name, "main must take no parameters and return int or void");
#endif

    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        if (!record_get_declared(type)) error(p, record_get_name(type), "undefined type '%.*s'", (int)record_get_name(type).len, record_get_name(type).data);

    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            reject_bare_generic_struct(p, record_get_type(field), record_get_name(field), 0);
    for (Function *function = record_get_functions(p); function; function = record_get_next(function)) {
        reject_bare_generic_struct(p, record_get_result(function), record_get_name(function), 0);
        for (Field *field = record_get_params(function); field; field = record_get_next(field))
            reject_bare_generic_struct(p, record_get_type(field), record_get_name(field), 0);
        reject_bare_generic_annotations(p, record_get_body(function));
    }

    resolve_owner_fields(p);
    // Validate defaults once in an empty scope before any body can use them.
    for (Function *function = record_get_functions(p); function; function = record_get_next(function)) {
        if (is(record_get_name(function), "main") && record_get_module(function) && record_get_module(function) != module_for_source(p, record_get_input(p)))
            error(p, record_get_name(function), "imported modules may not define main");
        resolve_lifetimes(p, function);
        for (Field *field = record_get_params(function); field; field = record_get_next(field))
            record_set_param_index(field, record_bump_param_count(function));
        if (!record_get_body(function)) continue;
#ifdef HELIO_HOSTED
        h_f_check_defaults(host_handle(function, HANDLE_FUNCTION));
#else
        if (type_is_scoped(function->result) && !function->result_lifetime && !function->fresh_result)
            error(p, function->name, "cannot return a scoped value");
        Check defaults = {.program = p, .function = function, .scope_depth = 1};
        for (Field *field = function->params; field; field = field->next) {
            Node *initial = field->default_value;
            if (!initial) continue;
            check_constant(&defaults, initial);
            require_type(&defaults, initial->span, value(&defaults, initial), field->type);
        }
#endif
    }
    for (Function *function = record_get_functions(p); function; function = record_get_next(function)) {
        if (!record_get_body(function)) continue;
        if (is_specialization_template(function)) continue;
        link_parents(record_get_body(function), NULL);
#ifdef HELIO_HOSTED
        h_f_check_function(host_handle(function, HANDLE_FUNCTION));
#else
        Check ctx = {.program = p, .function = function, .scope_depth = 1};
        for (Field *field = function->params; field; field = field->next) {
            Symbol *symbol = bind(&ctx, field->name, field->type, false);
            if (type_is_scoped(field->type)) symbol->origin_depth = 1;
            if (field->lifetime) {
                Symbol *arena = lookup(ctx.scope, NULL, field->lifetime->name);
                symbol->arena = arena->arena;
            }
        }
        function->symbols = ctx.scope;
        Type *result = block_type_expected(&ctx, function->body, true,
                                  function->result->kind != T_VOID && function->result->kind != T_TUPLE,
                                  function->result);
        if (function->result->kind == T_TUPLE && !function->body->stops)
            error(p, function->name, "missing return value");
        if (!function->body->stops && function->result->kind != T_VOID) {
            if (!function->body->b) error(p, function->name, "missing return value");
            require_type(&ctx, function->body->b->span, result, function->result);
            if (function->result_lifetime) {
                Symbol *arena = lookup(ctx.scope, NULL, function->result_lifetime->name);
                if (function->body->b->arena != arena->arena)
                    error(p, function->body->b->span, "returned value is not valid for the declared arena '%.*s'",
                          (int)function->result_lifetime->name.len, function->result_lifetime->name.data);
            }
        }
#endif
    }
    record_set_contains_text(primitive(p,T_STRING), true);
    for (Type *type = record_get_types(p); type; type = record_get_next(type)) order_type(p, type, 0);
    for (Function *function = record_get_functions(p); function; function = record_get_next(function))
        tuple_shape_text(record_get_result(function));
    // Reading a text element would copy a pointer that could outlive the owner.
    for (Type *type = record_get_types(p); type; type = record_get_next(type)) {
        if (!record_get_owner_field(type)) continue;
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            if (record_get_lifetime(field) && record_get_element(record_get_type(field)) && record_get_contains_text(record_get_element(record_get_type(field))))
                error(p, record_get_name(field), "arena-backed field elements cannot contain strings");
    }
    // Fix the ABI for the entire call graph before visiting recursive calls.
    // The compiler bundle is called directly by C through the existing ABI.
    for (Function *f = record_get_functions(p); f; f = record_get_next(f)) {
        if (record_get_internal(p) || !record_get_body(f) || record_get_native(f) || f == record_get_entry(p) || record_get_result_lifetime(f) ||
            is_specialization_template(f)) continue;
        bool result_arena = record_get_contains_text(record_get_result(f)) &&
            !type_forbids_copy(record_get_result(f)) &&
            !record_get_contains_resource(record_get_result(f));
        record_set_result_arena(f, result_arena);
    }
    for (Function *function = record_get_functions(p); function; function = record_get_next(function))
        if (record_get_body(function) && !is_specialization_template(function)) plan_function_storage(p, function, 0);
    prove_owned_results(p);
#ifdef HELIO_HOSTED
    active_check = outer;
#endif
}

void check(Program *p) {
    check_with_entry(p, true);
}

void check_module(Program *p) {
    check_with_entry(p, false);
}

void h_compiler_reset_checker(void) {
#ifdef HELIO_HOSTED
    active_check = NULL;
#endif
}
