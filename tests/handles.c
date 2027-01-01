/* Focused host-side test for Helio-owned compiler records and handles. */
#define HELIO_HOSTED 1
#define HELIO_RUNTIME_DEFINE 1
#include "helio.h"

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

/* Stubs for unrelated compiler support referenced by common.c. */
void install_builtins(Program *program) { (void)program; }
void load_import_module(Program *program, Import *entry) { (void)program; (void)entry; }
HString h_f_render_diagnostic(HString path, int64_t line, int64_t col, HString message,
                              HString source, HString padding, int64_t width) {
    (void)path; (void)line; (void)col; (void)message;
    (void)source; (void)padding; (void)width;
    return h_string("", 0);
}

static jmp_buf failure_jump;
static const char *failure_message;

static void capture_failure(const char *message) {
    failure_message = message;
    longjmp(failure_jump, 1);
}

#define EXPECT_FAILURE(call, expected) do {                                         \
    failure_message = NULL;                                                         \
    if (setjmp(failure_jump) == 0) {                                                \
        h_fail_hook = capture_failure;                                              \
        (void)(call);                                                               \
        h_fail_hook = NULL;                                                         \
        fprintf(stderr, "expected failure: %s\n", #call);                           \
        return 1;                                                                   \
    }                                                                               \
    h_fail_hook = NULL;                                                             \
    if (!failure_message || !strstr(failure_message, expected)) {                   \
        fprintf(stderr, "unexpected failure: %s\n", failure_message ? failure_message : "(none)"); \
        return 1;                                                                   \
    }                                                                               \
} while (0)

static Span span_make(const char *data, size_t len, int line, int col) {
    Span span = {data, len, line, col, NULL};
    return span;
}

int main(void) {
    EXPECT_FAILURE(host_handle((void *)(intptr_t)1, HANDLE_NODE), "outside graph session");

    HArena *graph = compiler_graph_open();
    if (!compiler_graph_active() || compiler_graph_arena() != graph) return 1;
    void *first = allocate(24);
    void *second = allocate(24);
    if (!first || !second || first == second) return 1;
    for (size_t i = 0; i < 24; i++)
        if (((const unsigned char *)first)[i] != 0 || ((const unsigned char *)second)[i] != 0) return 1;
    EXPECT_FAILURE(compiler_graph_open(), "nested compiler graph session");
    HArena *wrong = h_arena_init();
    EXPECT_FAILURE(compiler_graph_close(wrong), "invalid compiler graph session");
    h_arena_destroy(wrong);
    if (!compiler_graph_active() || compiler_graph_arena() != graph) return 1;

    /* Validate typed handles over authoritative Helio record storage. */
    Node *node = record_new_record(REC_NODE);
    Type *type = record_new_record(REC_TYPE);
    Field *field = record_new_record(REC_FIELD);
    if (!node || !type || !field) return 1;
    int64_t node_id = host_handle(node, HANDLE_NODE);
    int64_t type_id = host_handle(type, HANDLE_TYPE);
    int64_t field_id = host_handle(field, HANDLE_FIELD);
    if (node_id <= 0 || type_id <= 0 || field_id <= 0) return 1;
    if (host_handle(node, HANDLE_NODE) != node_id) return 1;
    if (host_record(node_id, HANDLE_NODE) != node) return 1;
    if (host_record(type_id, HANDLE_TYPE) != type) return 1;
    if (host_record(field_id, HANDLE_FIELD) != field) return 1;
    if (host_handle(NULL, HANDLE_NODE) != 0) return 1;
    if (host_record(0, HANDLE_NODE) != NULL) return 1;
    EXPECT_FAILURE(host_required(0, HANDLE_NODE), "missing compiler record");
    EXPECT_FAILURE(host_record(node_id, HANDLE_TYPE), "wrong compiler record kind");
    EXPECT_FAILURE(host_record(type_id, HANDLE_NODE), "wrong compiler record kind");
    EXPECT_FAILURE(host_record(field_id + 1, HANDLE_NODE), "stale or invalid compiler record");
    EXPECT_FAILURE(host_record(-1, HANDLE_NODE), "stale or invalid compiler record");
    EXPECT_FAILURE(host_record(1, HANDLE_NODE), "stale or invalid compiler record");

    /* Field layout, mutation, links, spans, strings, arrays and copies. */
    record_set_kind(node, N_BINARY);
    record_set_op(node, '+');
    record_set_mutable(node, true);
    record_set_span(node, span_make("left+right", 10, 3, 5));
    record_set_name(node, span_make("left", 4, 3, 5));
    record_set_a(node, type);
    record_set_parent(node, field);
    if (record_get_kind(node) != N_BINARY || record_get_op(node) != '+' ||
        !record_get_mutable(node) || record_get_a(node) != type ||
        record_get_parent(node) != field) return 1;
    Span node_span = record_get_span(node);
    Span node_name = record_get_name(node);
    if (!node_span.data || node_span.len != 10 || node_span.line != 3 || node_span.col != 5) return 1;
    if (memcmp(node_span.data, "left+right", 10) != 0) return 1;
    if (!node_name.data || node_name.len != 4 || memcmp(node_name.data, "left", 4) != 0) return 1;
    record_set_lifetime_name(field, span_make("arena", 5, 7, 1));
    Span lifetime = record_get_lifetime_name(field);
    if (!lifetime.data || lifetime.len != 5 || memcmp(lifetime.data, "arena", 5) != 0) return 1;

    Type *arg_first = record_new_record(REC_TYPE);
    Type *arg_second = record_new_record(REC_TYPE);
    record_array_set_generic_arguments(node, 0, arg_first);
    record_array_set_generic_arguments(node, 7, arg_second);
    if (record_array_get_generic_arguments(node, 0) != arg_first ||
        record_array_get_generic_arguments(node, 7) != arg_second ||
        record_array_get_generic_arguments(node, 8) != NULL) return 1;

    Function *function = record_new_record(REC_FUNCTION);
    record_set_native(function, "h_test");
    record_set_public_name(function, "exported");
    record_set_builtin_module(function, "io");
    Module *module = record_new_record(REC_MODULE);
    record_set_path(module, "module.hlo");
    if (strcmp(record_get_native(function), "h_test") != 0 ||
        strcmp(record_get_public_name(function), "exported") != 0 ||
        strcmp(record_get_builtin_module(function), "io") != 0 ||
        strcmp(record_get_path(module), "module.hlo") != 0) return 1;

    Source *source = record_new_source("unit.hlo", h_string("source text", 11));
    if (strcmp(record_get_path(source), "unit.hlo") != 0 ||
        record_get_text(source).len != 11 ||
        memcmp(record_get_text(source).data, "source text", 11) != 0) return 1;
    record_set_source(module, source);
    if (record_get_source(module) != source) return 1;

    /* The model copies source text; a span from another allocation must
       still preserve its location and text via line/column validation. */
    const char *copied_text = "first line\nsecond line\n    target\n";
    Source *copied = record_new_source("copied.hlo", h_string(copied_text, strlen(copied_text)));
    const char *target_text = "target";
    Node *copied_node = record_new_record(REC_NODE);
    record_set_span(copied_node, (Span){target_text, 6, 3, 5, copied});
    Span copied_span = record_get_span(copied_node);
    if (!copied_span.data || copied_span.len != 6 || copied_span.line != 3 ||
        copied_span.col != 5 || copied_span.source != copied ||
        memcmp(copied_span.data, target_text, 6) != 0) return 1;

    Node *argument_node = record_new_record(REC_NODE);
    record_arguments_set(node, 0, argument_node);
    record_arguments_set(node, 3, type);
    if (record_arguments_get(node, 0) != argument_node ||
        record_arguments_get(node, 3) != type ||
        record_arguments_get(node, 1) != NULL) return 1;

    Node *copy = record_new_record(REC_NODE);
    Producer *first_producer = record_new_record(REC_PRODUCER);
    Producer *second_producer = record_new_record(REC_PRODUCER);
    record_set_sources(record_get_origin(node), first_producer);
    record_copy(copy, node);
    record_set_sources(record_get_origin(copy), second_producer);
    if (record_get_sources(record_get_origin(node)) != first_producer ||
        record_get_sources(record_get_origin(copy)) != second_producer) return 1;
    record_set_op(copy, '-');
    if (record_get_op(copy) != '-' || record_get_op(node) != '+' ||
        record_get_a(copy) != type || record_get_kind(copy) != N_BINARY) return 1;
    Span copy_span = record_get_span(copy);
    if (copy_span.len != node_span.len || memcmp(copy_span.data, node_span.data, copy_span.len) != 0) return 1;

    /* Growth of the record graph, handle table and string table. */
    int64_t ids[2048];
    Node *last_node = NULL;
    for (int i = 0; i < 2048; i++) {
        Node *item = record_new_record(REC_NODE);
        record_set_op(item, i);
        Node *nested = record_new_record(REC_NODE);
        record_set_op(nested, i + 1000);
        ids[i] = host_handle(item, HANDLE_NODE);
        record_set_a(item, nested);
        if (ids[i] <= 0) return 1;
        last_node = item;
    }
    for (int i = 0; i < 2048; i++) {
        if (host_handle(last_node, HANDLE_NODE) <= 0) return 1;
        if (host_record(ids[i], HANDLE_NODE) == NULL) return 1;
        if (i > 0 && ids[i] <= ids[i - 1]) return 1;
    }
    EXPECT_FAILURE(host_record(ids[1024], HANDLE_TYPE), "wrong compiler record kind");
    if (record_get_op(last_node) != 2047) return 1;
    if (host_record(ids[0], HANDLE_NODE) == NULL || host_record(ids[2047], HANDLE_NODE) != last_node) return 1;

    Source *strings_owner = record_new_record(REC_SOURCE);
    for (int i = 0; i < 1100; i++) record_set_path(strings_owner, "string-table-entry");
    if (strcmp(record_get_path(strings_owner), "string-table-entry") != 0) return 1;
    if (strcmp(record_get_native(function), "h_test") != 0) return 1;

    compiler_graph_close(graph);
    if (compiler_graph_active()) return 1;

    graph = compiler_graph_open();
    int64_t fresh_id = host_handle(record_new_record(REC_NODE), HANDLE_NODE);
    if (fresh_id <= 0 || fresh_id == node_id) return 1;
    EXPECT_FAILURE(host_record(node_id, HANDLE_NODE), "stale or invalid compiler record");
    if (host_record(fresh_id, HANDLE_NODE) == NULL) return 1;
    compiler_graph_close(graph);

    printf("ok - Helio-owned compiler records own layout, fields, links, spans, strings and copies\n");
    printf("ok - Helio-owned compiler record handles reject zero, invalid, wrong-kind, and stale identities\n");
    printf("ok - Helio-owned record graph, handle tables and string tables grow across records\n");
    return 0;
}
