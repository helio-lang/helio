#!/bin/sh
# Verify the retained C surface of hosted compiler builds.
# The check is intentionally narrow and reviewable:
#   * runtime/helio_host.h defines only the allowlisted inline shim helpers and
#     declares only the Helio-owned model functions plus the request guard.
#   * emitted internal compiler C includes only helio_host.h and, after the C
#     preprocessor, depends only on runtime/helio_host.h and runtime/helio_rt.h.
# It does not prove semantic behavior of the Helio compiler modules; those are
# covered by the hosted Stage 1 -> Stage 2 fixpoint and full test suite.
set -eu

root=${1:?repository root required}
shift
root=$(CDPATH= cd -- "$root" && pwd)
header="$root/runtime/helio_host.h"
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-hoshim.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

fail() {
    printf 'host shim verification failure: %s\n' "$*" >&2
    exit 1
}

awk '
    /^static inline / {
        line = $0
        sub(/^static inline /, "", line)
        sub(/\(.*/, "", line)
        sub(/^.*[ *]/, "", line)
        print line
    }
' "$header" | sort > "$work/inline"

cat > "$work/inline.expected" <<'EOF'
h_compiler_codegen_emit
h_compiler_codegen_reset
h_compiler_codegen_take
h_compiler_context_close
h_compiler_context_open
h_compiler_context_program
h_compiler_context_set_program
h_compiler_fail
h_compiler_float_literal_hex
h_compiler_model_array_get
h_compiler_model_array_set
h_compiler_model_get
h_compiler_model_set
h_compiler_model_span_get
h_compiler_model_span_set
h_compiler_model_span_text
h_compiler_model_string_get
h_compiler_model_string_set
h_compiler_model_string_set_copy
h_compiler_report_enabled
h_compiler_text_report
h_host_check_handle
h_host_codename_value
h_host_copy_cstr
h_host_cwd
h_host_error_raise
h_host_fail_hook
h_host_getenv
h_host_grow_strings
h_host_guard_check
h_host_make_temp_dir
h_host_model_active
h_host_model_graph_grow
h_host_model_handles_capacity
h_host_model_handles_count
h_host_model_handles_grow
h_host_model_record_copy
h_host_model_record_new
h_host_now_ms
h_host_process_run
h_host_realpath
h_host_record_string
h_host_remove_dir
h_host_remove_file
h_host_rename
h_host_request_begin
h_host_request_end
h_host_root
h_host_same_file
h_host_stdin_read
h_host_stdin_ready
h_host_stdout_send
h_host_store_string
h_host_string_copy
h_host_string_cstr
h_host_trap_clear
h_host_trap_end
h_host_trap_release
h_host_trap_start
h_host_trap_store
h_host_trap_text
h_host_version_text
h_host_version_value
EOF
sort "$work/inline.expected" -o "$work/inline.expected"
cmp -s "$work/inline" "$work/inline.expected" || {
    diff -u "$work/inline.expected" "$work/inline" >&2 || true
    fail "runtime/helio_host.h inline shim surface changed; update the reviewed allowlist"
}

awk '
    /^(HView|HArena|void|bool|HString|int64_t|char)[ *].*h_f_[A-Za-z0-9_]+\(/ {
        match($0, /h_f_[A-Za-z0-9_]+/)
        print substr($0, RSTART, RLENGTH)
    }
' "$header" | sort > "$work/protos"

cat > "$work/protos.expected" <<'EOF'
h_f_compiler_check_core
h_f_model_arena_create
h_f_model_arena_release
h_f_model_array_get
h_f_model_array_set
h_f_model_field_get
h_f_model_field_set
h_f_model_field_string_index
h_f_model_field_string_set
h_f_model_graph_alloc
h_f_model_graph_create
h_f_model_graph_grow
h_f_model_handles_capacity
h_f_model_handles_count
h_f_model_handles_create
h_f_model_handles_grow
h_f_model_handles_lookup
h_f_model_handles_record
h_f_model_handles_register
h_f_model_record_copy
h_f_model_record_new
h_f_model_span_get_int
h_f_model_span_set
h_f_model_span_text
h_f_model_span_text_set
h_f_model_string_get
h_f_model_strings_create
h_f_model_strings_grow
h_f_model_strings_room
EOF
sort "$work/protos.expected" -o "$work/protos.expected"
cmp -s "$work/protos" "$work/protos.expected" || {
    diff -u "$work/protos.expected" "$work/protos" >&2 || true
    fail "runtime/helio_host.h model dependency surface changed; update the reviewed allowlist"
}

if grep -Eq 'stage0|#include "helio\.h"' "$header"; then
    fail "runtime/helio_host.h references Stage 0 compiler implementation"
fi
if grep -E '^#include ' "$header" | grep -vE '^#include (<[^>]+>|"helio_rt\.h")$' > /dev/null; then
    fail "runtime/helio_host.h includes an unexpected header"
fi

for compiler_c in "$@"; do
    [ -f "$compiler_c" ] || fail "missing emitted compiler C: $compiler_c"
    includes=$(grep -c '^#include' "$compiler_c" || true)
    [ "$includes" -eq 1 ] || fail "emitted compiler C must have exactly one #include (got $includes)"
    grep -Fx '#include "helio_host.h"' "$compiler_c" > /dev/null ||
        fail "emitted compiler C must include only helio_host.h"

    cc=${CC:-cc}
    version=$(sed -n 's/^#define HELIO_VERSION "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
    codename=$(sed -n 's/^#define HELIO_CODENAME "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
    (cd "$root" && "$cc" -std=c99 -DHELIO_HOSTED -DHELIO_ROOT="\"$root\"" \
        -DHELIO_VERSION="\"$version\"" -DHELIO_CODENAME="\"$codename\"" \
        -Iruntime -MM "$compiler_c") > "$work/deps.raw"
    tr '\n' ' ' < "$work/deps.raw" | sed 's/\\//g' |
        awk '{ for (i = 1; i <= NF; i++) if ($i ~ /\.(c|h)$/ && $i != "'"$compiler_c"'") print $i }' |
        sort > "$work/deps"
    printf '%s\n%s\n' runtime/helio_host.h runtime/helio_rt.h > "$work/deps.expected"
    sort "$work/deps.expected" -o "$work/deps.expected"
    cmp -s "$work/deps" "$work/deps.expected" || {
        diff -u "$work/deps.expected" "$work/deps" >&2 || true
        fail "emitted compiler C dependency closure includes more than the narrow runtime headers"
    }
done

printf 'PASS: runtime/helio_host.h matches the reviewed narrow shim allowlist (%s inline helpers, %s Helio model/check guards)\n' \
    "$(wc -l < "$work/inline" | tr -d ' ')" "$(wc -l < "$work/protos" | tr -d ' ')"
if [ "$#" -gt 0 ]; then
    printf 'PASS: emitted hosted compiler C includes only helio_host.h and preprocesses to runtime/helio_host.h + runtime/helio_rt.h\n'
fi
