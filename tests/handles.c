/* Focused host-side test for typed compiler record handle validation. */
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

int main(void) {
    Node node = {0};
    Type type = {0};
    Field field = {0};
    RecordHandles handles = {0};

    int64_t node_id = host_handle(&handles, &node, HANDLE_NODE);
    int64_t type_id = host_handle(&handles, &type, HANDLE_TYPE);
    int64_t field_id = host_handle(&handles, &field, HANDLE_FIELD);
    if (node_id <= 0 || type_id <= 0 || field_id <= 0) return 1;
    if (host_record(&handles, node_id, HANDLE_NODE) != &node) return 1;
    if (host_record(&handles, type_id, HANDLE_TYPE) != &type) return 1;
    if (host_record(&handles, field_id, HANDLE_FIELD) != &field) return 1;
    if (host_handle(&handles, NULL, HANDLE_NODE) != 0) return 1;
    if (host_record(&handles, 0, HANDLE_NODE) != NULL) return 1;

    EXPECT_FAILURE(host_required(&handles, 0, HANDLE_NODE), "missing compiler record");
    EXPECT_FAILURE(host_record(&handles, node_id, HANDLE_TYPE), "wrong compiler record kind");
    EXPECT_FAILURE(host_record(&handles, type_id, HANDLE_NODE), "wrong compiler record kind");
    EXPECT_FAILURE(host_record(&handles, field_id + 1, HANDLE_NODE), "stale or invalid compiler record");
    EXPECT_FAILURE(host_record(&handles, -1, HANDLE_NODE), "stale or invalid compiler record");
    EXPECT_FAILURE(host_record(&handles, 1, HANDLE_NODE), "stale or invalid compiler record");

    RecordHandles stale_table = {0};
    int64_t stale_id = host_handle(&stale_table, &node, HANDLE_NODE);
    if (stale_id <= 0 || stale_id == node_id) return 1;
    EXPECT_FAILURE(host_record(&handles, stale_id, HANDLE_NODE), "stale or invalid compiler record");

    RecordHandles empty_table = {0};
    EXPECT_FAILURE(host_record(&empty_table, node_id, HANDLE_NODE), "stale or invalid compiler record");

    printf("ok - typed compiler record handles reject zero, invalid, wrong-kind, and stale identities\n");
    return 0;
}
