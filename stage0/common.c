#include "helio_rt.h"
#include "helio.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>

HelioErrorTrap *h_active_error_trap;

// BEGIN MODEL ACCESSORS
#ifndef HELIO_HOSTED
// Seed record accessors dispatch through the leading record tag.
int64_t record_get_kind(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->kind);
    case 1: return (((Type *)record)->kind);
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_kind(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->kind) = (NodeKind)value; return;
    case 1: (((Type *)record)->kind) = (TypeKind)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

Span record_get_span(const void *record) {
    if (!record) return (Span){0};
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->span);
    case 5: return ((SpanRecord *)record)->span;
    default: h_fail("internal error: invalid record field access"); return (Span){0};
    }
}

void record_set_span(void *record, Span value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->span) = value; return;
    case 5: ((SpanRecord *)record)->span = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_a(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->a);
}

void record_set_a(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->a) = (void *)value;
}

void * record_get_b(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->b);
}

void record_set_b(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->b) = (void *)value;
}

void * record_get_c(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->c);
}

void record_set_c(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->c) = (void *)value;
}

void * record_get_next(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->next);
    case 1: return (((Type *)record)->next);
    case 2: return (((Field *)record)->next);
    case 3: return (((Function *)record)->next);
    case 4: return (((Symbol *)record)->next);
    case 7: return (((Module *)record)->next);
    case 8: return (((Import *)record)->next);
    case 10: return (((Producer *)record)->next);
    case 11: return (((Flow *)record)->next);
    case 12: return (((Argument *)record)->next);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_next(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->next) = (void *)value; return;
    case 1: (((Type *)record)->next) = (void *)value; return;
    case 2: (((Field *)record)->next) = (void *)value; return;
    case 3: (((Function *)record)->next) = (void *)value; return;
    case 4: (((Symbol *)record)->next) = (void *)value; return;
    case 7: (((Module *)record)->next) = (void *)value; return;
    case 8: (((Import *)record)->next) = (void *)value; return;
    case 10: (((Producer *)record)->next) = (void *)value; return;
    case 11: (((Flow *)record)->next) = (void *)value; return;
    case 12: (((Argument *)record)->next) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_parent(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->parent);
}

void record_set_parent(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->parent) = (void *)value;
}

void * record_get_type(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->type);
    case 2: return (((Field *)record)->type);
    case 4: return (((Symbol *)record)->type);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_type(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->type) = (void *)value; return;
    case 2: (((Field *)record)->type) = (void *)value; return;
    case 4: (((Symbol *)record)->type) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_annotation(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->annotation);
}

void record_set_annotation(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->annotation) = (void *)value;
}

Type *record_array_get_generic_arguments(const void *record, int64_t index) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->generic_arguments[index]);
    case 3: return (((Function *)record)->generic_arguments[index]);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_array_set_generic_arguments(void *record, int64_t index, Type *value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->generic_arguments[index]) = value; return;
    case 3: (((Function *)record)->generic_arguments[index]) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_symbol(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->symbol);
}

void record_set_symbol(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->symbol) = (void *)value;
}

void * record_get_function(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->function);
}

void record_set_function(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->function) = (void *)value;
}

void * record_get_arguments(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->arguments);
}

void record_set_arguments(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->arguments) = (void *)value;
}

void * record_get_parameter(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->parameter);
}

void record_set_parameter(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->parameter) = (void *)value;
}

Span record_get_name(const void *record) {
    if (!record) return (Span){0};
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->name);
    case 1: return (((Type *)record)->name);
    case 2: return (((Field *)record)->name);
    case 3: return (((Function *)record)->name);
    case 4: return (((Symbol *)record)->name);
    default: h_fail("internal error: invalid record field access"); return (Span){0};
    }
}

void record_set_name(void *record, Span value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->name) = value; return;
    case 1: (((Type *)record)->name) = value; return;
    case 2: (((Field *)record)->name) = value; return;
    case 3: (((Function *)record)->name) = value; return;
    case 4: (((Symbol *)record)->name) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

int64_t record_get_op(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->op);
}

void record_set_op(void *record, int64_t value) {
    if (!record) return;
    (((Node *)record)->op) = value;
}

int64_t record_get_origin_depth(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->origin_depth);
    case 4: return (((Symbol *)record)->origin_depth);
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_origin_depth(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->origin_depth) = value; return;
    case 4: (((Symbol *)record)->origin_depth) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_arena(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return (((Node *)record)->arena);
    case 4: return (((Symbol *)record)->arena);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_arena(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->arena) = (void *)value; return;
    case 4: (((Symbol *)record)->arena) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

int64_t record_get_collection_form(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->collection_form);
}

void record_set_collection_form(void *record, int64_t value) {
    if (!record) return;
    (((Node *)record)->collection_form) = value;
}

int64_t record_get_placement(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->placement);
}

void record_set_placement(void *record, int64_t value) {
    if (!record) return;
    (((Node *)record)->placement) = value;
}

void * record_get_storage_iteration(const void *record) {
    if (!record) return NULL;
    return (((Node *)record)->storage_iteration);
}

void record_set_storage_iteration(void *record, const void * value) {
    if (!record) return;
    (((Node *)record)->storage_iteration) = (void *)value;
}

bool record_get_copy_element(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->copy_element);
}

void record_set_copy_element(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->copy_element) = value;
}

bool record_get_store_element(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->store_element);
}

void record_set_store_element(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->store_element) = value;
}

bool record_get_needs_storage_arena(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return ((Node *)record)->needs_storage_arena ? true : false;
    case 3: return ((Function *)record)->needs_storage_arena ? true : false;
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_needs_storage_arena(void *record, bool value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->needs_storage_arena) = value; return;
    case 3: (((Function *)record)->needs_storage_arena) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

bool record_get_copy_result(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->copy_result);
}

void record_set_copy_result(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->copy_result) = value;
}

bool record_get_deferred_escape(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->deferred_escape);
}

void record_set_deferred_escape(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->deferred_escape) = value;
}

bool record_get_mutable(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: return ((Node *)record)->mutable ? true : false;
    case 4: return ((Symbol *)record)->mutable ? true : false;
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_mutable(void *record, bool value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: (((Node *)record)->mutable) = value; return;
    case 4: (((Symbol *)record)->mutable) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

bool record_get_stops(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->stops);
}

void record_set_stops(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->stops) = value;
}

bool record_get_parsing_receiver(const void *record) {
    if (!record) return 0;
    return (((Node *)record)->parsing_receiver);
}

void record_set_parsing_receiver(void *record, bool value) {
    if (!record) return;
    (((Node *)record)->parsing_receiver) = value;
}

int64_t record_get_id(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return (((Type *)record)->id);
    case 4: return (((Symbol *)record)->id);
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_id(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->id) = value; return;
    case 4: (((Symbol *)record)->id) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_element(const void *record) {
    if (!record) return NULL;
    return (((Type *)record)->element);
}

void record_set_element(void *record, const void * value) {
    if (!record) return;
    (((Type *)record)->element) = (void *)value;
}

void * record_get_failure(const void *record) {
    if (!record) return NULL;
    return (((Type *)record)->failure);
}

void record_set_failure(void *record, const void * value) {
    if (!record) return;
    (((Type *)record)->failure) = (void *)value;
}

int64_t record_get_length(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->length);
}

void record_set_length(void *record, int64_t value) {
    if (!record) return;
    (((Type *)record)->length) = value;
}

void * record_get_fields(const void *record) {
    if (!record) return NULL;
    return (((Type *)record)->fields);
}

void record_set_fields(void *record, const void * value) {
    if (!record) return;
    (((Type *)record)->fields) = (void *)value;
}

void * record_get_owner_field(const void *record) {
    if (!record) return NULL;
    return (((Type *)record)->owner_field);
}

void record_set_owner_field(void *record, const void * value) {
    if (!record) return;
    (((Type *)record)->owner_field) = (void *)value;
}

void * record_get_generic_params(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return (((Type *)record)->generic_params);
    case 3: return (((Function *)record)->generic_params);
    case 13: return (((Program *)record)->generic_params);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_generic_params(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->generic_params) = (void *)value; return;
    case 3: (((Function *)record)->generic_params) = (void *)value; return;
    case 13: (((Program *)record)->generic_params) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_template(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return (((Type *)record)->template);
    case 3: return (((Function *)record)->template);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_template(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->template) = (void *)value; return;
    case 3: (((Function *)record)->template) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_default_type(const void *record) {
    if (!record) return NULL;
    return (((Type *)record)->default_type);
}

void record_set_default_type(void *record, const void * value) {
    if (!record) return;
    (((Type *)record)->default_type) = (void *)value;
}

Type *record_array_get_type_args(const void *record, int64_t index) {
    if (!record) return NULL;
    (void)index;
    return (((Type *)record)->type_args[index]);
}

void record_array_set_type_args(void *record, int64_t index, Type *value) {
    if (!record) return;
    (void)index; (((Type *)record)->type_args[index]) = value;
}

int64_t record_get_type_arg_count(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->type_arg_count);
}

void record_set_type_arg_count(void *record, int64_t value) {
    if (!record) return;
    (((Type *)record)->type_arg_count) = value;
}

int64_t record_get_order(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return (((Type *)record)->order);
    case 13: return (((Program *)record)->order);
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_order(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->order) = value; return;
    case 13: (((Program *)record)->order) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

bool record_get_declared(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->declared);
}

void record_set_declared(void *record, bool value) {
    if (!record) return;
    (((Type *)record)->declared) = value;
}

bool record_get_scoped_payload(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->scoped_payload);
}

void record_set_scoped_payload(void *record, bool value) {
    if (!record) return;
    (((Type *)record)->scoped_payload) = value;
}

bool record_get_owned_payload(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->owned_payload);
}

void record_set_owned_payload(void *record, bool value) {
    if (!record) return;
    (((Type *)record)->owned_payload) = value;
}

bool record_get_contains_text(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->contains_text);
}

void record_set_contains_text(void *record, bool value) {
    if (!record) return;
    (((Type *)record)->contains_text) = value;
}

bool record_get_contains_resource(const void *record) {
    if (!record) return 0;
    return (((Type *)record)->contains_resource);
}

void record_set_contains_resource(void *record, bool value) {
    if (!record) return;
    (((Type *)record)->contains_resource) = value;
}

bool record_get_public(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return ((Type *)record)->public ? true : false;
    case 3: return ((Function *)record)->public ? true : false;
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_public(void *record, bool value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->public) = value; return;
    case 3: (((Function *)record)->public) = value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_module(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: return (((Type *)record)->module);
    case 3: return (((Function *)record)->module);
    case 8: return (((Import *)record)->module);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_module(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 1: (((Type *)record)->module) = (void *)value; return;
    case 3: (((Function *)record)->module) = (void *)value; return;
    case 8: (((Import *)record)->module) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

int64_t record_get_text_flags(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 2: return ((Field *)record)->text_use;
    case 4: return ((Symbol *)record)->text_use.flags;
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_text_flags(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 2: ((Field *)record)->text_use = (unsigned)value; return;
    case 4: ((Symbol *)record)->text_use.flags = (unsigned)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

int64_t record_get_text_depth(const void *record) {
    if (!record) return 0;
    switch (((RecHeader *)record)->rec_tag) {
    case 2: return 0;
    case 4: return ((Symbol *)record)->text_use.depth;
    default: h_fail("internal error: invalid record field access"); return 0;
    }
}

void record_set_text_depth(void *record, int64_t value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 2: (void)value; return;
    case 4: ((Symbol *)record)->text_use.depth = (unsigned)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_default_value(const void *record) {
    if (!record) return NULL;
    return (((Field *)record)->default_value);
}

void record_set_default_value(void *record, const void * value) {
    if (!record) return;
    (((Field *)record)->default_value) = (void *)value;
}

int64_t record_get_param_index(const void *record) {
    if (!record) return 0;
    return (((Field *)record)->param_index);
}

void record_set_param_index(void *record, int64_t value) {
    if (!record) return;
    (((Field *)record)->param_index) = value;
}

Span record_get_lifetime_name(const void *record) {
    if (!record) return (Span){0};
    return (((Field *)record)->lifetime_name);
}

void record_set_lifetime_name(void *record, Span value) {
    if (!record) return;
    (((Field *)record)->lifetime_name) = value;
}

void * record_get_lifetime(const void *record) {
    if (!record) return NULL;
    return (((Field *)record)->lifetime);
}

void record_set_lifetime(void *record, const void * value) {
    if (!record) return;
    (((Field *)record)->lifetime) = (void *)value;
}

bool record_get_result_arena(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->result_arena);
}

void record_set_result_arena(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->result_arena) = value;
}

bool record_get_fresh_result(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->fresh_result);
}

void record_set_fresh_result(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->fresh_result) = value;
}

bool record_get_fresh_proven(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->fresh_proven);
}

void record_set_fresh_proven(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->fresh_proven) = value;
}

void * record_get_return_sources(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->return_sources);
}

void record_set_return_sources(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->return_sources) = (void *)value;
}

bool record_get_planning_storage(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->planning_storage);
}

void record_set_planning_storage(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->planning_storage) = value;
}

bool record_get_storage_planned(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->storage_planned);
}

void record_set_storage_planned(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->storage_planned) = value;
}

void * record_get_result(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->result);
}

void record_set_result(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->result) = (void *)value;
}

void * record_get_params(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->params);
}

void record_set_params(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->params) = (void *)value;
}

int64_t record_get_param_count(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->param_count);
}

void record_set_param_count(void *record, int64_t value) {
    if (!record) return;
    (((Function *)record)->param_count) = value;
}

void * record_get_symbols(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->symbols);
}

void record_set_symbols(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->symbols) = (void *)value;
}

void * record_get_body(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->body);
}

void record_set_body(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->body) = (void *)value;
}

char * record_get_native(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->native);
}

void record_set_native(void *record, const char * value) {
    if (!record) return;
    (((Function *)record)->native) = (char *)value;
}

char * record_get_public_name(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->public_name);
}

void record_set_public_name(void *record, const char * value) {
    if (!record) return;
    (((Function *)record)->public_name) = (char *)value;
}

char * record_get_builtin_module(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->builtin_module);
}

void record_set_builtin_module(void *record, const char * value) {
    if (!record) return;
    (((Function *)record)->builtin_module) = (char *)value;
}

bool record_get_math_private(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->math_private);
}

void record_set_math_private(void *record, bool value) {
    if (!record) return;
    (((Function *)record)->math_private) = value;
}

int64_t record_get_effect_uses(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->effect_uses);
}

void record_set_effect_uses(void *record, int64_t value) {
    if (!record) return;
    (((Function *)record)->effect_uses) = value;
}

int64_t record_get_effect_provides(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->effect_provides);
}

void record_set_effect_provides(void *record, int64_t value) {
    if (!record) return;
    (((Function *)record)->effect_provides) = value;
}

Span record_get_result_lifetime_name(const void *record) {
    if (!record) return (Span){0};
    return (((Function *)record)->result_lifetime_name);
}

void record_set_result_lifetime_name(void *record, Span value) {
    if (!record) return;
    (((Function *)record)->result_lifetime_name) = value;
}

void * record_get_result_lifetime(const void *record) {
    if (!record) return NULL;
    return (((Function *)record)->result_lifetime);
}

void record_set_result_lifetime(void *record, const void * value) {
    if (!record) return;
    (((Function *)record)->result_lifetime) = (void *)value;
}

int64_t record_get_specialization_id(const void *record) {
    if (!record) return 0;
    return (((Function *)record)->specialization_id);
}

void record_set_specialization_id(void *record, int64_t value) {
    if (!record) return;
    (((Function *)record)->specialization_id) = value;
}

int64_t record_get_scope_depth(const void *record) {
    if (!record) return 0;
    return (((Symbol *)record)->scope_depth);
}

void record_set_scope_depth(void *record, int64_t value) {
    if (!record) return;
    (((Symbol *)record)->scope_depth) = value;
}

bool record_get_moved(const void *record) {
    if (!record) return 0;
    return (((Symbol *)record)->moved);
}

void record_set_moved(void *record, bool value) {
    if (!record) return;
    (((Symbol *)record)->moved) = value;
}

bool record_get_stream_scoped(const void *record) {
    if (!record) return 0;
    return (((Symbol *)record)->stream_scoped);
}

void record_set_stream_scoped(void *record, bool value) {
    if (!record) return;
    (((Symbol *)record)->stream_scoped) = value;
}

int64_t record_get_borrow_count(const void *record) {
    if (!record) return 0;
    return (((Symbol *)record)->borrow_count);
}

void record_set_borrow_count(void *record, int64_t value) {
    if (!record) return;
    (((Symbol *)record)->borrow_count) = value;
}

void * record_get_borrow_source(const void *record) {
    if (!record) return NULL;
    return (((Symbol *)record)->borrow_source);
}

void record_set_borrow_source(void *record, const void * value) {
    if (!record) return;
    (((Symbol *)record)->borrow_source) = (void *)value;
}

void * record_get_sources(const void *record) {
    if (!record) return NULL;
    return ((Origin *)record)->sources;
}

void record_set_sources(void *record, const void * value) {
    if (!record) return;
    ((Origin *)record)->sources = (void *)value;
}

void * record_get_uses(const void *record) {
    if (!record) return NULL;
    return ((Origin *)record)->uses;
}

void record_set_uses(void *record, const void * value) {
    if (!record) return;
    ((Origin *)record)->uses = (void *)value;
}

int64_t record_get_loop_depth(const void *record) {
    if (!record) return 0;
    return ((Origin *)record)->loop_depth;
}

void record_set_loop_depth(void *record, int64_t value) {
    if (!record) return;
    ((Origin *)record)->loop_depth = value;
}

bool record_get_binding(const void *record) {
    if (!record) return 0;
    return ((Origin *)record)->binding ? true : false;
}

void record_set_binding(void *record, bool value) {
    if (!record) return;
    ((Origin *)record)->binding = value;
}

void * record_get_source(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 7: return (((Module *)record)->source);
    case 10: return (((Producer *)record)->source);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_source(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 7: (((Module *)record)->source) = (void *)value; return;
    case 10: (((Producer *)record)->source) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_target(const void *record) {
    if (!record) return NULL;
    return (((Flow *)record)->target);
}

void record_set_target(void *record, const void * value) {
    if (!record) return;
    (((Flow *)record)->target) = (void *)value;
}

int64_t record_get_arg_index(const void *record) {
    if (!record) return 0;
    return (((Argument *)record)->arg_index);
}

void record_set_arg_index(void *record, int64_t value) {
    if (!record) return;
    (((Argument *)record)->arg_index) = value;
}

void * record_get_arg_value(const void *record) {
    if (!record) return NULL;
    return (((Argument *)record)->arg_value);
}

void record_set_arg_value(void *record, const void * value) {
    if (!record) return;
    (((Argument *)record)->arg_value) = (void *)value;
}

char * record_get_path(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 6: return (((Source *)record)->path);
    case 7: return (((Module *)record)->path);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_path(void *record, const char * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 6: (((Source *)record)->path) = (char *)value; return;
    case 7: (((Module *)record)->path) = (char *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

char * record_get_alias(const void *record) {
    if (!record) return NULL;
    return (((Module *)record)->alias);
}

void record_set_alias(void *record, const char * value) {
    if (!record) return;
    (((Module *)record)->alias) = (char *)value;
}

bool record_get_trusted_library(const void *record) {
    if (!record) return 0;
    return (((Module *)record)->trusted_library);
}

void record_set_trusted_library(void *record, bool value) {
    if (!record) return;
    (((Module *)record)->trusted_library) = value;
}

int64_t record_get_state(const void *record) {
    if (!record) return 0;
    return (((Module *)record)->state);
}

void record_set_state(void *record, int64_t value) {
    if (!record) return;
    (((Module *)record)->state) = value;
}

void * record_get_imports(const void *record) {
    if (!record) return NULL;
    switch (((RecHeader *)record)->rec_tag) {
    case 7: return (((Module *)record)->imports);
    case 13: return (((Program *)record)->imports);
    default: h_fail("internal error: invalid record field access"); return NULL;
    }
}

void record_set_imports(void *record, const void * value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 7: (((Module *)record)->imports) = (void *)value; return;
    case 13: (((Program *)record)->imports) = (void *)value; return;
    default: h_fail("internal error: invalid record field write"); return;
    }
}

void * record_get_owner(const void *record) {
    if (!record) return NULL;
    return (((Import *)record)->owner);
}

void record_set_owner(void *record, const void * value) {
    if (!record) return;
    (((Import *)record)->owner) = (void *)value;
}

Span record_get_import_path(const void *record) {
    if (!record) return (Span){0};
    return (((Import *)record)->path);
}

void record_set_import_path(void *record, Span value) {
    if (!record) return;
    (((Import *)record)->path) = value;
}

HString record_get_text(const void *record) {
    if (!record) return (HString){0,0};
    return (((Source *)record)->text);
}

void record_set_text(void *record, HString value) {
    if (!record) return;
    (((Source *)record)->text) = value;
}

void * record_get_input(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->input);
}

void record_set_input(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->input) = (void *)value;
}

void * record_get_math(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->math);
}

void record_set_math(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->math) = (void *)value;
}

void * record_get_modules(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->modules);
}

void record_set_modules(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->modules) = (void *)value;
}

void * record_get_types(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->types);
}

void record_set_types(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->types) = (void *)value;
}

void * record_get_functions(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->functions);
}

void record_set_functions(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->functions) = (void *)value;
}

void * record_get_entry(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->entry);
}

void record_set_entry(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->entry) = (void *)value;
}

Type *record_array_get_primitives(const void *record, int64_t index) {
    if (!record) return NULL;
    (void)index;
    return (((Program *)record)->primitives[index]);
}

void record_array_set_primitives(void *record, int64_t index, Type *value) {
    if (!record) return;
    (void)index; (((Program *)record)->primitives[index]) = value;
}

void * record_get_arena_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->arena_type);
}

void record_set_arena_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->arena_type) = (void *)value;
}

void * record_get_owner_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->owner_type);
}

void record_set_owner_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->owner_type) = (void *)value;
}

void * record_get_buffer_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->buffer_type);
}

void record_set_buffer_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->buffer_type) = (void *)value;
}

void * record_get_io_error_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->io_error_type);
}

void record_set_io_error_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->io_error_type) = (void *)value;
}

void * record_get_file_metadata_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->file_metadata_type);
}

void record_set_file_metadata_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->file_metadata_type) = (void *)value;
}

void * record_get_process_error_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->process_error_type);
}

void record_set_process_error_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->process_error_type) = (void *)value;
}

void * record_get_process_status_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->process_status_type);
}

void record_set_process_status_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->process_status_type) = (void *)value;
}

void * record_get_stream_type(const void *record) {
    if (!record) return NULL;
    return (((Program *)record)->stream_type);
}

void record_set_stream_type(void *record, const void * value) {
    if (!record) return;
    (((Program *)record)->stream_type) = (void *)value;
}

int64_t record_get_type_id(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->type_id);
}

void record_set_type_id(void *record, int64_t value) {
    if (!record) return;
    (((Program *)record)->type_id) = value;
}

int64_t record_get_symbol_id(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->symbol_id);
}

void record_set_symbol_id(void *record, int64_t value) {
    if (!record) return;
    (((Program *)record)->symbol_id) = value;
}

int64_t record_get_temp_id(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->temp_id);
}

void record_set_temp_id(void *record, int64_t value) {
    if (!record) return;
    (((Program *)record)->temp_id) = value;
}

bool record_get_internal(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->internal);
}

void record_set_internal(void *record, bool value) {
    if (!record) return;
    (((Program *)record)->internal) = value;
}

bool record_get_native_decl(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->native_decl);
}

void record_set_native_decl(void *record, bool value) {
    if (!record) return;
    (((Program *)record)->native_decl) = value;
}

Span record_get_math_import(const void *record) {
    if (!record) return (Span){0};
    return (((Program *)record)->math_import);
}

void record_set_math_import(void *record, Span value) {
    if (!record) return;
    (((Program *)record)->math_import) = value;
}

int64_t record_get_depth(const void *record) {
    if (!record) return 0;
    return (((Program *)record)->depth);
}

void record_set_depth(void *record, int64_t value) {
    if (!record) return;
    (((Program *)record)->depth) = value;
}

Origin *record_get_origin(const void *record) {
    if (!record) return NULL;
    switch (((const RecHeader *)record)->rec_tag) {
    case 0: return (Origin *)&((Node *)record)->origin;
    case 4: return (Origin *)&((Symbol *)record)->origin;
    default: h_fail("internal error: invalid origin owner"); return NULL;
    }
}
void record_set_origin(void *record, const void *value) {
    if (!record) return;
    switch (((RecHeader *)record)->rec_tag) {
    case 0: ((Node *)record)->origin = *(const Origin *)value; return;
    case 4: ((Symbol *)record)->origin = *(const Origin *)value; return;
    default: h_fail("internal error: invalid origin owner"); return;
    }
}
#else
static HView active_graph;
static HView active_strings;
static HView active_handles;
static HArena *active_graph_arena;
static uint32_t next_record_generation;

#define REC_TOK(record) ((int64_t)(intptr_t)(record))
#define REC_PTR(token) ((void *)(intptr_t)(token))

static int64_t record_read_span_int(int64_t token, int64_t field, int64_t component) {
    return h_f_model_span_get_int(active_graph, active_handles, token, field, component);
}

static HString record_hstring_field(const void *record, int64_t field) {
    HString empty = {NULL, 0};
    if (!record || !active_strings.data || active_strings.stride != sizeof(HString)) return empty;
    int64_t index = h_f_model_field_string_index(active_graph, active_handles, REC_TOK(record), field);
    if (index <= 0 || (size_t)index > active_strings.len) return empty;
    return ((const HString *)active_strings.data)[index - 1];
}

static Span record_read_span(const void *record, int64_t field) {
    Span span = {0};
    if (!record) return span;
    int64_t token = REC_TOK(record);
    HString data = record_hstring_field(record, field);
    span.source = (const Source *)REC_PTR(record_read_span_int(token, field, 1));
    span.line = (int)record_read_span_int(token, field, 4);
    span.col = (int)record_read_span_int(token, field, 5);
    bool unset = data.len == 0 && !span.source && !span.line && !span.col;
    span.data = unset ? NULL : data.data;
    span.len = data.len;
    return span;
}

static void record_grow_strings(void) {
    HView grown = h_f_model_strings_grow(active_graph_arena, active_strings);
    if (!grown.data) h_fail("internal error: missing compiler model string table");
    active_strings = grown;
}

static void record_store_string(void *record, int64_t field, HString value) {
    if (!record) return;
    for (;;) {
        if (!h_f_model_strings_room(active_graph, active_strings)) {
            record_grow_strings();
            continue;
        }
        if (h_f_model_field_string_set(active_graph, active_handles, active_strings,
                                      REC_TOK(record), field, value)) return;
        h_fail("internal error: cannot store compiler model string");
    }
}

static int64_t record_span_start(const Source *source, Span value) {
    if (!source || value.line < 1 || value.col < 1) return 0;
    HString text = record_hstring_field(source, MF_TEXT);
    const char *base = text.data ? text.data : "";
    size_t at = 0;
    int line = 1;
    while (line < value.line && at < text.len) {
        if (base[at++] == '\n') line++;
    }
    if (line != value.line) return 0;
    size_t column = (size_t)(value.col - 1);
    if (column > text.len - at) return 0;
    size_t offset = at + column;
    if (value.len > text.len - offset) return 0;
    if (value.len && (!value.data || memcmp(base + offset, value.data, value.len) != 0)) return 0;
    if (offset > (uint64_t)INT64_MAX) return 0;
    return (int64_t)offset;
}

static void record_store_span(void *record, int64_t field, Span value) {
    if (!record) return;
    int64_t token = REC_TOK(record);
    int64_t source = (int64_t)(intptr_t)value.source;
    int64_t start = record_span_start(value.source, value);
    if (!h_f_model_span_set(active_graph, active_handles, token, field, source, start,
                           (int64_t)value.len, value.line, value.col))
        h_fail("internal error: cannot store compiler model span");
    HString data = value.data ? h_string(value.data, value.len) : h_string("", 0);
    for (;;) {
        if (!h_f_model_strings_room(active_graph, active_strings)) {
            record_grow_strings();
            continue;
        }
        if (h_f_model_span_text_set(active_graph, active_handles, active_strings,
                                   token, field, data)) return;
        h_fail("internal error: cannot store compiler model span text");
    }
}
int64_t record_get_kind(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_KIND);
}
void record_set_kind(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_KIND, value);
}

Span record_get_span(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_SPAN);
}
void record_set_span(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_SPAN, value);
}

void * record_get_a(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_A));
}
void record_set_a(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_A, (int64_t)(intptr_t)value);
}

void * record_get_b(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_B));
}
void record_set_b(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_B, (int64_t)(intptr_t)value);
}

void * record_get_c(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_C));
}
void record_set_c(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_C, (int64_t)(intptr_t)value);
}

void * record_get_next(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_NEXT));
}
void record_set_next(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_NEXT, (int64_t)(intptr_t)value);
}

void * record_get_parent(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARENT));
}
void record_set_parent(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARENT, (int64_t)(intptr_t)value);
}

void * record_get_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TYPE));
}
void record_set_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_annotation(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ANNOTATION));
}
void record_set_annotation(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ANNOTATION, (int64_t)(intptr_t)value);
}

Type *record_array_get_generic_arguments(const void *record, int64_t index) {
    if (!record) return NULL;
    return (Type *)REC_PTR(h_f_model_array_get(active_graph, active_handles, REC_TOK(record), MF_GENERIC_ARGUMENTS, index, 8));
}
void record_array_set_generic_arguments(void *record, int64_t index, Type *value) {
    if (!record) return;
    (void)h_f_model_array_set(active_graph, active_handles, REC_TOK(record), MF_GENERIC_ARGUMENTS, index, 8, (int64_t)(intptr_t)value);
}

void * record_get_symbol(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SYMBOL));
}
void record_set_symbol(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SYMBOL, (int64_t)(intptr_t)value);
}

void * record_get_function(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FUNCTION));
}
void record_set_function(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FUNCTION, (int64_t)(intptr_t)value);
}

void * record_get_arguments(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ARGUMENTS));
}
void record_set_arguments(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ARGUMENTS, (int64_t)(intptr_t)value);
}

void * record_get_parameter(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARAMETER));
}
void record_set_parameter(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARAMETER, (int64_t)(intptr_t)value);
}

Span record_get_name(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_NAME);
}
void record_set_name(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_NAME, value);
}

int64_t record_get_op(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_OP);
}
void record_set_op(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_OP, value);
}

int64_t record_get_origin_depth(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ORIGIN_DEPTH);
}
void record_set_origin_depth(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ORIGIN_DEPTH, value);
}

void * record_get_arena(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ARENA));
}
void record_set_arena(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ARENA, (int64_t)(intptr_t)value);
}

int64_t record_get_collection_form(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_COLLECTION_FORM);
}
void record_set_collection_form(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_COLLECTION_FORM, value);
}

int64_t record_get_placement(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PLACEMENT);
}
void record_set_placement(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PLACEMENT, value);
}

void * record_get_storage_iteration(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STORAGE_ITERATION));
}
void record_set_storage_iteration(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STORAGE_ITERATION, (int64_t)(intptr_t)value);
}

bool record_get_copy_element(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_COPY_ELEMENT) != 0;
}
void record_set_copy_element(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_COPY_ELEMENT, value ? 1 : 0);
}

bool record_get_store_element(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STORE_ELEMENT) != 0;
}
void record_set_store_element(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STORE_ELEMENT, value ? 1 : 0);
}

bool record_get_needs_storage_arena(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_NEEDS_STORAGE_ARENA) != 0;
}
void record_set_needs_storage_arena(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_NEEDS_STORAGE_ARENA, value ? 1 : 0);
}

bool record_get_copy_result(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_COPY_RESULT) != 0;
}
void record_set_copy_result(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_COPY_RESULT, value ? 1 : 0);
}

bool record_get_deferred_escape(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_DEFERRED_ESCAPE) != 0;
}
void record_set_deferred_escape(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_DEFERRED_ESCAPE, value ? 1 : 0);
}

bool record_get_mutable(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MUTABLE) != 0;
}
void record_set_mutable(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MUTABLE, value ? 1 : 0);
}

bool record_get_stops(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STOPS) != 0;
}
void record_set_stops(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STOPS, value ? 1 : 0);
}

bool record_get_parsing_receiver(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARSING_RECEIVER) != 0;
}
void record_set_parsing_receiver(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARSING_RECEIVER, value ? 1 : 0);
}

int64_t record_get_id(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ID);
}
void record_set_id(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ID, value);
}

void * record_get_element(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ELEMENT));
}
void record_set_element(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ELEMENT, (int64_t)(intptr_t)value);
}

void * record_get_failure(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FAILURE));
}
void record_set_failure(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FAILURE, (int64_t)(intptr_t)value);
}

int64_t record_get_length(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_LENGTH);
}
void record_set_length(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_LENGTH, value);
}

void * record_get_fields(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FIELDS));
}
void record_set_fields(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FIELDS, (int64_t)(intptr_t)value);
}

void * record_get_owner_field(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_OWNER_FIELD));
}
void record_set_owner_field(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_OWNER_FIELD, (int64_t)(intptr_t)value);
}

void * record_get_generic_params(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_GENERIC_PARAMS));
}
void record_set_generic_params(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_GENERIC_PARAMS, (int64_t)(intptr_t)value);
}

void * record_get_template(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TEMPLATE));
}
void record_set_template(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TEMPLATE, (int64_t)(intptr_t)value);
}

void * record_get_default_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_DEFAULT_TYPE));
}
void record_set_default_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_DEFAULT_TYPE, (int64_t)(intptr_t)value);
}

Type *record_array_get_type_args(const void *record, int64_t index) {
    if (!record) return NULL;
    return (Type *)REC_PTR(h_f_model_array_get(active_graph, active_handles, REC_TOK(record), MF_TYPE_ARGS, index, 8));
}
void record_array_set_type_args(void *record, int64_t index, Type *value) {
    if (!record) return;
    (void)h_f_model_array_set(active_graph, active_handles, REC_TOK(record), MF_TYPE_ARGS, index, 8, (int64_t)(intptr_t)value);
}

int64_t record_get_type_arg_count(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TYPE_ARG_COUNT);
}
void record_set_type_arg_count(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TYPE_ARG_COUNT, value);
}

int64_t record_get_order(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ORDER);
}
void record_set_order(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ORDER, value);
}

bool record_get_declared(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_DECLARED) != 0;
}
void record_set_declared(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_DECLARED, value ? 1 : 0);
}

bool record_get_scoped_payload(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SCOPED_PAYLOAD) != 0;
}
void record_set_scoped_payload(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SCOPED_PAYLOAD, value ? 1 : 0);
}

bool record_get_owned_payload(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_OWNED_PAYLOAD) != 0;
}
void record_set_owned_payload(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_OWNED_PAYLOAD, value ? 1 : 0);
}

bool record_get_contains_text(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_CONTAINS_TEXT) != 0;
}
void record_set_contains_text(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_CONTAINS_TEXT, value ? 1 : 0);
}

bool record_get_contains_resource(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_CONTAINS_RESOURCE) != 0;
}
void record_set_contains_resource(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_CONTAINS_RESOURCE, value ? 1 : 0);
}

bool record_get_public(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PUBLIC) != 0;
}
void record_set_public(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PUBLIC, value ? 1 : 0);
}

void * record_get_module(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MODULE));
}
void record_set_module(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MODULE, (int64_t)(intptr_t)value);
}

int64_t record_get_text_flags(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TEXT_FLAGS);
}
void record_set_text_flags(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TEXT_FLAGS, value);
}

int64_t record_get_text_depth(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TEXT_DEPTH);
}
void record_set_text_depth(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TEXT_DEPTH, value);
}

void * record_get_default_value(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_DEFAULT_VALUE));
}
void record_set_default_value(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_DEFAULT_VALUE, (int64_t)(intptr_t)value);
}

int64_t record_get_param_index(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARAM_INDEX);
}
void record_set_param_index(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARAM_INDEX, value);
}

Span record_get_lifetime_name(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_LIFETIME_NAME);
}
void record_set_lifetime_name(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_LIFETIME_NAME, value);
}

void * record_get_lifetime(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_LIFETIME));
}
void record_set_lifetime(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_LIFETIME, (int64_t)(intptr_t)value);
}

bool record_get_result_arena(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_RESULT_ARENA) != 0;
}
void record_set_result_arena(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_RESULT_ARENA, value ? 1 : 0);
}

bool record_get_fresh_result(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FRESH_RESULT) != 0;
}
void record_set_fresh_result(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FRESH_RESULT, value ? 1 : 0);
}

bool record_get_fresh_proven(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FRESH_PROVEN) != 0;
}
void record_set_fresh_proven(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FRESH_PROVEN, value ? 1 : 0);
}

void * record_get_return_sources(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_RETURN_SOURCES));
}
void record_set_return_sources(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_RETURN_SOURCES, (int64_t)(intptr_t)value);
}

bool record_get_planning_storage(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PLANNING_STORAGE) != 0;
}
void record_set_planning_storage(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PLANNING_STORAGE, value ? 1 : 0);
}

bool record_get_storage_planned(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STORAGE_PLANNED) != 0;
}
void record_set_storage_planned(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STORAGE_PLANNED, value ? 1 : 0);
}

void * record_get_result(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_RESULT));
}
void record_set_result(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_RESULT, (int64_t)(intptr_t)value);
}

void * record_get_params(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARAMS));
}
void record_set_params(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARAMS, (int64_t)(intptr_t)value);
}

int64_t record_get_param_count(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PARAM_COUNT);
}
void record_set_param_count(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PARAM_COUNT, value);
}

void * record_get_symbols(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SYMBOLS));
}
void record_set_symbols(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SYMBOLS, (int64_t)(intptr_t)value);
}

void * record_get_body(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_BODY));
}
void record_set_body(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_BODY, (int64_t)(intptr_t)value);
}

char * record_get_native(const void *record) {
    if (!record) return NULL;
    HString value = record_hstring_field(record, MF_NATIVE);
    return (char *)(value.len ? value.data : NULL);
}
void record_set_native(void *record, const char *value) {
    if (!record) return;
    record_store_string(record, MF_NATIVE, value ? h_string(value, strlen(value)) : h_string("", 0));
}

char * record_get_public_name(const void *record) {
    if (!record) return NULL;
    HString value = record_hstring_field(record, MF_PUBLIC_NAME);
    return (char *)(value.len ? value.data : NULL);
}
void record_set_public_name(void *record, const char *value) {
    if (!record) return;
    record_store_string(record, MF_PUBLIC_NAME, value ? h_string(value, strlen(value)) : h_string("", 0));
}

char * record_get_builtin_module(const void *record) {
    if (!record) return NULL;
    HString value = record_hstring_field(record, MF_BUILTIN_MODULE);
    return (char *)(value.len ? value.data : NULL);
}
void record_set_builtin_module(void *record, const char *value) {
    if (!record) return;
    record_store_string(record, MF_BUILTIN_MODULE, value ? h_string(value, strlen(value)) : h_string("", 0));
}

bool record_get_math_private(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MATH_PRIVATE) != 0;
}
void record_set_math_private(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MATH_PRIVATE, value ? 1 : 0);
}

int64_t record_get_effect_uses(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_EFFECT_USES);
}
void record_set_effect_uses(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_EFFECT_USES, value);
}

int64_t record_get_effect_provides(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_EFFECT_PROVIDES);
}
void record_set_effect_provides(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_EFFECT_PROVIDES, value);
}

Span record_get_result_lifetime_name(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_RESULT_LIFETIME_NAME);
}
void record_set_result_lifetime_name(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_RESULT_LIFETIME_NAME, value);
}

void * record_get_result_lifetime(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_RESULT_LIFETIME));
}
void record_set_result_lifetime(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_RESULT_LIFETIME, (int64_t)(intptr_t)value);
}

int64_t record_get_specialization_id(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SPECIALIZATION_ID);
}
void record_set_specialization_id(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SPECIALIZATION_ID, value);
}

int64_t record_get_scope_depth(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SCOPE_DEPTH);
}
void record_set_scope_depth(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SCOPE_DEPTH, value);
}

bool record_get_moved(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MOVED) != 0;
}
void record_set_moved(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MOVED, value ? 1 : 0);
}

bool record_get_stream_scoped(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STREAM_SCOPED) != 0;
}
void record_set_stream_scoped(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STREAM_SCOPED, value ? 1 : 0);
}

int64_t record_get_borrow_count(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_BORROW_COUNT);
}
void record_set_borrow_count(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_BORROW_COUNT, value);
}

void * record_get_borrow_source(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_BORROW_SOURCE));
}
void record_set_borrow_source(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_BORROW_SOURCE, (int64_t)(intptr_t)value);
}

void * record_get_sources(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SOURCES));
}
void record_set_sources(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SOURCES, (int64_t)(intptr_t)value);
}

void * record_get_uses(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_USES));
}
void record_set_uses(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_USES, (int64_t)(intptr_t)value);
}

int64_t record_get_loop_depth(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_LOOP_DEPTH);
}
void record_set_loop_depth(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_LOOP_DEPTH, value);
}

bool record_get_binding(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_BINDING) != 0;
}
void record_set_binding(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_BINDING, value ? 1 : 0);
}

void * record_get_source(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SOURCE));
}
void record_set_source(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SOURCE, (int64_t)(intptr_t)value);
}

void * record_get_target(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TARGET));
}
void record_set_target(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TARGET, (int64_t)(intptr_t)value);
}

int64_t record_get_arg_index(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ARG_INDEX);
}
void record_set_arg_index(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ARG_INDEX, value);
}

void * record_get_arg_value(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ARG_VALUE));
}
void record_set_arg_value(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ARG_VALUE, (int64_t)(intptr_t)value);
}

char * record_get_path(const void *record) {
    if (!record) return NULL;
    HString value = record_hstring_field(record, MF_PATH);
    return (char *)(value.len ? value.data : NULL);
}
void record_set_path(void *record, const char *value) {
    if (!record) return;
    record_store_string(record, MF_PATH, value ? h_string(value, strlen(value)) : h_string("", 0));
}

char * record_get_alias(const void *record) {
    if (!record) return NULL;
    HString value = record_hstring_field(record, MF_ALIAS);
    return (char *)(value.len ? value.data : NULL);
}
void record_set_alias(void *record, const char *value) {
    if (!record) return;
    record_store_string(record, MF_ALIAS, value ? h_string(value, strlen(value)) : h_string("", 0));
}

bool record_get_trusted_library(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TRUSTED_LIBRARY) != 0;
}
void record_set_trusted_library(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TRUSTED_LIBRARY, value ? 1 : 0);
}

int64_t record_get_state(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STATE);
}
void record_set_state(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STATE, value);
}

void * record_get_imports(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_IMPORTS));
}
void record_set_imports(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_IMPORTS, (int64_t)(intptr_t)value);
}

void * record_get_owner(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_OWNER));
}
void record_set_owner(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_OWNER, (int64_t)(intptr_t)value);
}

Span record_get_import_path(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_IMPORT_PATH);
}
void record_set_import_path(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_IMPORT_PATH, value);
}

HString record_get_text(const void *record) {
    if (!record) return (HString){0,0};
    return record_hstring_field(record, MF_TEXT);
}
void record_set_text(void *record, HString value) {
    if (!record) return;
    record_store_string(record, MF_TEXT, value);
}

void * record_get_input(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_INPUT));
}
void record_set_input(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_INPUT, (int64_t)(intptr_t)value);
}

void * record_get_math(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MATH));
}
void record_set_math(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MATH, (int64_t)(intptr_t)value);
}

void * record_get_modules(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_MODULES));
}
void record_set_modules(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_MODULES, (int64_t)(intptr_t)value);
}

void * record_get_types(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TYPES));
}
void record_set_types(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TYPES, (int64_t)(intptr_t)value);
}

void * record_get_functions(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FUNCTIONS));
}
void record_set_functions(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FUNCTIONS, (int64_t)(intptr_t)value);
}

void * record_get_entry(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ENTRY));
}
void record_set_entry(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ENTRY, (int64_t)(intptr_t)value);
}

Type *record_array_get_primitives(const void *record, int64_t index) {
    if (!record) return NULL;
    return (Type *)REC_PTR(h_f_model_array_get(active_graph, active_handles, REC_TOK(record), MF_PRIMITIVES, index, 5));
}
void record_array_set_primitives(void *record, int64_t index, Type *value) {
    if (!record) return;
    (void)h_f_model_array_set(active_graph, active_handles, REC_TOK(record), MF_PRIMITIVES, index, 5, (int64_t)(intptr_t)value);
}

void * record_get_arena_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ARENA_TYPE));
}
void record_set_arena_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ARENA_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_owner_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_OWNER_TYPE));
}
void record_set_owner_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_OWNER_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_buffer_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_BUFFER_TYPE));
}
void record_set_buffer_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_BUFFER_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_io_error_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_IO_ERROR_TYPE));
}
void record_set_io_error_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_IO_ERROR_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_file_metadata_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_FILE_METADATA_TYPE));
}
void record_set_file_metadata_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_FILE_METADATA_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_process_error_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PROCESS_ERROR_TYPE));
}
void record_set_process_error_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PROCESS_ERROR_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_process_status_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_PROCESS_STATUS_TYPE));
}
void record_set_process_status_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_PROCESS_STATUS_TYPE, (int64_t)(intptr_t)value);
}

void * record_get_stream_type(const void *record) {
    if (!record) return NULL;
    return REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_STREAM_TYPE));
}
void record_set_stream_type(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_STREAM_TYPE, (int64_t)(intptr_t)value);
}

int64_t record_get_type_id(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TYPE_ID);
}
void record_set_type_id(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TYPE_ID, value);
}

int64_t record_get_symbol_id(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_SYMBOL_ID);
}
void record_set_symbol_id(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_SYMBOL_ID, value);
}

int64_t record_get_temp_id(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_TEMP_ID);
}
void record_set_temp_id(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_TEMP_ID, value);
}

bool record_get_internal(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_INTERNAL) != 0;
}
void record_set_internal(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_INTERNAL, value ? 1 : 0);
}

bool record_get_native_decl(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_NATIVE_DECL) != 0;
}
void record_set_native_decl(void *record, bool value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_NATIVE_DECL, value ? 1 : 0);
}

Span record_get_math_import(const void *record) {
    if (!record) return (Span){0};
    return record_read_span(record, MF_MATH_IMPORT);
}
void record_set_math_import(void *record, Span value) {
    if (!record) return;
    record_store_span(record, MF_MATH_IMPORT, value);
}

int64_t record_get_depth(const void *record) {
    if (!record) return 0;
    return h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_DEPTH);
}
void record_set_depth(void *record, int64_t value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_DEPTH, value);
}

Origin *record_get_origin(const void *record) {
    if (!record) return NULL;
    return (Origin *)REC_PTR(h_f_model_field_get(active_graph, active_handles, REC_TOK(record), MF_ORIGIN));
}
void record_set_origin(void *record, const void *value) {
    if (!record) return;
    (void)h_f_model_field_set(active_graph, active_handles, REC_TOK(record), MF_ORIGIN, (int64_t)(intptr_t)value);
}

#undef REC_TOK
#undef REC_PTR
#endif

TextDemand record_get_text_use(void *record) {
    TextDemand value = {0};
    value.flags = (unsigned)record_get_text_flags(record);
    value.depth = (unsigned)record_get_text_depth(record);
    return value;
}

void record_set_text_use(void *record, TextDemand value) {
    record_set_text_flags(record, (int64_t)value.flags);
    record_set_text_depth(record, (int64_t)value.depth);
}

void *record_arguments_get(void *call, int64_t index) {
    for (void *arg = record_get_arguments(call); arg; arg = record_get_next(arg))
        if (record_get_arg_index(arg) == index) return record_get_arg_value(arg);
    return NULL;
}

void record_arguments_set(void *call, int64_t index, void *value) {
    void *head = record_get_arguments(call);
    for (void *arg = head; arg; arg = record_get_next(arg)) {
        if (record_get_arg_index(arg) == index) {
            record_set_arg_value(arg, value);
            return;
        }
    }
    void *arg = record_new_record(REC_ARGUMENT);
    record_set_arg_index(arg, index);
    record_set_arg_value(arg, value);
    record_set_next(arg, head);
    record_set_arguments(call, arg);
}

void *record_new_record(int64_t kind) {
#ifdef HELIO_HOSTED
    for (;;) {
        if (h_f_model_handles_count(active_handles) >= h_f_model_handles_capacity(active_handles)) {
            int64_t capacity = h_f_model_handles_capacity(active_handles);
            if (capacity <= 0 || capacity > 0x3ffffff)
                h_fail("internal error: compiler record handle table too large");
            active_handles = h_f_model_handles_grow(active_graph_arena, active_handles, capacity * 2);
            if (!active_handles.data) h_fail("internal error: missing compiler record handle table");
            continue;
        }
        int64_t token = h_f_model_record_new(active_graph, active_handles, kind);
        if (token > 0) {
            if (kind == REC_NODE || kind == REC_SYMBOL) {
                int64_t origin = h_f_model_record_new(active_graph, active_handles, REC_ORIGIN);
                if (origin <= 0) {
                    active_graph = h_f_model_graph_grow(active_graph_arena, active_graph);
                    if (!active_graph.data) h_fail("internal error: missing compiler graph storage");
                    continue;
                }
                h_f_model_field_set(active_graph, active_handles, token, MF_ORIGIN, origin);
            }
            return (void *)(intptr_t)token;
        }
        active_graph = h_f_model_graph_grow(active_graph_arena, active_graph);
        if (!active_graph.data) h_fail("internal error: missing compiler graph storage");
    }
#else
    size_t size = 0;
    switch (kind) {
    case REC_NODE: size = sizeof(Node); break;
    case REC_TYPE: size = sizeof(Type); break;
    case REC_FIELD: size = sizeof(Field); break;
    case REC_FUNCTION: size = sizeof(Function); break;
    case REC_SYMBOL: size = sizeof(Symbol); break;
    case REC_SPAN: size = sizeof(SpanRecord); break;
    case REC_SOURCE: size = sizeof(Source); break;
    case REC_MODULE: size = sizeof(Module); break;
    case REC_IMPORT: size = sizeof(Import); break;
    case REC_ORIGIN: size = sizeof(Origin); break;
    case REC_PRODUCER: size = sizeof(Producer); break;
    case REC_FLOW: size = sizeof(Flow); break;
    case REC_ARGUMENT: size = sizeof(Argument); break;
    case REC_PROGRAM: size = sizeof(Program); break;
    default: h_fail("internal error: invalid compiler record kind"); return NULL;
    }
    void *record = allocate(size);
    memset(record, 0, size);
    if (kind != REC_ORIGIN) ((RecHeader *)record)->rec_tag = (int)kind;
    return record;
#endif
}

void *record_new_source(const char *path, HString text) {
    void *source = record_new_record(REC_SOURCE);
    record_set_path(source, path ? path : "");
    record_set_text(source, text);
    return source;
}

void record_copy(void *dst, void *src) {
    if (!dst || !src) return;
#ifdef HELIO_HOSTED
    int64_t dst_token = (int64_t)(intptr_t)dst;
    int64_t src_token = (int64_t)(intptr_t)src;
    bool origin_owner = h_f_model_handles_lookup(active_handles, dst_token, REC_NODE) > 0 ||
                        h_f_model_handles_lookup(active_handles, dst_token, REC_SYMBOL) > 0;
    int64_t dst_origin = origin_owner ? h_f_model_field_get(active_graph, active_handles, dst_token, MF_ORIGIN) : 0;
    int64_t src_origin = origin_owner ? h_f_model_field_get(active_graph, active_handles, src_token, MF_ORIGIN) : 0;
    if (!h_f_model_record_copy(active_graph, active_handles, dst_token, src_token))
        h_fail("internal error: cannot copy compiler model record");
    if (dst_origin > 0 && src_origin > 0) {
        (void)h_f_model_field_set(active_graph, active_handles, dst_token, MF_ORIGIN, dst_origin);
        (void)h_f_model_record_copy(active_graph, active_handles, dst_origin, src_origin);
    }
#else
    size_t size = 0;
    switch (((RecHeader *)src)->rec_tag) {
    case REC_NODE: size = sizeof(Node); break;
    case REC_TYPE: size = sizeof(Type); break;
    case REC_FIELD: size = sizeof(Field); break;
    case REC_FUNCTION: size = sizeof(Function); break;
    case REC_SYMBOL: size = sizeof(Symbol); break;
    case REC_SPAN: size = sizeof(SpanRecord); break;
    case REC_SOURCE: size = sizeof(Source); break;
    case REC_MODULE: size = sizeof(Module); break;
    case REC_IMPORT: size = sizeof(Import); break;
    case REC_PRODUCER: size = sizeof(Producer); break;
    case REC_FLOW: size = sizeof(Flow); break;
    case REC_ARGUMENT: size = sizeof(Argument); break;
    case REC_PROGRAM: size = sizeof(Program); break;
    default: h_fail("internal error: invalid compiler record copy"); return;
    }
    memcpy(dst, src, size);
#endif
}

Span record_get_import_path_span(void *record) {
#ifdef HELIO_HOSTED
    return record_read_span(record, MF_IMPORT_PATH);
#else
    return record_get_import_path(record);
#endif
}

void record_set_import_path_span(void *record, Span value) {
#ifdef HELIO_HOSTED
    record_store_span(record, MF_IMPORT_PATH, value);
#else
    record_set_import_path(record, value);
#endif
}
// END MODEL ACCESSORS











static char *duplicate_text(const char *text) {
    size_t length = strlen(text);
    char *copy = malloc(length + 1);
    if (!copy) h_fail("out of memory");
    memcpy(copy, text, length + 1);
    return copy;
}

void *allocate(size_t len) {
#ifdef HELIO_HOSTED
    if (compiler_graph_active()) {
        if ((uint64_t)len > (uint64_t)INT64_MAX - 7)
            h_fail("internal error: compiler graph allocation too large");
        HView block = h_f_model_graph_alloc(compiler_graph_arena(), (int64_t)len);
        if (!block.data) h_fail("internal error: missing compiler graph allocation");
        return (void *)block.data;
    }
#endif
    return memset(h_allocate(len), 0, len);
}

#ifdef HELIO_HOSTED
HArena *compiler_graph_open(void) {
    if (active_graph_arena)
        h_fail("internal error: nested compiler graph session");
    if (next_record_generation >= 0x7fffffffu)
        h_fail("internal error: compiler record generation exhausted");
    HArena *arena = h_f_model_arena_create();
    if (!arena) h_fail("internal error: missing compiler graph arena");
    active_graph = h_f_model_graph_create(arena);
    active_strings = h_f_model_strings_create(arena);
    active_handles = h_f_model_handles_create(arena, ++next_record_generation);
    if (!active_graph.data || !active_strings.data || !active_handles.data) {
        active_graph = (HView){0};
        active_strings = (HView){0};
        active_handles = (HView){0};
        h_f_model_arena_release(arena);
        h_fail("internal error: missing compiler model storage");
    }
    active_graph_arena = arena;
    return arena;
}

void compiler_graph_close(HArena *arena) {
    if (!arena || active_graph_arena != arena)
        h_fail("internal error: invalid compiler graph session");
    active_graph = (HView){0};
    active_strings = (HView){0};
    active_handles = (HView){0};
    active_graph_arena = NULL;
    h_f_model_arena_release(arena);
}

bool compiler_graph_active(void) { return active_graph_arena != NULL; }
HArena *compiler_graph_arena(void) { return active_graph_arena; }

int64_t host_handle(void *record, HandleKind kind) {
    if (!record) return 0;
    if (!active_graph_arena)
        h_fail("internal error: compiler record handle outside graph session");
    int64_t token = (int64_t)(intptr_t)record;
    int64_t bits = h_f_model_handles_lookup(active_handles, token, kind);
    if (bits == -2) h_fail("internal error: wrong compiler record kind");
    if (bits <= 0) h_fail("internal error: stale or invalid compiler record identity");
    return token;
}

void *host_record(int64_t id, HandleKind kind) {
    if (id == 0) return NULL;
    if (!active_graph_arena || !active_handles.data)
        h_fail("internal error: stale or invalid compiler record identity");
    int64_t bits = h_f_model_handles_lookup(active_handles, id, kind);
    if (bits == -2) h_fail("internal error: wrong compiler record kind");
    if (bits <= 0) h_fail("internal error: stale or invalid compiler record identity");
    return (void *)(intptr_t)id;
}

void *host_required(int64_t id, HandleKind kind) {
    if (!id) h_fail("internal error: missing compiler record");
    return host_record(id, kind);
}

const char *node_kind_name(NodeKind kind) {
    static const char *const names[] = {
        [N_BLOCK] = "block", [N_BIND] = "bind", [N_EXPR] = "expr",
        [N_IF_STMT] = "if_stmt", [N_LOOP] = "loop", [N_RANGE] = "range",
        [N_BREAK] = "break", [N_CONTINUE] = "continue", [N_RETURN] = "return",
        [N_INT] = "int", [N_REAL] = "real", [N_STRING] = "string", [N_BOOL] = "bool",
        [N_NAME] = "name", [N_CALL] = "call", [N_IF_EXPR] = "if_expr",
        [N_TEXT] = "text", [N_INTERPOLATION] = "interpolation", [N_NAMED_ARG] = "named_arg",
        [N_UNARY] = "unary", [N_BINARY] = "binary", [N_ASSIGN] = "assign",
        [N_INDEX] = "index", [N_FIELD] = "field", [N_ARRAY] = "array",
        [N_STRUCT] = "struct", [N_INIT] = "init", [N_ARENA] = "arena",
        [N_TAG] = "tag", [N_MATCH_EXPR] = "match_expr", [N_MATCH_STMT] = "match_stmt", [N_ARM] = "arm",
        [N_TRY] = "try", [N_TUPLE] = "tuple", [N_DESTRUCT] = "destruct", [N_STREAM] = "stream",
        [N_PATTERN] = "pattern", [N_FOREACH] = "foreach"
    };
    return names[kind];
}

/* Narrow model primitives exposed to Helio semantic code.  These validate
   handles and forward to the Helio-owned graph; record-allocation and copy
   policy lives in compiler/context.hlo. */
int64_t h_compiler_model_get(int64_t record, int64_t kind, int64_t field) {
    if (!record) return 0;
    (void)host_required(record, (HandleKind)kind);
    return h_f_model_field_get(active_graph, active_handles, record, field);
}

void h_compiler_model_set(int64_t record, int64_t kind, int64_t field, int64_t value) {
    if (!record) return;
    (void)host_required(record, (HandleKind)kind);
    (void)h_f_model_field_set(active_graph, active_handles, record, field, value);
}

HString h_compiler_model_string_get(int64_t record, int64_t kind, int64_t field) {
    if (!record) return h_string("", 0);
    (void)host_required(record, (HandleKind)kind);
    HString value = record_hstring_field((void *)(intptr_t)record, field);
    if (!value.data) return h_string("", 0);
    return value;
}

void h_compiler_model_string_set(int64_t record, int64_t kind, int64_t field, HString value) {
    if (!record) return;
    (void)host_required(record, (HandleKind)kind);
    record_store_string((void *)(intptr_t)record, field, value);
}

/* Store a request-lifetime copy when Helio computes compiler-internal text. */
void h_compiler_model_string_set_copy(int64_t record, int64_t kind, int64_t field, HString value) {
    if (!record) return;
    (void)host_required(record, (HandleKind)kind);
    char *copy = allocate(value.len ? value.len : 1);
    if (value.len) memcpy(copy, value.data, value.len);
    record_store_string((void *)(intptr_t)record, field, h_string(copy, value.len));
}

HString h_compiler_float_literal_hex(HString text) {
    char *rendered = format("%a", h_float_literal_value(text));
    return h_string(rendered, strlen(rendered));
}

int64_t h_compiler_model_span_get(int64_t record, int64_t kind, int64_t field, int64_t component) {
    if (!record) return 0;
    (void)host_required(record, (HandleKind)kind);
    if (component < 1 || component > 5) return 0;
    return h_f_model_span_get_int(active_graph, active_handles, record, field, component);
}

HString h_compiler_model_span_text(int64_t record, int64_t kind, int64_t field) {
    if (!record) return h_string("", 0);
    (void)host_required(record, (HandleKind)kind);
    HString value = h_f_model_span_text(active_graph, active_handles, active_strings, record, field);
    if (!value.data) return h_string("", 0);
    return value;
}

void h_compiler_model_span_set(int64_t record, int64_t kind, int64_t field,
                               int64_t source, int64_t start, int64_t width,
                               int64_t line, int64_t col, HString text) {
    if (!record) return;
    (void)host_required(record, (HandleKind)kind);
    if (!h_f_model_span_set(active_graph, active_handles, record, field, source, start,
                            width, line, col))
        h_fail("internal error: cannot store compiler model span");
    for (;;) {
        if (!h_f_model_strings_room(active_graph, active_strings)) {
            record_grow_strings();
            continue;
        }
        if (h_f_model_span_text_set(active_graph, active_handles, active_strings,
                                    record, field, text)) return;
        h_fail("internal error: cannot store compiler model span text");
    }
}

int64_t h_compiler_model_array_get(int64_t record, int64_t kind, int64_t field,
                                   int64_t index, int64_t length) {
    if (!record) return 0;
    (void)host_required(record, (HandleKind)kind);
    return h_f_model_array_get(active_graph, active_handles, record, field, index, length);
}

void h_compiler_model_array_set(int64_t record, int64_t kind, int64_t field,
                                int64_t index, int64_t length, int64_t value) {
    if (!record) return;
    (void)host_required(record, (HandleKind)kind);
    (void)h_f_model_array_set(active_graph, active_handles, record, field, index, length, value);
}

void h_compiler_model_error(int64_t program, int64_t source, int64_t start,
                            int64_t width, int64_t line, int64_t col, HString message) {
    Program *p = host_required(program, HANDLE_PROGRAM);
    void *source_ptr = source ? host_required(source, HANDLE_SOURCE) : record_get_input(p);
    const Source *origin = (const Source *)(intptr_t)source_ptr;
    HString text = record_get_text(source_ptr);
    Span span = {0};
    span.source = origin;
    span.len = (size_t)width;
    span.line = (int)line;
    span.col = (int)col;
    if (text.data && start >= 0 && (uint64_t)start <= text.len)
        span.data = text.data + start;
    error(p, span, "%.*s", (int)message.len, message.data ? message.data : "");
}

void h_compiler_fail(HString message) {
    h_fail(format("%.*s", (int)message.len, message.data ? message.data : ""));
}

void h_compiler_text_report(HString message) {
#ifdef HELIO_TEXT_REPORT
    fprintf(stderr, "%.*s\n", (int)message.len, message.data ? message.data : "");
#else
    (void)message;
#endif
}
int64_t h_compiler_report_enabled(void) {
#ifdef HELIO_TEXT_REPORT
    return 1;
#else
    return 0;
#endif
}
#endif

Span function_export_name(const Function *function) {
    const char *name = record_get_public_name(function);
    if (!name) return record_get_name(function);
    return (Span){name, strlen(name), 0, 0, NULL};
}

#ifndef HELIO_HOSTED
bool is_specialization_template(Function *function) {
    return record_get_generic_params(function) != NULL;
}

#endif

int64_t record_bump_type_id(void *record) {
    int64_t value = record_get_type_id(record) + 1;
    record_set_type_id(record, value);
    return value;
}
int64_t record_bump_symbol_id(void *record) {
    int64_t value = record_get_symbol_id(record) + 1;
    record_set_symbol_id(record, value);
    return value;
}
int64_t record_bump_temp_id(void *record) {
    int64_t value = record_get_temp_id(record) + 1;
    record_set_temp_id(record, value);
    return value;
}
int64_t record_bump_order(void *record) {
    int64_t value = record_get_order(record) + 1;
    record_set_order(record, value);
    return value;
}
int64_t record_bump_param_count(void *record) {
    int64_t value = record_get_param_count(record);
    record_set_param_count(record, value + 1);
    return value;
}
void record_add_borrow_count(void *record, int64_t delta) {
    record_set_borrow_count(record, record_get_borrow_count(record) + delta);
}

static char *vformat(const char *pattern, va_list args) {
    va_list copy;
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, pattern, copy);
    va_end(copy);
    if (length < 0) h_fail("formatting failed");
    char *result = h_allocate((size_t)length);
    vsnprintf(result, (size_t)length + 1, pattern, args);
    return result;
}

char *format(const char *pattern, ...) {
    va_list args;
    va_start(args, pattern);
    char *result = vformat(pattern, args);
    va_end(args);
    return result;
}

void append(Buffer *buffer, const char *pattern, ...) {
    va_list args, copy;
    va_start(args, pattern);
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, pattern, copy);
    va_end(copy);
    if (length < 0) h_fail("formatting failed");
    h_buffer_reserve(buffer, (size_t)length + 1);
    vsnprintf(buffer->data + buffer->len, buffer->capacity - buffer->len, pattern, args);
    va_end(args);
    buffer->len += (size_t)length;
}

bool same(Span lhs, Span rhs) {
    return lhs.len == rhs.len && memcmp(lhs.data, rhs.data, lhs.len) == 0;
}

bool is(Span span, const char *name) {
    return same(span, (Span){.data = name, .len = strlen(name)});
}

int effect_bit_for_span(Span name) {
    if (is(name, "console")) return HELIO_EFFECT_CONSOLE;
    if (is(name, "filesystem")) return HELIO_EFFECT_FILESYSTEM;
    if (is(name, "process")) return HELIO_EFFECT_PROCESS;
    if (is(name, "clock")) return HELIO_EFFECT_CLOCK;
    return 0;
}

char *effect_list_text(unsigned mask) {
    Buffer out = {0};
    if (mask & HELIO_EFFECT_CONSOLE) append(&out, "console");
    if (mask & HELIO_EFFECT_FILESYSTEM) append(&out, "%sfilesystem", out.len ? ", " : "");
    if (mask & HELIO_EFFECT_PROCESS) append(&out, "%sprocess", out.len ? ", " : "");
    if (mask & HELIO_EFFECT_CLOCK) append(&out, "%sclock", out.len ? ", " : "");
    if (!out.len) append(&out, "none");
    return out.data ? out.data : "";
}

static Span span_text(const char *data, size_t len) {
    return (Span){data, len, 0, 0, NULL};
}

static Type *new_type_record(Program *p, TypeKind kind, Span name, bool bump_id) {
    Type *type = record_new_record(REC_TYPE);
    record_set_kind(type, kind);
    record_set_name(type, name);
    if (bump_id) {
        int64_t id = record_get_type_id(p) + 1;
        record_set_type_id(p, id);
        record_set_id(type, id);
    }
    return type;
}

void init_program(Program *p) {
    static const char *names[] = {"void", "int", "float", "bool", "string"};
    for (int i = T_VOID; i <= T_STRING; i++) {
        Type *type = new_type_record(p, (TypeKind)i, span_text(names[i], strlen(names[i])), false);
        record_set_declared(type, true);
        record_array_set_primitives(p, i, type);
    }
    Type *arena = new_type_record(p, T_ARENA, span_text("arena", 5), false);
    record_set_declared(arena, true);
    record_set_arena_type(p, arena);
    Type *owner = new_type_record(p, T_OWNER, span_text("arena_owner", 11), false);
    record_set_declared(owner, true);
    record_set_owner_type(p, owner);
    /* `buffer` is an opaque builtin element type. Its owned handle is HView
       at the C boundary; mutable state itself lives in the arena. */
    Field *hidden = record_new_record(REC_FIELD);
    record_set_name(hidden, span_text("_opaque", 7));
    record_set_type(hidden, record_array_get_primitives(p, T_INT));
    Type *buffer = new_type_record(p, T_STRUCT, span_text("buffer", 6), true);
    record_set_fields(buffer, hidden);
    record_set_declared(buffer, true);
    record_set_next(buffer, record_get_types(p));
    record_set_types(p, buffer);
    record_set_buffer_type(p, buffer);
    Module *root = record_new_record(REC_MODULE);
    record_set_source(root, record_get_input(p));
    record_set_path(root, record_get_path(record_get_input(p)));
    record_set_alias(root, "root");
    record_set_modules(p, root);
    install_builtins(p);
}

#ifndef HELIO_HOSTED
Type *named_type(Program *p, Span name) {
    if (record_get_native_decl(p) && is(name, "any")) return primitive(p, T_VOID);
    for (Type *type = record_get_generic_params(p); type; type = record_get_next(type))
        if (same(record_get_name(type), name)) return type;
    Type *owner_type = record_get_owner_type(p);
    if (same(record_get_name(owner_type), name)) return owner_type;
    Type *arena_type = record_get_arena_type(p);
    if (same(record_get_name(arena_type), name)) return arena_type;
    for (int i = T_VOID; i <= T_STRING; i++) {
        Type *primitive_type = record_array_get_primitives(p, i);
        if (same(record_get_name(primitive_type), name)) return primitive_type;
    }
    if (same(record_get_name(record_get_buffer_type(p)), name)) return record_get_buffer_type(p);
    Module *module = module_for_source(p, name.source);
    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        if ((record_get_kind(type) == T_STRUCT || record_get_kind(type) == T_STREAM || record_get_kind(type) == T_ENUM) && !record_get_template(type) &&
            record_get_module(type) == module && same(record_get_name(type), name)) return type;
    Type *type = new_type_record(p, T_STRUCT, name, true);
    record_set_module(type, module);
    record_set_next(type, record_get_types(p));
    record_set_types(p, type);
    return type;
}

Type *find_generic_struct(Program *p, Span name) {
    Module *module = module_for_source(p, name.source);
    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        if (record_get_kind(type) == T_STRUCT && !record_get_template(type) && record_get_generic_params(type) &&
            record_get_module(type) == module && same(record_get_name(type), name)) return type;
    return NULL;
}

Type *declare_generic_type(Program *p, Span name) {
    if (is(name, "void") || is(name, "int") || is(name, "float") || is(name, "bool") ||
        is(name, "string") || is(name, "arena") || is(name, "arena_owner") ||
        is(name, "owned") || is(name, "view") || is(name, "option") ||
        is(name, "result") || is(name, "buffer"))
        error(p, name, "reserved type parameter name");
    unsigned count = 0;
    for (Type *type = record_get_generic_params(p); type; type = record_get_next(type)) {
        if (same(record_get_name(type), name)) error(p, name, "duplicate type parameter");
        count++;
    }
    if (count == 8) error(p, name, "generic function supports at most 8 type parameters");
    Type *type = new_type_record(p, T_GENERIC, name, false);
    record_set_id(type, count);
    record_set_declared(type, true);
    Type *last = NULL;
    for (Type *item = record_get_generic_params(p); item; item = record_get_next(item)) last = item;
    if (last) record_set_next(last, type);
    else record_set_generic_params(p, type);
    return type;
}

bool type_uses_generic(Type *type, Type *parameter) {
    if (type == parameter) return true;
    if (record_get_template(type))
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            if (type_uses_generic(record_array_get_type_args(type, i), parameter)) return true;
    if (record_get_kind(type) == T_ARRAY || record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT ||
        record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW)
        return type_uses_generic(record_get_element(type), parameter) ||
               (record_get_failure(type) && type_uses_generic(record_get_failure(type), parameter));
    return false;
}

bool type_has_generic(Type *type) {
    if (record_get_kind(type) == T_GENERIC) return true;
    if (record_get_generic_params(type)) return true;
    if (record_get_template(type))
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            if (type_has_generic(record_array_get_type_args(type, i))) return true;
    if (record_get_kind(type) == T_ARRAY || record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT ||
        record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW)
        return type_has_generic(record_get_element(type)) ||
               (record_get_failure(type) && type_has_generic(record_get_failure(type)));
    return false;
}

Type *specialize_type(Program *p, Type *type, Type **arguments) {
    if (record_get_kind(type) == T_GENERIC) return arguments[record_get_id(type)];
    if (!type_has_generic(type)) return type;
    if (record_get_template(type)) {
        Type *args[8];
        for (unsigned i = 0; i < record_get_type_arg_count(type); i++)
            args[i] = specialize_type(p, record_array_get_type_args(type, i), arguments);
        return instantiate_generic_struct(p, record_get_template(type), args, record_get_type_arg_count(type), record_get_name(type));
    }
    if (record_get_kind(type) == T_ARRAY)
        return array_type(p, specialize_type(p, record_get_element(type), arguments), record_get_length(type));
    if (record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW)
        return scoped_type(p, record_get_kind(type), specialize_type(p, record_get_element(type), arguments));
    Type *element = specialize_type(p, record_get_element(type), arguments);
    Type *failure = record_get_failure(type) ? specialize_type(p, record_get_failure(type), arguments) : NULL;
    return tagged_type(p, element, failure, record_get_name(type));
}

bool generic_value_type(Type *type, unsigned depth) {
    if (depth > 64 || record_get_kind(type) == T_VOID || record_get_kind(type) == T_STREAM || type_is_scoped(type))
        return false;
    if (record_get_kind(type) == T_OWNER) return true;
    if (record_get_kind(type) == T_ARRAY || record_get_kind(type) == T_OPTION || record_get_kind(type) == T_RESULT) {
        if (!generic_value_type(record_get_element(type), depth + 1)) return false;
        if (record_get_failure(type) && !generic_value_type(record_get_failure(type), depth + 1)) return false;
    }
    if (record_get_kind(type) == T_STRUCT) {
        Field *owner = NULL;
        for (Field *field = record_get_fields(type); field; field = record_get_next(field))
            if (record_get_kind(record_get_type(field)) == T_OWNER) owner = field;
        for (Field *field = record_get_fields(type); field; field = record_get_next(field)) {
            if (owner && (record_get_kind(record_get_type(field)) == T_OWNED || record_get_kind(record_get_type(field)) == T_VIEW) &&
                same(record_get_lifetime_name(field), record_get_name(owner))) continue;
            if (!generic_value_type(record_get_type(field), depth + 1)) return false;
        }
    }
    return true;
}

static bool generic_struct_scoped_accepts(Type *base, Type *parameter) {
    Field *owner = NULL;
    for (Field *field = record_get_fields(base); field; field = record_get_next(field))
        if (record_get_kind(record_get_type(field)) == T_OWNER) owner = field;
    if (!owner) return false;
    bool used = false;
    for (Field *field = record_get_fields(base); field; field = record_get_next(field)) {
        if (!type_uses_generic(record_get_type(field), parameter)) continue;
        if (record_get_type(field) != parameter || !same(record_get_lifetime_name(field), record_get_name(owner))) return false;
        used = true;
    }
    return used;
}

static void fill_generic_struct_instance(Program *p, Type *type) {
    Type *base = record_get_template(type);
    Span site = record_get_name(type);
    if (!record_get_declared(base) || !record_get_fields(base)) return;
    if (!record_get_generic_params(base)) error(p, site, "type is not generic");
    if (module_for_source(p, site.source) != record_get_module(base) && !record_get_public(base))
        error(p, site, "private member '%.*s'", (int)site.len, site.data);
    unsigned arity = 0;
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param)) arity++;
    if (record_get_type_arg_count(type) != arity)
        error(p, site, "wrong number of type arguments: expected %u, got %u", arity,
              record_get_type_arg_count(type));
    Type *param = record_get_generic_params(base);
    for (unsigned i = 0; i < record_get_type_arg_count(type); i++, param = record_get_next(param)) {
        Type *argument = record_array_get_type_args(type, i);
        if (type_has_generic(argument) || generic_value_type(argument, 0)) continue;
        if ((record_get_kind(argument) == T_OWNED || record_get_kind(argument) == T_VIEW) &&
            generic_struct_scoped_accepts(base, param)) continue;
        error(p, site, "generic struct type argument must be an unscoped value type or associated handle");
    }
    if (record_get_fields(type)) return;
    Type *type_args[8] = {0};
    for (unsigned i = 0; i < 8; i++) type_args[i] = record_array_get_type_args(type, i);
    Field *last = NULL;
    for (Field *field = record_get_fields(base); field; field = record_get_next(field)) {
        Field *copy = record_new_record(REC_FIELD);
        record_copy(copy, field);
        record_set_type(copy, specialize_type(p, record_get_type(field), type_args));
        record_set_next(copy, NULL);
        if (last) record_set_next(last, copy);
        else record_set_fields(type, copy);
        last = copy;
    }
}

void finalize_generic_struct_instances(Program *p, Type *base) {
    for (Type *type = record_get_types(p); type; type = record_get_next(type))
        if (record_get_template(type) == base) fill_generic_struct_instance(p, type);
}

Type *instantiate_generic_struct(Program *p, Type *base, Type **arguments,
                                  unsigned count, Span site) {
    if (record_get_declared(base) && record_get_fields(base) && !record_get_generic_params(base))
        error(p, site, "type is not generic");
    if (count > 8) error(p, site, "generic type supports at most 8 arguments");
    unsigned arity = 0;
    for (Type *param = record_get_generic_params(base); param; param = record_get_next(param)) arity++;
    if (count != arity)
        error(p, site, "wrong number of type arguments: expected %u, got %u", arity, count);
    unsigned instances = 0;
    for (Type *type = record_get_types(p); type; type = record_get_next(type)) {
        if (record_get_template(type) != base) continue;
        if (!type_has_generic(type)) instances++;
        bool same_args = record_get_type_arg_count(type) == count;
        for (unsigned i = 0; same_args && i < count; i++)
            if (record_array_get_type_args(type, i) != arguments[i]) same_args = false;
        if (same_args) return type;
    }
    bool concrete = true;
    for (unsigned i = 0; i < count; i++)
        if (type_has_generic(arguments[i])) concrete = false;
    if (concrete && instances >= 128)
        error(p, site, "generic struct specialization limit exceeded (128)");
    Type *type = new_type_record(p, T_STRUCT, site, true);
    record_set_module(type, record_get_module(base));
    record_set_public(type, record_get_public(base));
    record_set_declared(type, true);
    record_set_template(type, base);
    record_set_type_arg_count(type, count);
    record_set_next(type, record_get_types(p));
    for (unsigned i = 0; i < count; i++) record_array_set_type_args(type, i, arguments[i]);
    record_set_types(p, type);
    fill_generic_struct_instance(p, type);
    return type;
}

#endif

Module *module_for_source(Program *p, const Source *source) {
    if (source == record_get_input(p)) {
        const char *input_path = record_get_path(record_get_input(p));
        for (Module *module = record_get_modules(p); module; module = record_get_next(module))
            if (record_get_path(module) == input_path || strcmp(record_get_path(module), input_path) == 0) return module;
    }
    for (Module *module = record_get_modules(p); module; module = record_get_next(module))
        if (record_get_source(module) == source) return module;
    return NULL;
}

Module *find_module(Program *p, Span name) {
    Module *found = NULL;
    for (Module *module = record_get_modules(p); module; module = record_get_next(module)) {
        if (module_for_source(p, record_get_input(p)) == module) continue;
        Span alias = {.data = record_get_alias(module), .len = strlen(record_get_alias(module))};
        if (!same(alias, name)) continue;
        bool imported = false;
        for (Import *entry = record_get_imports(p); entry; entry = record_get_next(entry))
            if (record_get_owner(entry) == name.source && record_get_module(entry) == module) imported = true;
        if (!imported) continue;
        if (found) error(p, name, "ambiguous module name '%.*s'", (int)name.len, name.data);
        found = module;
    }
    if (!found) error(p, name, "unknown module '%.*s'", (int)name.len, name.data);
    return found;
}

Span whole(Program *program) {
    HString text = record_get_text(record_get_input(program));
    return (Span){text.data, 0, 1, 1, record_get_input(program)};
}

#ifdef HELIO_HOSTED
HString h_f_render_diagnostic(HString path, int64_t line, int64_t col, HString message,
                              HString source, HString padding, int64_t width);
#endif

static void diagnostic_line(const Source *source, Span span,
                            const char **line_start, size_t *line_len,
                            size_t *prefix_out) {
    HString text = record_get_text(source);
    const char *base = text.data ? text.data : "";
    size_t at = 0;
    if (span.line >= 1) {
        int line = 1;
        while (line < span.line && at < text.len) {
            if (base[at++] == '\n') line++;
        }
    } else if (span.data) {
        uintptr_t ptr = (uintptr_t)span.data;
        uintptr_t low = (uintptr_t)base;
        uintptr_t high = low + text.len;
        if (ptr >= low && ptr <= high) at = (size_t)(ptr - low);
    }
    size_t end = at;
    while (end < text.len && base[end] != '\n' && base[end] != '\r') end++;
    size_t prefix = span.col >= 1 ? (size_t)(span.col - 1) : 0;
    if (prefix > end - at) prefix = end - at;
    *line_start = base + at;
    *line_len = end - at;
    *prefix_out = prefix;
}

char *diagnostic_path(Program *program, Span span, const char *message, const char *path) {
    const Source *source = span.source ? span.source : record_get_input(program);
    const char *start = NULL;
    size_t line_len = 0, prefix_len = 0;
    diagnostic_line(source, span, &start, &line_len, &prefix_len);
    size_t width = line_len > prefix_len ? line_len - prefix_len : 0;
    if (width > span.len) width = span.len;
    if (!width) width = 1;
    char *padding = h_allocate(prefix_len);
    for (size_t i = 0; i < prefix_len; i++) padding[i] = start[i] == '\t' ? '\t' : ' ';
    if (!path) path = record_get_path(source);
#ifdef HELIO_HOSTED
    HString rendered = h_f_render_diagnostic(h_string(path, strlen(path)),
        span.line, span.col, h_string(message, strlen(message)), h_string(start, line_len),
        h_string(padding, prefix_len), (int64_t)width);
    return (char *)rendered.data;
#else
    char *marks = h_allocate(width);
    memset(marks, '^', width);
    return format("%s:%d:%d: error: %s\n%.*s\n%s%s", path, span.line, span.col,
                  message, (int)line_len, start, padding, marks);
#endif
}

char *diagnostic(Program *program, Span span, const char *message) {
    const Source *source = span.source ? span.source : record_get_input(program);
    return diagnostic_path(program, span, message, record_get_path(source));
}

void error(Program *program, Span span, const char *pattern, ...) {
    va_list args;
    va_start(args, pattern);
    char *message = vformat(pattern, args);
    va_end(args);
    if (h_active_error_trap) {
        HelioErrorTrap *trap = h_active_error_trap;
        HelioCheckResult *result = trap->trap_result;
        const Source *source = span.source ? span.source : record_get_input(program);
        HString text = record_get_text(source);
        const char *line = NULL;
        size_t line_len = 0, prefix = 0;
        diagnostic_line(source, span, &line, &line_len, &prefix);
        size_t line_start = 0;
        if (span.line >= 1 && text.data) {
            int line_no = 1;
            while (line_no < span.line && line_start < text.len) {
                if (text.data[line_start++] == '\n') line_no++;
            }
        }
        size_t start = line_start + prefix;
        if (start > text.len) start = text.len;
        size_t end = start + span.len;
        if (end < start || end > text.len) end = text.len;
        result->diagnostic.path = duplicate_text(record_get_path(source) ? record_get_path(source) : "");
        result->diagnostic.rendered = duplicate_text(diagnostic(program, span, message));
        result->diagnostic.message = duplicate_text(message);
        result->diagnostic.start = start;
        result->diagnostic.end = end;
        result->diagnostic.severity = 1;
        result->status = 1;
        trap->trap_kind = 1;
        longjmp(trap->env, 1);
    }
    h_fail(diagnostic(program, span, message));
}

Type *primitive(Program *program, TypeKind kind) {
    return record_array_get_primitives(program, kind);
}

#ifndef HELIO_HOSTED
Type *array_type(Program *program, Type *element, int64_t length) {
    for (Type *type = record_get_types(program); type; type = record_get_next(type))
        if (record_get_kind(type) == T_ARRAY && record_get_element(type) == element && record_get_length(type) == length) return type;
    Type *type = new_type_record(program, T_ARRAY, span_text("", 0), true);
    record_set_element(type, element);
    record_set_length(type, length);
    record_set_declared(type, true);
    record_set_next(type, record_get_types(program));
    record_set_types(program, type);
    return type;
}

Type *scoped_type(Program *program, TypeKind kind, Type *element) {
    if (kind == T_ARENA) return record_get_arena_type(program);
    for (Type *type = record_get_types(program); type; type = record_get_next(type))
        if (record_get_kind(type) == kind && record_get_element(type) == element) return type;
    Type *type = new_type_record(program, kind, span_text("", 0), false);
    record_set_element(type, element);
    record_set_declared(type, true);
    record_set_next(type, record_get_types(program));
    record_set_types(program, type);
    return type;
}

bool type_is_scoped(const Type *type) {
    return record_get_kind(type) == T_ARENA || record_get_kind(type) == T_OWNED || record_get_kind(type) == T_VIEW || record_get_scoped_payload(type);
}

bool type_is_move_only(const Type *type) {
    return record_get_owner_field(type) || record_get_kind(type) == T_OWNER || record_get_kind(type) == T_OWNED ||
           record_get_kind(type) == T_STREAM || record_get_owned_payload(type);
}

bool type_forbids_copy(const Type *type) {
    return type_is_scoped(type) || record_get_kind(type) == T_OWNER || record_get_kind(type) == T_STREAM ||
           record_get_owner_field(type);
}

Type *tagged_type(Program *program, Type *element, Type *failure, Span span) {
    if (record_get_kind(element) == T_ARENA || (failure && record_get_kind(failure) == T_ARENA))
        error(program, span, "arena capability cannot be a tagged payload");
    if (record_get_kind(element) == T_OWNER || (failure && record_get_kind(failure) == T_OWNER))
        error(program, span, "arena owner cannot be a tagged payload");
    if (record_get_kind(element) == T_STREAM || (failure && record_get_kind(failure) == T_STREAM))
        error(program, span, "stream handle cannot be a tagged payload");
    TypeKind kind = failure ? T_RESULT : T_OPTION;
    for (Type *type = record_get_types(program); type; type = record_get_next(type))
        if (record_get_kind(type) == kind && record_get_element(type) == element && record_get_failure(type) == failure) return type;
    Type *type = new_type_record(program, kind, span, true);
    record_set_element(type, element);
    record_set_failure(type, failure);
    record_set_declared(type, true);
    record_set_next(type, record_get_types(program));
    record_set_scoped_payload(type, type_is_scoped(element) || (failure && type_is_scoped(failure)));
    record_set_owned_payload(type, type_is_move_only(element) || (failure && type_is_move_only(failure)));
    record_set_types(program, type);
    return type;
}

Field *find_field(Type *type, Span name) {
    for (Field *field = record_get_fields(type); field; field = record_get_next(field))
        if (same(record_get_name(field), name)) return field;
    return NULL;
}

#endif

Function *find_function(Program *program, Span name) {
    for (Function *function = record_get_functions(program); function; function = record_get_next(function))
        if (same(record_get_name(function), name)) return function;
    return NULL;
}

void import_path(Program *p, Span path) {
    if (path.source != record_get_input(p) && !module_for_source(p, path.source))
        error(p, path, "invalid import path");
    Import *entry = record_new_record(REC_IMPORT);
    record_set_owner(entry, path.source);
    record_set_import_path(entry, path);
    record_set_next(entry, record_get_imports(p));
    record_set_imports(p, entry);
    load_import_module(p, entry);
}

void import_module(Program *p, Span name) {
    if (is(name, "io") || is(name, "process") || is(name, "arena") ||
        is(name, "array") || is(name, "buffer") || is(name, "text")) {
        Import *entry = record_new_record(REC_IMPORT);
        record_set_owner(entry, name.source);
        record_set_import_path(entry, name);
        record_set_next(entry, record_get_imports(p));
        record_set_imports(p, entry);
        load_import_module(p, entry);
        return;
    }
    if (is(name, "math") || is(name, "path") || is(name, "hash") || is(name, "map") ||
        is(name, "set"))
        error(p, name, "import '%.*s' is outside the bootstrap seed subset",
              (int)name.len, name.data);
    error(p, name, "unknown module '%.*s'", (int)name.len, name.data);
}

void require_new_function(Program *p, Span name) {
    if (!find_function(p, name)) return;
    error(p, name, "duplicate or reserved function name");
}

const char *spelling(int kind) {

    switch (kind) {
    case END: return "end of file";
    case ID: return "identifier";
    case INTEGER: return "integer";
    case REAL: return "float";
    case STRING: return "string";
    case ARROW: return "->";
    case RANGE: return "..";
    case EQ: return "==";
    case NE: return "!=";
    case LE: return "<=";
    case GE: return ">=";
    case AND: return "&&";
    case OR: return "||";
    case ADD_EQ: return "+=";
    case SUB_EQ: return "-=";
    case SHL: return "<<";
    case SHR: return ">>";
    case STREAM: return "stream";
    case ENUM: return "enum";
    case IN: return "in";
    default: return kind < 128 ? format("%c", kind) : "token";
    }
}
