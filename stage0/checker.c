#include "helio_host.h"
#include "helio.h"

static Function *find_qualified_function(Program *p, Module *module, Span name) {
    for (Function *candidate = p->functions; candidate; candidate = candidate->next)
        if (candidate->module == module && same(function_export_name(candidate), name))
            return candidate;
    return NULL;
}

static Function *qualified_math_function(Program *p, Node *node) {
    if (!has_math_import(p, node->name.source)) error(p, node->name, "unknown module 'math'");
    static const char *const native[] = {
        "sqrt", "floor", "ceil", "round", "sin", "cos", "pow", "fabs", "to_int", "to_float"
    };
    for (Function *candidate = p->functions; candidate; candidate = candidate->next) {
        if (!same(candidate->name, node->span)) continue;
        if (candidate->name.source == &p->math) return candidate;
        for (size_t i = 0; i < sizeof(native) / sizeof(*native); i++)
            if (is(candidate->name, native[i]) && candidate->native) return candidate;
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
    return type && type->kind == T_OWNED && type->element == p->buffer_type;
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
        return type && type->kind == T_FLOAT ? "compiler_member_fabs" : "compiler_member_abs_int";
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
    const char *receiver = node->parsing_receiver ? receiver_function_name(node->span) : NULL;
    Function *target = receiver ?
        find_function(p, (Span){.data = receiver, .len = strlen(receiver)}) :
        find_function(p, node->span);
    if (!target) return NULL;
    if (node->span.source == &p->math) return target;
    if (target->native && receiver) return target;
    if (target->native && strncmp(target->native, "h_compiler_", 11) != 0 &&
        !(p->internal && node->span.len >= 9 && strncmp(node->span.data, "compiler_", 9) == 0))
        return NULL;
    if (target->name.source == &p->math) return NULL;
    return target;
}

static bool generic_function_accepts(Type *actual, Type *parameter, Function *target) {
    if (generic_value_type(actual, 0)) return true;
    return (actual->kind == T_OWNED || actual->kind == T_VIEW) &&
           !type_uses_generic(target->result, parameter);
}

static void prepare_generic_call(Program *p, Node *call, Function *target) {
    unsigned arity = 0;
    for (Type *param = target->generic_params; param; param = param->next) arity++;
    if ((unsigned)call->op > arity)
        error(p, call->span, "wrong number of function type arguments: expected at most %u, got %d",
              arity, call->op);
    for (Type *param = target->generic_params; param && param->id < (unsigned)call->op; param = param->next)
        if (!generic_function_accepts(call->generic_arguments[param->id], param, target))
            error(p, call->span, "generic type argument cannot escape its arena");
}

static void complete_generic_call(Program *p, Node *call, Function *target) {
    for (Type *param = target->generic_params; param; param = param->next) {
        Type **slot = &call->generic_arguments[param->id];
        if (!*slot) *slot = param->default_type;
        if (!*slot)
            error(p, call->span, "cannot infer type argument '%.*s'", (int)param->name.len, param->name.data);
        if (!generic_function_accepts(*slot, param, target))
            error(p, call->span, "generic type argument cannot escape its arena");
    }
}

static bool parameter_generics_bound(Type *type, Type **arguments) {
    if (type->kind == T_GENERIC) {
        Type *argument = type->id < 8 ? arguments[type->id] : NULL;
        return argument != NULL && !type_has_generic(argument);
    }
    if (type->generic_params) return false;
    if (type->template) {
        for (unsigned i = 0; i < type->type_arg_count; i++)
            if (!parameter_generics_bound(type->type_args[i], arguments)) return false;
        return true;
    }
    if (type->kind == T_ARRAY || type->kind == T_OPTION || type->kind == T_RESULT ||
        type->kind == T_OWNED || type->kind == T_VIEW)
        return parameter_generics_bound(type->element, arguments) &&
               (!type->failure || parameter_generics_bound(type->failure, arguments));
    return true;
}

// Contextual constructors need a concrete expected parameter type. Use type
// arguments already fixed on this call (explicit or inferred from earlier
// arguments) when every generic placeholder in the parameter is bound.
static Type *call_parameter_type(Program *p, Node *call, Type *parameter) {
    if (!type_has_generic(parameter) || !call->function || !call->function->generic_params)
        return parameter;
    Type *arguments[8] = {0};
    for (Type *param = call->function->generic_params; param; param = param->next)
        if (param->id < 8) arguments[param->id] = call->generic_arguments[param->id];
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
    Symbol *symbol;
    struct Borrow *next;
} Borrow;

typedef struct BorrowFrame {
    Borrow *saved;
    struct BorrowFrame *outer;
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
    if (node->kind == N_CALL && node->function && node->function->native &&
        is(node->function->name, "array.slice") && node->a) {
        borrow_expression(ctx, node->a);
        return;
    }
    if (node->kind != N_NAME || !node->symbol ||
        (node->symbol->type->kind != T_OWNED && node->symbol->type->kind != T_ARRAY)) return;
    Borrow *borrow = allocate(sizeof(*borrow));
    *borrow = (Borrow){node->symbol, ctx->borrows};
    ctx->borrows = borrow;
    node->symbol->borrow_count++;
}

static void end_borrows(Check *ctx) {
    BorrowFrame *frame = ctx->borrow_frames;
    if (!frame) h_fail("internal error: missing borrow frame");
    for (Borrow *borrow = ctx->borrows; borrow; borrow = borrow->next) {
        if (!borrow->symbol->borrow_count) h_fail("internal error: invalid borrow count");
        borrow->symbol->borrow_count--;
    }
    ctx->borrows = frame->saved;
    ctx->borrow_frames = frame->outer;
}

static void check_unborrowed_mutation(Program *p, Symbol *symbol, Span span) {
    if (symbol && symbol->borrow_count)
        error(p, span, symbol->type->kind == T_OWNED ?
              "cannot mutate an owned array while it is borrowed" :
              "cannot mutate an array while it is borrowed");
}

static void check_unborrowed_move(Program *p, Symbol *symbol, Span span) {
    if (symbol && symbol->borrow_count)
        error(p, span, "cannot move an owned handle while it is borrowed");
}

static int argument_count(Node *node) {
    int count = 0;
    for (Node *arg = node; arg; arg = arg->next) count++;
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
    if (!node->name.data || !module_receiver_shape(node->name, node->span, node->a) ||
        local_module_import(ctx->program, node->name)) return;
    for (Symbol *symbol = ctx->scope; symbol; symbol = symbol->next) {
        if (!same(symbol->name, node->name)) continue;
        Node *receiver = allocate(sizeof(*receiver));
        receiver->kind = N_NAME;
        receiver->span = node->name;
        receiver->parent = node;
        receiver->next = node->a;
        node->a = receiver;
        node->name = (Span){0};
        node->parsing_receiver = true;
        return;
    }
}

// A local binding with the same name as a module retains zero-argument
// receiver form for that binding. Explicit arguments continue to denote the
// qualified library call.
static void resolve_text_receiver(Check *ctx, Node *node) {
    resolve_module_receiver(ctx, node);
    if (!node->name.data || node->a || !zero_argument_member(node->span)) return;
    for (Symbol *symbol = ctx->scope; symbol; symbol = symbol->next) {
        if (!same(symbol->name, node->name)) continue;
        Node *receiver = allocate(sizeof(*receiver));
        receiver->kind = N_NAME;
        receiver->span = node->name;
        receiver->parent = node;
        node->a = receiver;
        node->name = (Span){0};
        node->parsing_receiver = true;
        return;
    }
}

static void automatic_collection(Node *node) {
    node->collection_form = COLLECTION_AUTOMATIC;
    node->origin_depth = 1; // Private storage has no lexical capability.
}

// Mutable bindings carry a conservative depth until all definitions are known.
static bool defer_escape(Node *node, int64_t depth) {
    if (depth < 1 || node->arena || !node->type || !type_is_scoped(node->type)) return false;
    node->deferred_escape = true;
    return true;
}

// Resolve owner fields before checking any uses, including forward references.
static void resolve_owner_fields(Program *p) {
    for (Type *t = p->types; t; t = t->next) {
        for (Field *f = t->fields; f; f = f->next) {
            if (f->type->kind != T_OWNER) continue;
            if (t->owner_field) error(p, f->name, "struct can have only one arena owner");
            t->owner_field = f;
        }
    }
    for (Type *t = p->types; t; t = t->next) {
        if ((t->element && t->element->owner_field) || (t->failure && t->failure->owner_field))
            error(p, t->name.data ? t->name : t->element->name, "owner struct cannot be a container element");
        for (Field *f = t->fields; f; f = f->next) {
            if (f->type->owner_field) error(p, f->name, "owner structs cannot be nested");
            if (!f->lifetime_name.data) {
                if (f->type->kind == T_STREAM)
                    error(p, f->name, "field cannot be a stream handle");
                if (type_is_scoped(f->type)) error(p, f->name, "field cannot be a scoped value");
                continue;
            }
            if (f->type->kind != T_OWNED && f->type->kind != T_VIEW &&
                !(t->generic_params && f->type->kind == T_GENERIC))
                error(p, f->name, "only owned and view fields may use an in clause");
            if (!t->owner_field || !same(f->lifetime_name, t->owner_field->name))
                error(p, f->lifetime_name, "field association must name an arena_owner field");
            f->lifetime = t->owner_field;
        }
    }
}

static void link_parents(Node *node, Node *parent) {
    for (; node; node = node->next) {
        node->parent = parent;
        link_parents(node->a, node);
        link_parents(node->b, node);
        link_parents(node->c, node);
    }
}

// The direct return consumes the owner and ends the borrow atomically.
static bool returning_owner(Node *name) {
    Node *init = name->parent;
    if (!init || init->kind != N_INIT) return false;
    Node *literal = init->parent;
    return literal && literal->kind == N_STRUCT && literal->annotation->owner_field &&
           same(init->span, literal->annotation->owner_field->name) &&
           literal->parent && literal->parent->kind == N_RETURN;
}

static void check_owner_literal(Program *p, Node *node, Type *type) {
    Node *owner = NULL;
    for (Node *item = node->a; item; item = item->next)
        if (same(item->span, type->owner_field->name)) owner = item->a;
    for (Node *item = node->a; item; item = item->next) {
        Field *field = find_field(type, item->span);
        Node *value = item->a;
        if (field->lifetime) {
            if (!owner || owner->kind != N_NAME || !value->arena ||
                value->arena->borrow_source != owner->symbol)
                error(p, value->span, "field does not belong to the supplied arena owner");
        } else if (value->origin_depth) {
            error(p, value->span, "scoped value would escape its arena");
        }
    }
}

static void check_owner_projection(Program *p, Node *field, Type *type) {
    if (field->a->kind != N_NAME)
        error(p, field->span, "bind the owner struct before accessing its fields");
    if (type->kind == T_OWNER)
        error(p, field->span, "cannot extract an arena owner from its struct");
    if (!type_is_scoped(type)) return;
    Node *use = field->parent;
    if (use && use->a == field) {
        if (use->kind == N_INDEX) return;
        if (use->kind == N_FIELD && is(use->span, "len") && type->element != p->buffer_type) return;
        const char *operation = NULL;
        if (use->kind == N_CALL && use->function && use->function->native) {
            if (is(use->function->name, "array.capacity")) operation = "array.capacity";
            else if (is(use->function->name, "buffer.len")) operation = "buffer.len";
            else if (is(use->function->name, "buffer.capacity")) operation = "buffer.capacity";
            else if (is(use->function->name, "buffer.string")) operation = "buffer.string";
        } else if ((use->kind == N_FIELD && zero_argument_member(use->span)) ||
                   (use->kind == N_CALL && use->parsing_receiver)) {
            operation = receiver_operation(p, use->span, type);
        }
        if (operation && (strcmp(operation, "array.capacity") == 0 ||
                          strcmp(operation, "buffer.len") == 0 ||
                          strcmp(operation, "buffer.capacity") == 0 ||
                          strcmp(operation, "buffer.string") == 0)) return;
    }
    error(p, field->span, "cannot extract an arena-backed field from its owner struct");
}

static void finish_value(Program *p, Node *node, Type *type) {
    if (type->kind == T_TUPLE && node->kind == N_CALL &&
        (!node->parent || !((node->parent->kind == N_DESTRUCT && node->parent->b == node) ||
                             (node->parent->kind == N_RETURN && node->parent->a == node))))
        error(p, node->span, "multiple return call requires destructuring or return");
    if (node->kind == N_CALL && node->function->fresh_result) {
        node->collection_form = COLLECTION_FRESH_CALL;
        node->origin_depth = 1;
    }
    node->type = type;
    if (node->kind == N_STRUCT && type->owner_field) check_owner_literal(p, node, type);
    if (node->kind == N_FIELD && node->a->type->owner_field)
        check_owner_projection(p, node, type);
    if (node->kind == N_ASSIGN) {
        Node *root = node->a;
        while (root->kind == N_INDEX || root->kind == N_FIELD) root = root->a;
        if (root->type->owner_field && root != node->a)
            error(p, node->span, "replace the whole owner struct instead of a field");
        // A mutable handle may have different origins on different paths.
        if (root == node->a && type_is_scoped(root->type) && root->symbol->arena != node->b->arena)
            root->symbol->arena = NULL;
    }
    // Index evaluation runs after the handle was read. It must not transfer
    // or replace the struct that keeps that storage alive.
    if (node->kind == N_NAME && type->owner_field &&
        (!node->parent || node->parent->kind != N_FIELD)) {
        for (Node *child = node; child->parent; child = child->parent) {
            Node *index = child->parent;
            if (index->kind == N_INDEX && index->b == child && index->a->kind == N_FIELD &&
                index->a->a->symbol == node->symbol)
                error(p, node->span, "cannot move an owner struct during indexing");
        }
    }
}


static void check_owner_access(Check *ctx, Node *node) {
    if (!node->symbol || node->symbol->type->kind != T_OWNER) return;
    for (Symbol *s = ctx->scope; s; s = s->next)
        if (s->borrow_source == node->symbol && !returning_owner(node))
            error(ctx->program, node->span, "arena owner is borrowed");
}

typedef struct {
    const char *name, *native;
    TypeKind result;
    unsigned argc;
    TypeKind args[7];
    bool internal;
} Builtin;

static void install_builtin(Program *p, const Builtin *builtin, bool math_private) {
    Function *function = allocate(sizeof(*function));
    *function = (Function){
        .name = {.data = builtin->name, .len = strlen(builtin->name)},
        .result = primitive(p, builtin->result), .native = builtin->native,
        .math_private = math_private, .next = p->functions
    };
    p->functions = function;
    Field **tail = &function->params;
    for (unsigned arg = 0; arg < builtin->argc; arg++) {
        *tail = allocate(sizeof(**tail));
        (*tail)->type = primitive(p, builtin->args[arg]);
        tail = &(*tail)->next;
    }
}

static void install_typed_builtin(Program *p, const char *name, const char *native,
                                  Type *result, unsigned argc, Type **args) {
    Function *function = allocate(sizeof(*function));
    *function = (Function){
        .name = {.data = name, .len = strlen(name)}, .result = result, .native = native,
        .next = p->functions
    };
    p->functions = function;
    Field **tail = &function->params;
    for (unsigned arg = 0; arg < argc; arg++) {
        *tail = allocate(sizeof(**tail));
        (*tail)->type = args[arg];
        tail = &(*tail)->next;
    }
}

static void install_exported_builtin(Program *p, const char *module, const char *name,
                                     const char *public_name, const char *native,
                                     Type *result, unsigned argc, Type **args) {
    install_typed_builtin(p, name, native, result, argc, args);
    p->functions->public_name = public_name;
    p->functions->builtin_module = module;
}

static void mark_exported_builtin(Program *p, const char *name, const char *public_name,
                                  const char *module) {
    for (Function *function = p->functions; function; function = function->next)
        if (function->native && is(function->name, name)) {
            function->public_name = public_name;
            function->builtin_module = module;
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
        Span name = {.data = math[i].name, .len = strlen(math[i].name), .source = &p->math};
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
        if (builtin->internal && !p->internal) continue;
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
    Type *arena = &p->arena_type;
    Type *io_error = allocate(sizeof(*io_error));
    Field *io_operation = allocate(sizeof(*io_operation));
    Field *io_kind = allocate(sizeof(*io_kind));
    Field *io_message = allocate(sizeof(*io_message));
    *io_operation = (Field){.name = {"operation", 9}, .type = string};
    *io_kind = (Field){.name = {"kind", 4}, .type = string};
    *io_message = (Field){.name = {"message", 7}, .type = string};
    io_operation->next = io_kind;
    io_kind->next = io_message;
    *io_error = (Type){.kind = T_STRUCT, .id = ++p->type_id,
                       .name = {"IoError", 7}, .fields = io_operation,
                       .declared = true, .public = true, .next = p->types};
    p->types = io_error;
    p->io_error_type = io_error;
    Type *stream = allocate(sizeof(*stream));
    *stream = (Type){.kind = T_STREAM, .id = ++p->type_id,
                     .name = {"Stream", 6}, .declared = true, .public = true,
                     .next = p->types};
    p->types = stream;
    p->stream_type = stream;
    install_exported_builtin(p, "arena", "arena.new", "new", "h_arena_init", &p->owner_type, 0, NULL);
    install_exported_builtin(p, "arena", "arena.destroy", "destroy", "h_arena_destroy", primitive(p, T_VOID), 1, (Type *[]){&p->owner_type});
    Type *owned_buffer = scoped_type(p, T_OWNED, p->buffer_type);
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
    p->functions->result_lifetime = p->functions->params;
    install_exported_builtin(p, "buffer", "buffer.with_capacity", "with_capacity", "h_buffer_with_capacity", owned_buffer, 2, buffer_capacity_args);
    p->functions->result_lifetime = p->functions->params;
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
    return call->arguments ? call->arguments[parameter->param_index] : NULL;
}

static void bind_argument(Node *call, Field *parameter, Node *argument) {
    if (!call->arguments)
        call->arguments = allocate(call->function->param_count * sizeof(*call->arguments));
    if (argument) {
        argument->parameter = parameter;
        call->arguments[parameter->param_index] = argument->kind == N_NAMED_ARG ? argument->a : argument;
    } else {
        call->arguments[parameter->param_index] = parameter->default_value;
    }
}

static const char *type_name(Type *type) {
    if (type->kind == T_TUPLE) {
        Buffer name = {0};
        append(&name, "(");
        for (Field *part = type->fields; part; part = part->next)
            append(&name, "%s%s", part == type->fields ? "" : ", ", type_name(part->type));
        append(&name, ")");
        return name.data;
    }
    if (type->kind == T_GENERIC) return format("%.*s", (int)type->name.len, type->name.data);
    if (type->template) {
        Buffer name = {0};
        append(&name, "%.*s[", (int)type->name.len, type->name.data);
        for (unsigned i = 0; i < type->type_arg_count; i++)
            append(&name, "%s%s", i ? ", " : "", type_name(type->type_args[i]));
        append(&name, "]");
        return name.data;
    }
    if (type->kind == T_ARRAY)
        return format("[%s; %" PRId64 "]", type_name(type->element), type->length);
    if (type->kind == T_OWNED || type->kind == T_VIEW)
        return format("%s[%s]", type->kind == T_OWNED ? "owned" : "view", type_name(type->element));
    if (type->kind == T_OPTION) return format("option[%s]", type_name(type->element));
    if (type->kind == T_RESULT) return format("result[%s, %s]", type_name(type->element), type_name(type->failure));
    return format("%.*s", (int)type->name.len, type->name.data);
}

static void reject_bare_generic_struct(Program *p, Type *type, Span site, unsigned depth) {
    if (!type || depth > 64) return;
    if (type->kind == T_STRUCT && type->module &&
        module_for_source(p, site.source) != type->module &&
        !(type->template ? type->template->public : type->public))
        error(p, site, "private member '%.*s'", (int)type->name.len, type->name.data);
    if (type->kind == T_STRUCT && type->generic_params && !type->template)
        error(p, site, "generic struct requires type arguments");
    if (type->kind == T_ARRAY || type->kind == T_OPTION || type->kind == T_RESULT) {
        reject_bare_generic_struct(p, type->element, site, depth + 1);
        reject_bare_generic_struct(p, type->failure, site, depth + 1);
    }
    if (type->template)
        for (unsigned i = 0; i < type->type_arg_count; i++)
            reject_bare_generic_struct(p, type->type_args[i], site, depth + 1);
}

static void reject_bare_generic_annotations(Program *p, Node *node) {
    if (!node) return;
    reject_bare_generic_struct(p, node->annotation, node->span, 0);
    reject_bare_generic_annotations(p, node->a);
    reject_bare_generic_annotations(p, node->b);
    reject_bare_generic_annotations(p, node->c);
    reject_bare_generic_annotations(p, node->next);
}

// Move snapshots only contain the visible move-only bindings, innermost first.
static HString move_snapshot(Symbol *scope) {
    size_t count = 0;
    for (Symbol *symbol = scope; symbol; symbol = symbol->next)
        if (type_is_move_only(symbol->type)) count++;
    if (!count) return h_string("", 0);
    char *bits = h_allocate(count);
    size_t i = 0;
    for (Symbol *symbol = scope; symbol; symbol = symbol->next)
        if (type_is_move_only(symbol->type)) bits[i++] = symbol->moved;
    return h_string(bits, count);
}

static void restore_moves(Symbol *scope, HString bits, bool merge) {
    if (!bits.len) return;
    size_t i = 0;
    for (Symbol *symbol = scope; symbol; symbol = symbol->next)
        if (type_is_move_only(symbol->type))
            symbol->moved = bits.data[i++] || (merge && symbol->moved);
}

static Node *pattern_child_node(Node *node) {
    return node->kind == N_ARM ? node->b : node->a;
}

static bool pattern_first_variant(Node *node) {
    return is(node->span, "some") || is(node->span, "ok");
}

static Type *tag_payload(Program *p, Node *node, Type *type) {
    if (type->kind == T_OPTION) {
        if (is(node->span, "some")) return type->element;
        if (is(node->span, "none")) return NULL;
    }
    if (type->kind == T_RESULT) {
        if (is(node->span, "ok")) return type->element;
        if (is(node->span, "err")) return type->failure;
    }
    error(p, node->span, "invalid variant '%.*s' for %s",
          (int)node->span.len, node->span.data, type_name(type));
    return NULL;
}

static const char *variant_spelling(Type *type, bool first) {
    if (type->kind == T_OPTION) return first ? "some" : "none";
    return first ? "ok" : "err";
}

static Type *variant_payload(Type *type, bool first) {
    if (type->kind == T_OPTION) return first ? type->element : NULL;
    return first ? type->element : type->failure;
}

static void check_pattern_variant(Program *p, Node *node, Type *type) {
    Type *payload = tag_payload(p, node, type);
    Node *child = pattern_child_node(node);
    bool binding = node->name.data != NULL;
    // A bare `none` payload is a binding named none for non-option payloads,
    // but the nested `none` variant when the payload itself is an option.
    if (payload && payload->kind == T_OPTION && binding && !child && is(node->name, "none")) {
        Node *nested = allocate(sizeof(*nested));
        *nested = (Node){.kind = N_PATTERN, .span = node->name};
        if (node->kind == N_ARM) node->b = nested;
        else node->a = nested;
        node->name = (Span){0};
        child = nested;
        binding = false;
    }
    if (!payload) {
        if (binding || child)
            error(p, node->span, "pattern does not accept a payload binding");
        node->type = NULL;
        return;
    }
    if (!binding && !child)
        error(p, node->span, "pattern requires a payload binding");
    node->type = payload;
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
    Node *node;
    Node *owner;
    struct PatternRef *next;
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
        for (PatternRef *ref = refs; ref; ref = ref->next) {
            if (pattern_first_variant(ref->node) != first) continue;
            present = true;
            Node *child = pattern_child_node(ref->node);
            if (!child) covers = true;
            else { *tail = pattern_ref(child, ref->owner); tail = &(*tail)->next; }
        }
        if (!present) {
            if (span && !*span && refs) *span = refs->node;
            return format("%s", variant_spelling(type, first));
        }
        Type *payload = variant_payload(type, first);
        if (!payload || covers) continue;
        Node *inner_span = NULL;
        char *inner = missing_nested_pattern(p, payload, children, &inner_span);
        if (inner) {
            if (span) *span = inner_span ? inner_span : (refs ? refs->node : NULL);
            return format("%s(%s)", variant_spelling(type, first), inner);
        }
    }
    return NULL;
}

static void validate_match_patterns(Program *p, Node *match, Type *type) {
    for (Node *arm = match->b; arm; arm = arm->next)
        check_pattern_variant(p, arm, type);
    for (Node *a = match->b; a; a = a->next)
        for (Node *b = a->next; b; b = b->next) {
            Node *conflict = pattern_overlap(a, b, type);
            if (!conflict) continue;
            bool duplicate = !pattern_child_node(a) && !pattern_child_node(b);
            if (duplicate) error(p, b->span, "duplicate match case");
            error(p, conflict->span, "overlapping match pattern");
        }
    bool has_first = false, has_second = false;
    for (Node *arm = match->b; arm; arm = arm->next) {
        if (pattern_first_variant(arm)) has_first = true;
        else has_second = true;
    }
    if (!has_first || !has_second)
        error(p, match->span, "match requires both %s cases",
              type->kind == T_OPTION ? "some and none" : "ok and err");
    for (int pass = 0; pass < 2; pass++) {
        bool first = pass == 0;
        Type *payload = variant_payload(type, first);
        if (!payload) continue;
        PatternRef *children = NULL, **tail = &children;
        bool present = false, covers = false;
        for (Node *arm = match->b; arm; arm = arm->next) {
            if (pattern_first_variant(arm) != first) continue;
            present = true;
            Node *child = pattern_child_node(arm);
            if (!child) covers = true;
            else { *tail = pattern_ref(child, arm); tail = &(*tail)->next; }
        }
        if (!present || covers) continue;
        Node *span = NULL;
        char *missing = missing_nested_pattern(p, payload, children, &span);
        if (missing)
            error(p, span ? span->span : match->span,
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
    Symbol *symbol = allocate(sizeof(*symbol));
    *symbol = (Symbol){.name = name, .type = type, .mutable = mutable,
                       .id = ++ctx->program->symbol_id, .next = ctx->scope,
                       .scope_depth = ctx->scope_depth};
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
    for (Symbol *symbol = first; symbol != end; symbol = symbol->next)
        append(&snapshot, "%.*s\n", (int)symbol->name.len, symbol->name.data);
    int64_t index = h_f_scope_index(h_string(snapshot.data, snapshot.len), h_string(name.data, name.len));
    if (index < 0) return NULL;
    for (Symbol *symbol = first; symbol != end; symbol = symbol->next)
        if (index-- == 0) return symbol;
    h_fail("internal error: invalid scope index");
    return NULL;
}

static Check *current_check(void) {
    if (!active_check) h_fail("internal error: no active checker scope");
    return active_check;
}

static HBuffer *check_handles(void) { return &current_check()->program->check_handles; }

static int64_t node_id(Node *node) {
    if (!node) return 0;
    if (!node->check_handle) node->check_handle = host_handle(check_handles(), node, HANDLE_NODE);
    return node->check_handle;
}

static int64_t type_id(Type *type) {
    if (!type) return 0;
    if (!type->check_handle) type->check_handle = host_handle(check_handles(), type, HANDLE_TYPE);
    return type->check_handle;
}

static int64_t field_id(Field *field) {
    if (!field) return 0;
    if (!field->check_handle) field->check_handle = host_handle(check_handles(), field, HANDLE_FIELD);
    return field->check_handle;
}

static void *check_record(int64_t handle, HandleKind kind) {
    if (!handle) h_fail("internal error: missing checker record");
    return host_record(check_handles(), handle, kind);
}

static bool open_array(Type *type) { return type && type->kind == T_ARRAY && type->length == 0; }


static bool generic_accepts_inner(Program *p, Node *call, Type *actual, Type *expected) {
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
        return generic_accepts_inner(p, call, actual->element, expected->element);
    }
    if (!type_has_generic(expected)) return false;
    if (actual->kind != expected->kind ||
        (expected->kind == T_ARRAY && expected->length != 0 && actual->length != expected->length)) return false;
    if (expected->kind == T_ARRAY || expected->kind == T_OPTION || expected->kind == T_RESULT) {
        bool element = type_has_generic(expected->element) ?
            generic_accepts_inner(p, call, actual->element, expected->element) :
            actual->element == expected->element;
        if (!element) return false;
        if (expected->failure)
            return type_has_generic(expected->failure) ?
                generic_accepts_inner(p, call, actual->failure, expected->failure) :
                actual->failure == expected->failure;
        return true;
    }
    if (expected->template) {
        if (actual->template != expected->template) return false;
        for (unsigned i = 0; i < expected->type_arg_count; i++)
            if (type_has_generic(expected->type_args[i]) ?
                !generic_accepts_inner(p, call, actual->type_args[i], expected->type_args[i]) :
                actual->type_args[i] != expected->type_args[i]) return false;
        return true;
    }
    return false;
}

static bool generic_accepts(Program *p, Node *call, Type *actual, Type *expected) {
    return generic_accepts_inner(p, call, actual, expected);
}

static void replace_generic_annotations(Program *p, Node *node, Type **arguments) {
    if (!node) return;
    if (node->annotation && type_has_generic(node->annotation))
        node->annotation = specialize_type(p, node->annotation, arguments);
    for (unsigned i = 0; i < 8; i++)
        if (node->generic_arguments[i] && type_has_generic(node->generic_arguments[i]))
            node->generic_arguments[i] = specialize_type(p, node->generic_arguments[i], arguments);
    replace_generic_annotations(p, node->a, arguments);
    replace_generic_annotations(p, node->b, arguments);
    replace_generic_annotations(p, node->c, arguments);
    replace_generic_annotations(p, node->next, arguments);
}

bool h_compiler_check_generic_accepts(int64_t call_id, int64_t actual_id, int64_t expected_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    return generic_accepts(current_check()->program, call,
                           check_record(actual_id, HANDLE_TYPE), check_record(expected_id, HANDLE_TYPE));
}

int64_t h_compiler_check_parameter_type(int64_t call_id, int64_t parameter_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    Field *parameter = check_record(parameter_id, HANDLE_FIELD);
    return type_id(call_parameter_type(current_check()->program, call, parameter->type));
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
    check_unborrowed_mutation(current_check()->program, node->symbol, node->span);
}

static Node *copy_node(Node *node) {
    if (!node) return NULL;
    Node *copy = allocate(sizeof(*copy));
    *copy = *node;
    copy->a = copy_node(node->a); copy->b = copy_node(node->b);
    copy->c = copy_node(node->c); copy->next = copy_node(node->next);
    copy->type = NULL; copy->symbol = NULL; copy->function = NULL;
    copy->arguments = NULL; copy->parameter = NULL; copy->arena = NULL;
    copy->origin_depth = 0; copy->stops = false; copy->check_handle = 0;
    return copy;
}

static Field *copy_params(Field *field, Node *call) {
    Field *first = NULL, **tail = &first;
    for (; field; field = field->next) {
        Field *copy = allocate(sizeof(*copy));
        *copy = *field;
        copy->next = NULL; copy->check_handle = 0; copy->param_index = 0;
        if (open_array(field->type)) {
            Node *argument = call->arguments[field->param_index];
            Node *expression = argument && argument->kind == N_NAMED_ARG ? argument->a : argument;
            if (!expression || expression->type->kind != T_ARRAY || expression->type->length == 0 ||
                expression->type->element !=
                    specialize_type(current_check()->program, field->type->element,
                                    call->generic_arguments))
                error(current_check()->program, expression ? expression->span : call->span,
                      "type mismatch: expected %s, got %s", type_name(field->type),
                      expression ? type_name(expression->type) : "missing argument");
            copy->type = expression->type;
        } else if (type_has_generic(field->type)) {
            copy->type = specialize_type(current_check()->program, field->type,
                                         call->generic_arguments);
        }
        *tail = copy; tail = &copy->next;
    }
    return first;
}

static bool same_concrete_signature(Function *function, Function *base, Field *params, Node *call) {
    if (function->template != base) return false;
    for (Type *param = base->generic_params; param; param = param->next)
        if (function->generic_arguments[param->id] != call->generic_arguments[param->id]) return false;
    Field *left = function->params;
    for (Field *right = params; left && right; left = left->next, right = right->next)
        if (left->type != right->type) return false;
    return !left;
}

bool h_compiler_check_open_array_accepts(int64_t actual_id, int64_t expected_id) {
    Type *actual = check_record(actual_id, HANDLE_TYPE);
    Type *expected = check_record(expected_id, HANDLE_TYPE);
    return open_array(expected) && actual->kind == T_ARRAY && actual->length > 0 &&
           actual->element == expected->element;
}

int64_t h_compiler_check_specialize_call(int64_t call_id) {
    Node *call = check_record(call_id, HANDLE_NODE);
    Function *base = call->function;
    complete_generic_call(current_check()->program, call, base);
    bool needs = false;
    for (Field *field = base->params; field; field = field->next) if (open_array(field->type)) needs = true;
    if (base->generic_params) needs = true;
    if (!needs) return host_handle(check_handles(), base, HANDLE_FUNCTION);
    Field *params = copy_params(base->params, call);
    Program *p = current_check()->program;
    for (Function *candidate = p->functions; candidate; candidate = candidate->next) {
        if (same_concrete_signature(candidate, base, params, call)) {
            call->function = candidate;
            return host_handle(check_handles(), candidate, HANDLE_FUNCTION);
        }
    }
    unsigned count = 0;
    for (Function *candidate = p->functions; candidate; candidate = candidate->next)
        if (candidate->template == base) count++;
    if (count >= 128) error(p, call->span, "specialization limit exceeded (128 per function)");
    Function *special = allocate(sizeof(*special));
    *special = *base;
    for (Type *param = base->generic_params; param; param = param->next)
        special->generic_arguments[param->id] = call->generic_arguments[param->id];
    special->params = params; special->body = copy_node(base->body); special->symbols = NULL;
    special->generic_params = NULL;
    if (type_has_generic(base->result))
        special->result = specialize_type(p, base->result, call->generic_arguments);
    replace_generic_annotations(p, special->body, call->generic_arguments);
    special->template = base; special->specialization_id = count + 1; special->next = NULL;
    Function **tail = &p->functions;
    while (*tail) tail = &(*tail)->next;
    *tail = special;
    call->function = special;
    return host_handle(check_handles(), special, HANDLE_FUNCTION);
}

HString h_compiler_check_kind(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    const char *name = node_kind_name(node->kind);
    return h_string(name, strlen(name));
}

int64_t h_compiler_check_child(int64_t handle, int64_t index) {
    Node *node = check_record(handle, HANDLE_NODE);
    Node *children[] = {node->a, node->b, node->c, node->next};
    return node_id(children[h_index(index, 4, "internal error: invalid checker child index")]);
}

HString h_compiler_check_text(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return h_string(node->span.data, node->span.len);
}

HString h_compiler_check_op(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    const char *op = spelling(node->op);
    return h_string(op, strlen(op));
}

void h_compiler_check_error(int64_t handle, HString message) {
    Node *node = check_record(handle, HANDLE_NODE);
    error(current_check()->program, node->span, "%.*s", (int)message.len, message.data);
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
    return type_id(annotation ? node->annotation : node->type);
}

void h_compiler_check_set_type(int64_t handle, int64_t type) {
    Node *node = check_record(handle, HANDLE_NODE);
    finish_value(current_check()->program, node, check_record(type, HANDLE_TYPE));
}

void h_compiler_check_context_tag(int64_t handle, int64_t type) {
    Node *node = check_record(handle, HANDLE_NODE);
    node->kind = N_TAG;
    node->annotation = check_record(type, HANDLE_TYPE);
    node->function = NULL;
    node->name = (Span){0};
    node->arguments = NULL;
    node->parameter = NULL;
}

int64_t h_compiler_check_type_kind(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return type->kind;
}

HString h_compiler_check_type_name(int64_t handle) {
    const char *name = type_name(check_record(handle, HANDLE_TYPE));
    return h_string(name, strlen(name));
}

int64_t h_compiler_check_element(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return type_id(type->element);
}

int64_t h_compiler_check_failure(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return type_id(type->failure);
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
    if (!type->name.data) type->name = node->span;
    return type_id(type);
}

int64_t h_compiler_check_scoped_type(int64_t kind, int64_t element) {
    return type_id(scoped_type(current_check()->program, (TypeKind)kind,
                               host_record(check_handles(), element, HANDLE_TYPE)));
}

bool h_compiler_check_defer_escape(int64_t handle, int64_t depth) {
    return defer_escape(check_record(handle, HANDLE_NODE), depth);
}
int64_t h_compiler_check_origin(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->origin_depth;
}

void h_compiler_check_set_origin(int64_t handle, int64_t depth) {
    Node *node = check_record(handle, HANDLE_NODE);
    node->origin_depth = depth;
}

int64_t h_compiler_check_binding_depth(int64_t handle, bool origin) {
    Node *node = check_record(handle, HANDLE_NODE);
    return origin ? node->symbol->origin_depth : node->symbol->scope_depth;
}

void h_compiler_check_lifetime(int64_t depth, int64_t origin) {
    Symbol *symbol = current_check()->scope;
    symbol->scope_depth = depth;
    symbol->origin_depth = origin;
}

bool h_compiler_check_moved(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->symbol->moved;
}

void h_compiler_check_mark_moved(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    check_unborrowed_move(current_check()->program, node->symbol, node->span);
    node->symbol->moved = true;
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

int64_t h_compiler_check_binding(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    node->symbol = node->name.data ? NULL : lookup(current_check()->scope, NULL, node->span);
    check_owner_access(current_check(), node);
    if (node->symbol) node->arena = node->symbol->arena;
    return node->symbol ? type_id(node->symbol->type) : 0;
}

/* Compile-time identity, separate from scope depth for sibling arenas. */
void h_compiler_check_set_provenance(int64_t node_handle, int64_t source_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Node *source = check_record(source_handle, HANDLE_NODE);
    node->arena = source->arena;
}
void h_compiler_check_bind_provenance(int64_t owner_handle, int64_t source_handle) {
    Node *owner = check_record(owner_handle, HANDLE_NODE);
    Node *source = check_record(source_handle, HANDLE_NODE);
    if (owner->symbol) owner->symbol->arena = source->arena;
}
void h_compiler_check_automatic_collection(int64_t handle) {
    automatic_collection(check_record(handle, HANDLE_NODE));
}
void h_compiler_check_memory_provenance(int64_t node_handle, int64_t arena_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Node *arena = check_record(arena_handle, HANDLE_NODE);
    node->arena = arena->arena;
}
int64_t h_compiler_check_temporary_text(int64_t node_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    for (Symbol *symbol = current_check()->scope; symbol; symbol = symbol->next) {
        if (symbol->type->kind == T_ARENA) {
            node->arena = symbol->arena;
            return symbol->origin_depth;
        }
    }
    return 0;
}
void h_compiler_check_relocate(int64_t source_handle, int64_t destination_handle) {
    Node *source = check_record(source_handle, HANDLE_NODE);
    Node *destination = check_record(destination_handle, HANDLE_NODE);
    Symbol *from = source->symbol, *to = destination->symbol;
    if (from->borrow_source) error(current_check()->program, source->span, "cannot relocate a borrowed arena");
    if (from == to || from->scope_depth != to->scope_depth + 1)
        error(current_check()->program, source->span, "relocation destination must be the enclosing arena");
    for (Symbol *symbol = current_check()->scope; symbol; symbol = symbol->next) {
        if (symbol != from && symbol->arena == from) {
            symbol->arena = to;
            symbol->origin_depth = to->origin_depth;
        }
    }
    from->moved = true;
}
void h_compiler_check_require_parameter_arena(int64_t node_handle, int64_t parameter_handle,
                                              int64_t arena_argument_handle) {
    Node *node = check_record(node_handle, HANDLE_NODE);
    Field *parameter = check_record(parameter_handle, HANDLE_FIELD);
    Node *arena_argument = check_record(arena_argument_handle, HANDLE_NODE);
    if (parameter->lifetime && node->arena != arena_argument->arena)
        error(current_check()->program, node->span, "value is not associated with required arena '%.*s'",
              (int)parameter->lifetime->name.len, parameter->lifetime->name.data);
}
void h_compiler_check_call_provenance(int64_t call_handle) {
    Node *call = check_record(call_handle, HANDLE_NODE);
    if (!call->function->result_lifetime) return;
    Node *argument = bound_argument(call, call->function->result_lifetime);
    if (!argument) h_fail("internal error: missing arena argument");
    call->arena = argument->arena;
    call->origin_depth = argument->origin_depth;
}
void h_compiler_check_return_arena(int64_t expression_handle, int64_t function_handle) {
    Node *expression = check_record(expression_handle, HANDLE_NODE);
    Function *function = check_record(function_handle, HANDLE_FUNCTION);
    Symbol *wanted = function->result_lifetime ?
        lookup(function->symbols, NULL, function->result_lifetime->name) : NULL;
    if (!wanted || expression->arena != wanted->arena)
        error(current_check()->program, expression->span,
              "returned value is not valid for the declared arena '%.*s'",
              function->result_lifetime ? (int)function->result_lifetime->name.len : 0,
              function->result_lifetime ? function->result_lifetime->name.data : "");
}
void h_compiler_check_parameter_provenance(int64_t parameter_handle, int64_t arena_handle) {
    Field *parameter = check_record(parameter_handle, HANDLE_FIELD);
    Field *arena = check_record(arena_handle, HANDLE_FIELD);
    Symbol *value = lookup(current_check()->scope, NULL, parameter->name);
    Symbol *capability = lookup(current_check()->scope, NULL, arena->name);
    if (!value || !capability) h_fail("internal error: missing parameter provenance");
    value->arena = capability->arena;
}

bool h_compiler_check_math_constant(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return math_constant_node(current_check()->program, node) != NULL;
}

bool h_compiler_check_mutable(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->symbol && node->symbol->mutable;
}

int64_t h_compiler_check_target(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    Program *p = current_check()->program;
    resolve_text_receiver(current_check(), node);
    if (node->name.data) {
        if (is(node->name, "math")) {
            node->function = qualified_math_function(p, node);
        } else {
            Module *module = find_module(p, node->name);
            Function *candidate = find_qualified_function(p, module, node->span);
            if (candidate) {
                if (!candidate->public)
                    error(p, node->span, "private member '%.*s'", (int)node->span.len, node->span.data);
                node->function = candidate;
            }
        }
        if (!node->function) error(p, node->span, "unknown export '%.*s'", (int)node->span.len, node->span.data);
    } else node->function = unqualified_call(p, node);
    if (node->function) prepare_generic_call(p, node, node->function);
    return host_handle(check_handles(), node->function, HANDLE_FUNCTION);
}

int64_t h_compiler_check_params(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return field_id(function->params);
}

int64_t h_compiler_check_result(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return type_id(function->result);
}

int64_t h_compiler_check_result_lifetime(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return field_id(function->result_lifetime);
}

bool h_compiler_check_native(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return function->native != NULL;
}

bool h_compiler_check_receiver(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->parsing_receiver;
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
    const char *operation = receiver_operation(p, node->span, type);
    if (!operation) return 0;
    Function *target = find_function(p, (Span){.data = operation, .len = strlen(operation)});
    if (!target) return 0;
    node->function = target;
    return host_handle(check_handles(), target, HANDLE_FUNCTION);
}

HString h_compiler_check_function_name(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return h_string(function->name.data, function->name.len);
}

bool h_compiler_check_rewrite_member(int64_t handle, int64_t type_handle) {
    Program *p = current_check()->program;
    Node *node = check_record(handle, HANDLE_NODE);
    Type *type = check_record(type_handle, HANDLE_TYPE);
    if (!zero_argument_member(node->span) || !receiver_operation(p, node->span, type))
        return false;
    node->kind = N_CALL;
    node->parsing_receiver = true;
    node->name = (Span){0};
    return true;
}

int64_t h_compiler_check_fields(int64_t handle) {
    Type *type = check_record(handle, HANDLE_TYPE);
    return field_id(type->fields);
}

int64_t h_compiler_check_field_next(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return field_id(field->next);
}

int64_t h_compiler_check_field_type(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return type_id(field->type);
}

HString h_compiler_check_field_name(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return h_string(field->name.data ? field->name.data : "", field->name.len);
}

int64_t h_compiler_check_field_lifetime(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return field_id(field->lifetime);
}

int64_t h_compiler_check_default(int64_t handle) {
    Field *field = check_record(handle, HANDLE_FIELD);
    return node_id(field->default_value);
}

int64_t h_compiler_check_argument(int64_t call, int64_t parameter) {
    return node_id(bound_argument(check_record(call, HANDLE_NODE), check_record(parameter, HANDLE_FIELD)));
}

void h_compiler_check_bind_argument(int64_t call, int64_t parameter, int64_t argument) {
    bind_argument(check_record(call, HANDLE_NODE), check_record(parameter, HANDLE_FIELD),
                  host_record(check_handles(), argument, HANDLE_NODE));
}

int64_t h_compiler_check_scope(void) {
    Symbol *scope = current_check()->scope;
    if (!scope) return 0;
    if (!scope->check_handle)
        scope->check_handle = host_handle(check_handles(), scope, HANDLE_SYMBOL);
    return scope->check_handle;
}

void h_compiler_check_restore_scope(int64_t scope) {
    current_check()->scope = host_record(check_handles(), scope, HANDLE_SYMBOL);
}

int64_t h_compiler_check_bind_span(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    if ((node->kind == N_ARM || node->kind == N_PATTERN) && !node->name.data) return 0;
    Span *binding = node->kind == N_RANGE || node->kind == N_FOREACH ||
                    node->kind == N_ARM || node->kind == N_PATTERN ?
        &node->name : &node->span;
    return host_handle(check_handles(), binding, HANDLE_SPAN);
}

int64_t h_compiler_check_param_span(int64_t handle) {
    Field *parameter = check_record(handle, HANDLE_FIELD);
    return host_handle(check_handles(), &parameter->name, HANDLE_SPAN);
}

int64_t h_compiler_check_function_span(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return host_handle(check_handles(), &function->name, HANDLE_SPAN);
}

void h_compiler_check_span_error(int64_t handle, HString message) {
    Span *span = check_record(handle, HANDLE_SPAN);
    error(current_check()->program, *span, "%.*s", (int)message.len, message.data);
}

bool h_compiler_check_duplicate(int64_t handle, int64_t boundary) {
    Span *span = check_record(handle, HANDLE_SPAN);
    Symbol *end = host_record(check_handles(), boundary, HANDLE_SYMBOL);
    return lookup(current_check()->scope, end, *span) != NULL;
}

void h_compiler_check_declare(int64_t handle, int64_t type, bool mutable, int64_t owner) {
    Check *ctx = current_check();
    Span *name = check_record(handle, HANDLE_SPAN);
    Type *binding_type = check_record(type, HANDLE_TYPE);
    Symbol *symbol = allocate(sizeof(*symbol));
    *symbol = (Symbol){
        .name = *name, .type = binding_type, .mutable = mutable,
        .id = ++ctx->program->symbol_id, .next = ctx->scope
    };
    if (binding_type->kind == T_ARENA) symbol->arena = symbol;
    ctx->scope = symbol;
    if (owner) {
        Node *node = check_record(owner, HANDLE_NODE);
        if (node->kind == N_ARENA && node->b) symbol->borrow_source = node->b->symbol;
        node->symbol = symbol;
    }
}

bool h_compiler_check_is_var(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->mutable;
}

void h_compiler_check_discard_branch(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    node->kind = node->kind == N_MATCH_EXPR ? N_MATCH_STMT : N_IF_STMT;
}

int64_t h_compiler_check_body(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    return node_id(function->body);
}

void h_compiler_check_save_params(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    function->symbols = current_check()->scope;
}

bool h_compiler_check_stops(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->stops;
}

void h_compiler_check_set_stops(int64_t handle, bool stops) {
    Node *node = check_record(handle, HANDLE_NODE);
    node->stops = stops;
}

int64_t h_compiler_check_stream_type(void) {
    return type_id(current_check()->program->stream_type);
}

int64_t h_compiler_check_stream_result(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    Program *p = current_check()->program;
    return type_id(tagged_type(p, primitive(p, T_BOOL), p->io_error_type, node->span));
}

void h_compiler_check_mark_stream(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    if (!node->symbol) h_fail("internal error: missing stream binding");
    node->symbol->stream_scoped = true;
}

bool h_compiler_check_is_scoped_stream(int64_t handle) {
    Node *node = check_record(handle, HANDLE_NODE);
    return node->kind == N_NAME && node->symbol && node->symbol->stream_scoped;
}

bool h_compiler_check_function_stream_error(int64_t handle) {
    Function *function = check_record(handle, HANDLE_FUNCTION);
    Program *p = current_check()->program;
    return function->result->kind == T_RESULT && function->result->failure == p->io_error_type;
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
    Node *copy = allocate(sizeof(*copy));
    *copy = *node;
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
        Field *copy = allocate(sizeof(*copy)); *copy = *field; copy->next = NULL; copy->param_index = 0;
        if (seed_open_array(field->type)) {
            Node *argument = call->arguments[field->param_index];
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
    Function *copy = allocate(sizeof(*copy)); *copy = *base;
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
    if (type->kind != T_OPTION && type->kind != T_RESULT)
        error(p, node->a->span, "match requires an option or result");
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
    if (callee_is(target, "buffer.push") && node->arguments[1] &&
        node->arguments[1]->kind == N_INT) {
        errno = 0;
        char *end = NULL;
        intmax_t byte = strtoimax(node->arguments[1]->span.data, &end, 10);
        if (errno == ERANGE || end != node->arguments[1]->span.data + node->arguments[1]->span.len ||
            byte < 0 || byte > 255)
            error(p, node->arguments[1]->span, "buffer byte must be in 0..255");
    }
    target = seed_specialize(ctx, node, target);
    node->function = target;
    if (target->result_lifetime) {
        Node *arena = bound_argument(node, target->result_lifetime);
        node->arena = arena->arena;
        node->origin_depth = arena->origin_depth;
    }
    if (callee_is(target, "text.slice")) {
        node->arena = node->arguments[0]->arena;
        node->origin_depth = node->arguments[0]->origin_depth;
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
        Type *base = value(ctx, node->a);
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
        node->symbol = bind(&inner, node->span, &p->arena_type, false);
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
    bool tagged = type->kind == T_OPTION || type->kind == T_RESULT;
    if ((!tagged && type->kind != T_ARRAY && type->kind != T_STRUCT) || type->order > 0) return;
    if (type->order < 0) error(p, type->name, "recursive value type");
    if (depth > 256) error(p, type->name, "aggregate nesting exceeds 256 levels");
    type->order = -1;
    if (type->kind == T_ARRAY || tagged) {
        order_type(p, type->element, depth + 1);
        if (type->failure) order_type(p, type->failure, depth + 1);
    }
    else for (Field *field = type->fields; field; field = field->next) order_type(p, field->type, depth + 1);
    Type *payloads[] = {type->element, type->failure};
    for (unsigned i = 0; i < 2; i++) {
        Type *part = payloads[i];
        if (!part) continue;
        type->contains_text |= part->contains_text;
        type->contains_resource |= type_forbids_copy(part) || part->contains_resource;
    }
    for (Field *field = type->fields; field; field = field->next) {
        type->contains_text |= field->type->contains_text;
        type->contains_resource |= type_forbids_copy(field->type) || field->type->contains_resource;
    }
    type->order = ++p->order;
}

static void tuple_shape_text(Type *shape) {
    if (!shape || shape->kind != T_TUPLE) return;
    shape->contains_text = false;
    for (Field *part = shape->fields; part; part = part->next) {
        if (part->type->kind == T_TUPLE) tuple_shape_text(part->type);
        if (part->type->contains_text || part->type->kind == T_STRING)
            shape->contains_text = true;
    }
}

static void resolve_lifetimes(Program *p, Function *function) {
    if (type_is_scoped(function->result) && type_has_generic(function->result))
        error(p, function->name, "cannot return a scoped value");
    for (Field *field = function->params; field; field = field->next) {
        if (!field->lifetime_name.data) continue;
        for (Field *candidate = function->params; candidate; candidate = candidate->next)
            if (same(candidate->name, field->lifetime_name)) field->lifetime = candidate;
        if (!field->lifetime || field->lifetime->type->kind != T_ARENA)
            error(p, field->lifetime_name, "lifetime association must name an arena parameter");
        if (!type_is_scoped(field->type))
            error(p, field->name, "only arena-backed parameters may use an in clause");
    }
    if (!function->result_lifetime_name.data) {
        function->fresh_result = !p->internal && function->body &&
            function->result->kind == T_OWNED && !type_has_generic(function->result);
        if (type_is_scoped(function->result) && !function->result_lifetime && !function->fresh_result)
            error(p, function->name, "cannot return a scoped value");
        return;
    }
    for (Field *candidate = function->params; candidate; candidate = candidate->next)
        if (same(candidate->name, function->result_lifetime_name)) function->result_lifetime = candidate;
    if (!function->result_lifetime || function->result_lifetime->type->kind != T_ARENA)
        error(p, function->result_lifetime_name, "return lifetime must name an arena parameter");
    if (!type_is_scoped(function->result) && function->result->kind != T_STRING)
        error(p, function->name, "only arena-backed or temporary string return types may use an in clause");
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
    case N_UNARY: case N_FIELD:
        check_constant(ctx, node->a);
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
    Function *function;
    unsigned depth;
    bool first, changed, fallback, reporting;
    struct Pending *work;
    Program *program;
} StoragePlan;

static void plan_function_storage(Program *program, Function *function, unsigned depth);

static TextDemand argument_use(StoragePlan *plan, Function *callee, Node *arg, TextDemand result, TextDemand local) {
    Node *value = arg->kind == N_NAMED_ARG ? arg->a : arg;
    if (!value->type) return (TextDemand){TEXT_RETAINED, 0};
    if (!value->type->contains_text) return local;
    unsigned use;
    if (callee->native) use = native_text_use(callee->native);
    else {
        // Recursion and unusually deep call chains keep the safe lifetime.
        if (!callee->body || callee->planning_storage || plan->depth >= 32 || !arg->parameter)
            return (TextDemand){TEXT_RETAINED, 0};
        plan_function_storage(plan->program, callee, plan->depth + 1);
        Field *param = callee->params;
        while (param && param->param_index != arg->parameter->param_index) param = param->next;
        use = param ? param->text_use : TEXT_RETAINED;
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
typedef struct Flow {
    Origin *target;
    struct Flow *next;
} Flow;

typedef struct Pending {
    Origin *origin;
    Node *source;
    struct Pending *next;
} Pending;

static void add_source(Pending **work, Origin *origin, Node *source) {
    for (Producer *p = origin->sources; p; p = p->next)
        if (p->source == source) return;
    Producer *p = allocate(sizeof(*p));
    *p = (Producer){source, origin->sources};
    origin->sources = p;
    Pending *item = allocate(sizeof(*item));
    *item = (Pending){origin, source, *work};
    *work = item;
}

static void flows(Origin *from, Origin *to) {
    Flow *edge = allocate(sizeof(*edge));
    *edge = (Flow){to, from->uses};
    from->uses = edge;
}

static void bind_origin(Node *value, Symbol *symbol, unsigned depth) {
    if (!symbol || !type_is_scoped(symbol->type)) return;
    symbol->origin.binding = true;
    symbol->origin.loop_depth = depth;
    flows(&value->origin, &symbol->origin);
}

static bool automatic_source(Node *node) {
    return node->collection_form == COLLECTION_AUTOMATIC || node->collection_form == COLLECTION_FRESH_CALL;
}

static void collection_flow(Node *node, Pending **work, unsigned depth) {
    Node *a = node->a, *b = node->b;
    if (node->kind == N_BIND) {
        bind_origin(a, node->symbol, depth);
        return;
    }
    if (node->kind == N_ASSIGN && a->kind == N_NAME && type_is_scoped(a->type))
        flows(&b->origin, &a->symbol->origin);
    if (node->kind == N_MATCH_EXPR || node->kind == N_MATCH_STMT)
        for (Node *arm = b; arm; arm = arm->next) {
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (pattern->symbol) bind_origin(a, pattern->symbol, depth);
        }
    if (!node->type || !type_is_scoped(node->type)) return;
    Origin *out = &node->origin;
    switch (node->kind) {
    case N_CALL: {
        const char *name = node->function->native;
        if (name && !strcmp(name, "h_view_slice")) {
            flows(&a->origin, out);
            break;
        }
        if (name && (!strcmp(name, "h_arena_fill") || !strcmp(name, "h_buffer_new") ||
                          !strcmp(name, "h_buffer_with_capacity"))) {
            out->loop_depth = depth;
            if (node->collection_form != COLLECTION_AUTOMATIC) {
                node->collection_form = COLLECTION_EXPLICIT;
                node->placement = STORAGE_EXPLICIT;
            }
        } else if (node->collection_form == COLLECTION_FRESH_CALL) {
            out->loop_depth = depth;
        }
        // Include explicit result contracts so mixed joins cannot appear automatic.
        add_source(work, out, node);
        break;
    }
    case N_NAME:
        if (node->symbol && node->symbol->origin.binding) flows(&node->symbol->origin, out);
        else add_source(work, out, node); // Incoming handle.
        break;
    case N_IF_EXPR:
        flows(&node->c->origin, out);
        flows(&b->origin, out);
        break;
    case N_MATCH_EXPR:
        for (Node *arm = b; arm; arm = arm->next) {
            flows(&arm->a->origin, out);
        }
        break;
    case N_ASSIGN: case N_BLOCK:
        if (b && !node->stops) flows(&b->origin, out);
        break;
    case N_TRY: case N_TAG: case N_NAMED_ARG:
        if (node->kind == N_TAG && a && !type_is_scoped(a->type) && a->type->contains_text)
            add_source(work, out, node); // An alternate payload can carry lexical text.
        if (a) flows(&a->origin, out);
        break;
    default: add_source(work, out, node); break;
    }
}

static void propagate_sources(Pending *work) {
    while (work) {
        Pending *item = work;
        work = item->next;
        // Each binding constrains every reaching allocation, even after a move.
        if (item->origin->binding && automatic_source(item->source) &&
            item->origin->loop_depth < item->source->origin.loop_depth)
            item->source->origin.loop_depth = item->origin->loop_depth;
        for (Flow *edge = item->origin->uses; edge; edge = edge->next)
            add_source(&work, edge->target, item->source);
    }
}


// Use the same return edges as C emission, including fallback returns. A
// producer can feed several exits, but needs only one caller destination.
static void record_owned_return(Program *program, Function *function, Node *value) {
    if (!value || value->stops) return;
    if (!value->origin.sources)
        error(program, value->span, "cannot prove a fresh owned result");
    for (Producer *p = value->origin.sources; p; p = p->next) {
        Node *source = p->source;
        if (!automatic_source(source))
            error(program, value->span, "owned result must come from a fresh automatic allocation");
        if (source->placement == STORAGE_RESULT) continue;
        source->placement = STORAGE_RESULT;
        Producer *entry = allocate(sizeof(*entry));
        *entry = (Producer){source, function->return_sources};
        function->return_sources = entry;
    }
}

static void collect_owned_returns(Program *program, Function *function, Node *node) {
    if (!node) return;
    if (node->kind == N_RETURN) record_owned_return(program, function, node->a);
    if (node->kind == N_TRY && node->b) record_owned_return(program, function, node->b);
    for (Node *child = node->a; child; child = child->next) {
        collect_owned_returns(program, function, child);
        if (node->kind == N_BLOCK && child->stops) return;
    }
    for (Node *child = node->b; child; child = child->next)
        collect_owned_returns(program, function, child);
    collect_owned_returns(program, function, node->c);
    if (node == function->body) record_owned_return(program, function, node->b);
}

// A union of definitions alone can include an overwritten initializer.
// Check that a return can also be reached without completing an unproven
// call. The return value describes fallthrough. Early exits set *returned.
static bool fresh_path(Node *node, bool *returned) {
    if (!node) return true;
    for (Node *item = node->a; item; item = item->next)
        if (!fresh_path(item, returned)) return false;
    switch (node->kind) {
    case N_CALL:
        return !node->function->fresh_result || node->function->fresh_proven;
    case N_RETURN:
        *returned = true;
        return false;
    case N_BREAK: case N_CONTINUE:
        return false;
    case N_IF_EXPR: case N_IF_STMT: {
        bool yes = fresh_path(node->b, returned);
        return fresh_path(node->c, returned) || yes;
    }
    case N_MATCH_EXPR: case N_MATCH_STMT: {
        bool continues = false;
        for (Node *arm = node->b; arm; arm = arm->next)
            continues |= fresh_path(arm->a, returned);
        return continues;
    }
    case N_TRY:
        if (node->b && fresh_path(node->b, returned)) *returned = true;
        return true;
    case N_LOOP: case N_RANGE: case N_FOREACH:
        if (!fresh_path(node->b, returned)) return false;
        fresh_path(node->c, returned);
        return true; // The body may execute zero times.
    case N_BINARY:
        if (node->op == AND || node->op == OR) {
            fresh_path(node->b, returned);
            return true;
        }
        break;
    default: break;
    }
    return fresh_path(node->b, returned) && fresh_path(node->c, returned);
}

// Every edge has already been checked for admissible provenance. Require
// a path to a concrete constructor as well, even for mutual recursion.
static void prove_owned_results(Program *program) {
    bool changed;
    do {
        changed = false;
        for (Function *f = program->functions; f; f = f->next) {
            if (!f->fresh_result || f->fresh_proven || is_specialization_template(f)) continue;
            bool returned = false;
            if (!fresh_path(f->body, &returned) && !returned) continue;
            for (Producer *p = f->return_sources; p; p = p->next) {
                Node *source = p->source;
                if (source->collection_form == COLLECTION_AUTOMATIC || source->function->fresh_proven) {
                    f->fresh_proven = changed = true;
                    break;
                }
            }
        }
    } while (changed);
    for (Function *f = program->functions; f; f = f->next)
        if (f->fresh_result && !f->fresh_proven && !is_specialization_template(f))
            error(program, f->name, "owned result has no concrete fresh allocation");
}

static TextDemand join_text(TextDemand a, TextDemand b) {
    return (TextDemand){a.flags | b.flags, a.depth < b.depth ? a.depth : b.depth};
}

static void place_local(StoragePlan *plan, Node *node, unsigned depth, StorageLoop *loop) {
    if (depth) {
        while (loop->depth > depth) loop = loop->outer;
        node->placement = STORAGE_ITERATION;
        node->storage_iteration = loop->node;
        loop->node->needs_storage_arena = true;
    } else {
        node->placement = STORAGE_FUNCTION;
        plan->function->needs_storage_arena = true;
    }
}

static void demand_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop);

static void demand_tuple_targets(StoragePlan *plan, Node *pattern, Node *rhs, bool declare,
                                 TextDemand local, StorageLoop *loop) {
    Node *target = pattern->a, *source = rhs->a;
    for (; target && source; target = target->next, source = source->next) {
        if (target->kind == N_TUPLE) {
            demand_tuple_targets(plan, target, source, declare, local, loop);
            continue;
        }
        if (is(target->span, "_")) {
            demand_text(plan, source, local, loop);
        } else if (declare) {
            if (plan->first) target->symbol->text_use = local;
            demand_text(plan, source, target->symbol->text_use, loop);
        } else {
            TextDemand use = join_text(local, target->symbol->text_use);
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
    Node *target = pattern->a;
    Field *part = shape->fields;
    for (; target && part; target = target->next, part = part->next) {
        if (part->type->kind == T_TUPLE) {
            demand_tuple_call_targets(plan, target, part->type, declare, local, loop, combined);
            continue;
        }
        if (!part->type->contains_text) continue;
        TextDemand use = local;
        if (!is(target->span, "_")) {
            if (declare) {
                if (plan->first) target->symbol->text_use = local;
                use = target->symbol->text_use;
            } else {
                use = join_text(local, target->symbol->text_use);
                demand_text(plan, target, local, loop);
            }
        }
        *combined = join_text(*combined, use);
    }
}

static void demand_tuple_return(StoragePlan *plan, Node *group, TextDemand use, StorageLoop *loop) {
    for (Node *item = group->a; item; item = item->next) {
        if (item->kind == N_TUPLE) demand_tuple_return(plan, item, use, loop);
        else demand_text(plan, item, use, loop);
    }
}

static void place_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop, bool explicit_arena) {
    if (explicit_arena) node->placement = STORAGE_EXPLICIT;
    else if (use.flags == TEXT_TO_RESULT && !plan->fallback) node->placement = STORAGE_RESULT;
    else if (use.flags || plan->fallback) node->placement = STORAGE_PROCESS;
    else place_local(plan, node, use.depth, loop);
#ifdef HELIO_TEXT_REPORT
    if (plan->reporting) {
        const char *lifetime = node->placement == STORAGE_FUNCTION ? "function" :
            node->placement == STORAGE_ITERATION ? "iteration" :
            node->placement == STORAGE_RESULT ? "result" :
            node->placement == STORAGE_EXPLICIT ? "explicit" : "process";
        const char *reason = explicit_arena ? "lexical arena" :
            node->placement == STORAGE_RESULT ? "caller destination" :
            node->placement != STORAGE_PROCESS ? "local use" : plan->fallback ? "analysis limit" :
            (use.flags & TEXT_RETAINED) ? "retained or unknown" : "returned";
        fprintf(stderr, "%.*s:%d:%d %s text (%s)\n", (int)plan->function->name.len,
                plan->function->name.data, node->span.line, node->span.col, lifetime, reason);
    }
#endif
}

static bool produces_text(Node *call) {
    const char *name = call->function->native;
    return call->function->result_arena ||
        (name && (!strcmp(name, "h_buffer_string") || !strcmp(name, "h_read_file") ||
                  !strcmp(name, "h_read_line") || !strcmp(name, "h_file_read_line") ||
                  !strcmp(name, "h_read_file_result") || !strcmp(name, "h_write_file_result") ||
                  !strcmp(name, "h_stream_read_line_result") ||
                  !strcmp(name, "h_stream_write_result") ||
                  !strcmp(name, "h_stream_close_result")));
}

static bool automatic_owner(Node *owner) {
    if (!owner->origin.sources) return false;
    for (Producer *p = owner->origin.sources; p; p = p->next)
        if (!automatic_source(p->source)) return false;
    return true;
}

static Node *indexed_owner(Node *target) {
    while (target->kind == N_FIELD || target->kind == N_INDEX) {
        if (target->kind == N_INDEX && target->a->type->kind == T_OWNED)
            return target->a;
        target = target->a;
    }
    return NULL;
}

static void demand_text(StoragePlan *plan, Node *node, TextDemand use, StorageLoop *loop) {
    if (!node) return;
    if (plan->first) collection_flow(node, &plan->work, loop ? loop->depth : 0);
    if (node->deferred_escape) {
        if (plan->first) plan->changed = true;
        else {
            Producer *p = node->origin.sources;
            if (!p) error(plan->program, node->span, "scoped value would escape its arena");
            for (; p; p = p->next)
                if (!automatic_source(p->source))
                    error(plan->program, node->span, "scoped value would escape its arena");
        }
    }
    if (automatic_source(node)) {
        if (plan->first) plan->changed = true;
        else if (node->placement != STORAGE_RESULT) place_local(plan, node, plan->fallback ? 0 : node->origin.loop_depth, loop);
    }
#ifdef HELIO_TEXT_REPORT
    if (plan->reporting) {
        Span fn = plan->function->name;
        if (automatic_source(node))
            fprintf(stderr, "%.*s:%d:%d %s collection (omitted arena)\n",
                    (int)fn.len, fn.data, node->span.line, node->span.col,
                    node->placement == STORAGE_RESULT ? "result" : node->placement == STORAGE_ITERATION ? "iteration" : "function");
        if (node->collection_form == COLLECTION_EXPLICIT)
            fprintf(stderr, "%.*s:%d:%d explicit collection (arena argument)\n",
                    (int)fn.len, fn.data, node->span.line, node->span.col);
        if (node->kind == N_BIND) {
            for (Producer *p = node->symbol->origin.sources; p; p = p->next)
                fprintf(stderr, "%.*s:%d:%d binding %.*s (producer %d:%d)\n",
                        (int)fn.len, fn.data, node->span.line, node->span.col,
                        (int)node->symbol->name.len, node->symbol->name.data,
                        p->source->span.line, p->source->span.col);
        }
    }
#endif
    TextDemand local = {TEXT_LOCAL, loop ? loop->depth : 0};
    TextDemand returned = {plan->function->result_arena ? TEXT_TO_RESULT : TEXT_RETURNED, 0};
    Node *a = node->a, *b = node->b;
    if (node->type && node->type->contains_text &&
        ((node->kind == N_INDEX && a->type->kind != T_ARRAY) ||
         (node->kind == N_CALL && node->function->native && is(node->function->name, "array.pop")))) {
        node->copy_element = true;
        place_text(plan, node, use, loop, false);
        use = local;
    }
    // Constructors propagate the destination to their leaves. Stop at an
    // alias and copy its value before teardown, without changing the lifetime
    // demanded by other uses of the same source (including retaining stores).
    if (use.flags == TEXT_TO_RESULT && node->type && node->type->contains_text &&
        (node->kind == N_NAME || node->kind == N_FIELD || node->kind == N_INDEX ||
         node->kind == N_ASSIGN || node->kind == N_TRY ||
         (node->kind == N_CALL && !produces_text(node)))) {
        node->copy_result = true;
        use = local;
    }
    switch (node->kind) {
    case N_DESTRUCT:
        if (b->kind == N_TUPLE)
            demand_tuple_targets(plan, a, b, node->op != '=', local, loop);
        else if (b->type && b->type->kind == T_TUPLE) {
            TextDemand use = local;
            demand_tuple_call_targets(plan, a, b->type, node->op != '=', local, loop, &use);
            demand_text(plan, b, use, loop);
        } else demand_text(plan, b, local, loop);
        break;
    case N_TUPLE:
        for (Node *item = a; item; item = item->next) demand_text(plan, item, local, loop);
        break;
    case N_BLOCK:
        for (Node *item = a; item; item = item->next) demand_text(plan, item, local, loop);
        demand_text(plan, b, use, loop);
        break;
    case N_RETURN:
        if (a && a->kind == N_TUPLE) demand_tuple_return(plan, a, returned, loop);
        else demand_text(plan, a, returned, loop);
        break;
    case N_BIND:
        if (plan->first) node->symbol->text_use = local;
        demand_text(plan, a, node->symbol->text_use, loop);
        break;
    case N_NAME:
        if (node->symbol && node->symbol->type->contains_text) {
            TextDemand *old = &node->symbol->text_use;
            TextDemand merged = join_text(*old, use);
            if (old->flags != merged.flags || old->depth != merged.depth) {
                *old = merged;
                plan->changed = true;
            }
        }
        break;
    case N_ASSIGN: {
        Node *owner = indexed_owner(a);
        node->store_element = owner && b->type->contains_text && automatic_owner(owner);
        // A projected store may write through a caller-owned handle.
        if (plan->first && owner) plan->changed = true;
        if (a->kind == N_NAME) use = join_text(use, a->symbol->text_use);
        else if (!node->store_element && !(plan->first && owner)) use.flags |= TEXT_RETAINED;
        demand_text(plan, a, local, loop);
        if (node->op == ADD_EQ && node->type->kind == T_STRING) {
            // += allocates in the emitter and carries no temporary_text provenance.
            bool explicit_arena = false;
            for (Node *scope = node->parent; scope; scope = scope->parent)
                if (scope->kind == N_ARENA) explicit_arena = true;
            for (Field *p = plan->function->params; p; p = p->next)
                if (p->type->kind == T_ARENA) explicit_arena = true;
            place_text(plan, node, use, loop, explicit_arena);
            use = local; // concatenation copies both inputs
        }
        demand_text(plan, b, use, loop);
        break;
    }
    case N_IF_STMT: case N_IF_EXPR:
        demand_text(plan, a, local, loop);
        demand_text(plan, b, use, loop);
        demand_text(plan, node->c, use, loop);
        break;
    case N_MATCH_STMT: case N_MATCH_EXPR: {
        TextDemand subject = local;
        for (Node *arm = b; arm; arm = arm->next) {
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (plan->first && pattern->symbol) pattern->symbol->text_use = local;
            demand_text(plan, arm->a, use, loop);
            for (Node *pattern = arm; pattern; pattern = pattern_child_node(pattern))
                if (pattern->symbol) subject = join_text(subject, pattern->symbol->text_use);
        }
        demand_text(plan, a, subject, loop);
        break;
    }
    case N_TRY:
        // Propagation is an implicit return. A scoped error needs the same
        // explicit destination proof as an ordinary scoped return.
        if (!b && a->type->failure && type_is_scoped(a->type->failure)) {
            if (plan->first) plan->changed = true;
            else {
                Field *lifetime = plan->function->result_lifetime;
                Symbol *dst = lifetime ? lookup(plan->function->symbols, NULL, lifetime->name) : NULL;
                for (Producer *p = a->origin.sources; p; p = p->next) {
                    Node *source = p->source;
                    if (!dst || source->arena != dst->arena)
                        error(plan->program, node->span, "cannot propagate scoped storage from %d:%d outside its arena",
                              source->span.line, source->span.col);
                }
            }
        }
        if (!b && !plan->function->result_arena && a->type->failure && a->type->failure->contains_text)
            use.flags |= TEXT_RETURNED;
        demand_text(plan, a, use, loop);
        demand_text(plan, b, returned, loop);
        break;
    case N_FIELD: case N_INDEX:
        demand_text(plan, a, node->type->contains_text ? use : local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_ARRAY: case N_STRUCT: case N_INTERPOLATION:
        if (node->kind == N_INTERPOLATION) {
            place_text(plan, node, use, loop, node->arena != NULL);
            use = local;
        }
        for (Node *item = a; item; item = item->next) demand_text(plan, item, use, loop);
        break;
    case N_BINARY:
        if (node->op == '+' && node->type->kind == T_STRING)
            place_text(plan, node, use, loop, node->arena != NULL);
        demand_text(plan, a, local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_CALL: {
        Function *callee = node->function;
        bool push = callee->native && is(callee->name, "array.push");
        node->store_element = push && automatic_owner(a);
        // Wait for origin propagation before marking a pushed value retained.
        if (plan->first && push) plan->changed = true;
        if (node->collection_form == COLLECTION_AUTOMATIC || node->store_element ||
            (plan->first && push)) {
            for (Node *arg = a; arg; arg = arg->next) demand_text(plan, arg, local, loop);
            break;
        }
        if (produces_text(node)) place_text(plan, node, use, loop, false);
        for (Node *arg = a; arg; arg = arg->next)
            demand_text(plan, arg, argument_use(plan, callee, arg, use, local), loop);
        break;
    }
    case N_LOOP: case N_RANGE: case N_FOREACH: {
        StorageLoop inner = {node, local.depth + 1, loop};
        TextDemand iteration = {TEXT_LOCAL, inner.depth};
        node->needs_storage_arena = false;
        if (node->kind == N_RANGE) {
            demand_text(plan, a, local, loop);
            demand_text(plan, b, local, loop);
        } else if (node->kind == N_FOREACH) {
            if (plan->first && node->symbol) node->symbol->text_use = iteration;
            bool element_text = node->symbol && node->symbol->type->contains_text;
            if (element_text && a->type->kind != T_ARRAY) {
                node->copy_element = true;
                place_text(plan, node, node->symbol->text_use, &inner, false);
                demand_text(plan, a, local, loop);
            } else if (element_text) {
                TextDemand use = node->symbol->text_use;
                if (use.depth > local.depth) use.depth = local.depth;
                demand_text(plan, a, use, loop);
            } else demand_text(plan, a, local, loop);
        } else demand_text(plan, a, iteration, &inner);
        demand_text(plan, node->c, iteration, &inner);
        break;
    }
    case N_INIT: case N_TAG: case N_NAMED_ARG: case N_EXPR: case N_UNARY: case N_ARENA:
        demand_text(plan, a, use, loop);
        break;
    case N_STREAM:
        place_text(plan, node, use, loop, node->arena != NULL);
        demand_text(plan, a, local, loop);
        demand_text(plan, b, local, loop);
        break;
    case N_BREAK: case N_CONTINUE: case N_INT: case N_REAL: case N_STRING: case N_BOOL:
    case N_TEXT: case N_ARM: case N_PATTERN:
        break;
    }
}

static void plan_function_storage(Program *program, Function *function, unsigned depth) {
    if (function->storage_planned) return;
    function->planning_storage = true;
    StoragePlan plan = {.program = program, .function = function, .depth = depth};
    // Revisit reads across branches, reassignments and loop back edges.
    // Bound compile time on long alias chains by retaining unresolved text.
    TextDemand result = {function->result->contains_text ? TEXT_RETURNED : TEXT_LOCAL, 0};
    if (function->result_arena) result.flags = TEXT_TO_RESULT;
    for (unsigned pass = 0; ; pass++) {
        plan.first = pass == 0;
        plan.fallback = pass == 64;
        plan.changed = function->needs_storage_arena = false;
        demand_text(&plan, function->body, result, NULL);
        if (plan.first) {
            propagate_sources(plan.work);
            if (function->fresh_result) collect_owned_returns(program, function, function->body);
        }
        if (!plan.changed || plan.fallback) break;
    }
#ifdef HELIO_TEXT_REPORT
    plan.first = false;
    plan.reporting = true;
    demand_text(&plan, function->body, result, NULL);
#endif
    for (Field *field = function->params; field; field = field->next) {
        if (!field->type->contains_text) continue;
        Symbol *param = lookup(function->symbols, NULL, field->name);
        field->text_use = plan.fallback || !param ? TEXT_RETAINED : param->text_use.flags;
    }
    function->planning_storage = false;
    function->storage_planned = true;
}

void check(Program *p) {
    p->entry = find_function(p, (Span){.data = "main", .len = 4});
    if (!p->entry) error(p, whole(p), "missing main function");
#ifdef HELIO_HOSTED
    Check ctx = {.program = p};
    Check *outer = active_check;
    active_check = &ctx;
    h_f_check_entry(host_handle(check_handles(), p->entry, HANDLE_FUNCTION));
#else
    if (p->entry->params || (p->entry->result->kind != T_INT && p->entry->result->kind != T_VOID))
        error(p, p->entry->name, "main must take no parameters and return int or void");
#endif

    for (Type *type = p->types; type; type = type->next)
        if (!type->declared) error(p, type->name, "undefined type '%.*s'", (int)type->name.len, type->name.data);

    for (Type *type = p->types; type; type = type->next)
        for (Field *field = type->fields; field; field = field->next)
            reject_bare_generic_struct(p, field->type, field->name, 0);
    for (Function *function = p->functions; function; function = function->next) {
        reject_bare_generic_struct(p, function->result, function->name, 0);
        for (Field *field = function->params; field; field = field->next)
            reject_bare_generic_struct(p, field->type, field->name, 0);
        reject_bare_generic_annotations(p, function->body);
    }

    resolve_owner_fields(p);
    // Validate defaults once in an empty scope before any body can use them.
    for (Function *function = p->functions; function; function = function->next) {
        if (is(function->name, "main") && function->module && function->module != module_for_source(p, &p->input))
            error(p, function->name, "imported modules may not define main");
        resolve_lifetimes(p, function);
        for (Field *field = function->params; field; field = field->next)
            field->param_index = function->param_count++;
        if (!function->body) continue;
#ifdef HELIO_HOSTED
        h_f_check_defaults(host_handle(check_handles(), function, HANDLE_FUNCTION));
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
    for (Function *function = p->functions; function; function = function->next) {
        if (!function->body) continue;
        if (is_specialization_template(function)) continue;
        link_parents(function->body, NULL);
#ifdef HELIO_HOSTED
        h_f_check_function(host_handle(check_handles(), function, HANDLE_FUNCTION));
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
    primitive(p, T_STRING)->contains_text = true;
    for (Type *type = p->types; type; type = type->next) order_type(p, type, 0);
    for (Function *function = p->functions; function; function = function->next)
        tuple_shape_text(function->result);
    // Reading a text element would copy a pointer that could outlive the owner.
    for (Type *type = p->types; type; type = type->next) {
        if (!type->owner_field) continue;
        for (Field *field = type->fields; field; field = field->next)
            if (field->lifetime && field->type->element && field->type->element->contains_text)
                error(p, field->name, "arena-backed field elements cannot contain strings");
    }
    // Fix the ABI for the entire call graph before visiting recursive calls.
    // The compiler bundle is called directly by C through the existing ABI.
    for (Function *f = p->functions; f; f = f->next) {
        if (p->internal || !f->body || f->native || f == p->entry || f->result_lifetime ||
            is_specialization_template(f)) continue;
        f->result_arena = f->result->contains_text && !type_forbids_copy(f->result) &&
                          !f->result->contains_resource;
    }
    for (Function *function = p->functions; function; function = function->next)
        if (function->body && !is_specialization_template(function)) plan_function_storage(p, function, 0);
    prove_owned_results(p);
#ifdef HELIO_HOSTED
    active_check = outer;
#endif
}

void h_compiler_reset_checker(void) {
#ifdef HELIO_HOSTED
    active_check = NULL;
#endif
}
