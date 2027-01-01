#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
compiler=${1:-"$root/helio"}
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-model.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# Compile the actual Helio model records and helpers with a small driver.
grep -v '^import ' "$root/compiler/model.hlo" > "$work/model-body.hlo"
{
    printf 'import arena;\nimport array;\nimport io;\n'
    cat "$work/model-body.hlo"
    cat <<'PROGRAM'
@uses console
func main() {
    val span = span_make(0, 4, 3, 1, 5);
    io.println(span_end(span));
    io.println(span_contains(span, 6));
    val node = empty_node(2, span);
    io.println(node.span.start);
    val store = node_store(2, node);
    io.println(store.count);
    io.println(store.items[1].kind);
    io.println(store_first(store).kind);
    val sym = empty_symbol(span, 0, true, 7, 0);
    io.println(sym.mutable);
    val slot = empty_call_slot(1, 2, 3, 4);
    io.println(slot.argument);
    val ty = empty_type(2, 9, span);
    io.println(ty.id);
    val field = empty_field(span, 2);
    io.println(field.type);
    val function = empty_function(span, 1, true);
    io.println(function.public);
    val scope = empty_scope(0, 1);
    io.println(scope.depth);
    val source = empty_source_file("unit.hlo", "");
    val module = empty_module(0, "unit.hlo", "unit");
    io.println(module.alias);
    val import_item = empty_import(0, span, 3);
    io.println(import_item.module);
    val origin = empty_origin();
    io.println(origin.binding);
    val program = empty_program();
    io.println(program.type_id);
    val owner = model_arena_create();
    arena work in owner {
        val block = model_graph_alloc(work, 17);
        io.println(block.len);
        io.println(block[0]);
        val graph = model_graph_create(work);
        io.println(graph.len > 0);
        io.println(model_layout_width());
        val handles = model_handles_create(work, 1);
        val record = model_record_new(graph, handles, 1);
        io.println(record > 0);
        io.println(model_layout_kinds());
        val graph2 = model_graph_create(work);
        val handles2 = model_handles_create(work, 1);
        val plan = model_record_new(graph2, handles2, 14);
        io.println(plan > 0);
    }
    model_arena_release(model_arena_create());
}
PROGRAM
} > "$work/model.hlo"
printf '7\ntrue\n4\n2\n2\n2\ntrue\n4\n9\n2\ntrue\n1\nunit\n3\nfalse\n0\n3\n0\ntrue\n128\ntrue\n16\ntrue\n' > "$work/expected"
"$compiler" run "$work/model.hlo" > "$work/stdout"
cmp "$work/expected" "$work/stdout"

# Malformed source still reports a span diagnostic through the Helio-owned
# compiler graph session and exits non-zero.
printf 'func main() { val x = ; }\n' > "$work/malformed.hlo"
if "$compiler" emit-c "$work/malformed.hlo" >"$work/malformed.c" 2>"$work/malformed.err"; then
    echo 'malformed source unexpectedly compiled' >&2
    exit 1
fi
grep -q 'malformed.hlo:1:23: error: expected expression' "$work/malformed.err"
grep -q '^ *\^$' "$work/malformed.err"

# Exercise many distinct nodes, types, and symbol references through the
# validated hosted bridge handle table.
{
    printf 'import io;\n'
    i=0
    while [ "$i" -lt 300 ]; do
        printf 'struct T%d { value: int }\nfunc f%d(x: int) -> int { x + %d; }\n' "$i" "$i" "$i"
        i=$((i + 1))
    done
    printf '@uses console\nfunc main() -> int { var total = 0;\n'
    i=0
    while [ "$i" -lt 300 ]; do
        printf 'total += f%d(%d);\n' "$i" "$i"
        i=$((i + 1))
    done
    printf 'io.println(total); return 0; }\n'
} > "$work/wide.hlo"
expected=$((299 * 300))
"$compiler" run "$work/wide.hlo" > "$work/wide.stdout"
printf '%s\n' "$expected" > "$work/wide.expected"
cmp "$work/wide.expected" "$work/wide.stdout"

# Validate the hosted C bridge over Helio-owned record storage. Link the
# actual Helio-generated model implementation so layout, fields, handles,
# graph growth and string-table growth all run in Helio code.
cc=${CC:-cc}
"$compiler" emit-c "$work/model.hlo" --bootstrap-compiler > "$work/model.c"
version=$(sed -n 's/^#define HELIO_VERSION "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
codename=$(sed -n 's/^#define HELIO_CODENAME "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic -DHELIO_HOSTED -DHELIO_RUNTIME_SHARED -DHELIO_ROOT="\"$root\"" -DHELIO_VERSION="\"$version\"" -DHELIO_CODENAME="\"$codename\"" -Dmain=model_fixture_main -Iruntime -Istage0 -c "$work/model.c" -o "$work/model.o"
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic \
    -DHELIO_HOSTED -DHELIO_RUNTIME_DEFINE -DHELIO_ROOT="\"$root\"" \
    -Iruntime -Istage0 -c "$root/tests/handles.c" -o "$work/handles.o"
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic \
    -DHELIO_HOSTED -DHELIO_RUNTIME_SHARED -DHELIO_ROOT="\"$root\"" \
    -Iruntime -Istage0 -c "$root/stage0/common.c" -o "$work/common.o"
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic \
    "$work/handles.o" "$work/common.o" "$work/model.o" -o "$work/handles" -lm
"$work/handles"

printf 'ok - compiler model records and validated bridge handles\n'
