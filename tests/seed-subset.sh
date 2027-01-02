#!/bin/sh
# Verify the Stage 0 bootstrap-only seed subset contract.
# The seed compiles one root unit plus the bundled standard-library modules
# needed by compiler/*.hlo, in internal compiler mode only.  It accepts the
# concrete language subset used by those sources (functions, generics, structs,
# arenas/owned/view values, arrays, options/results/matches, tuples, loops,
# fields, and the bundled imports) and rejects public/hosted CLI commands,
# local modules, math/path/hash imports, enums, stream scopes, '?' propagation,
# tag constructors, nested/qualified matches, collection foreach, tuple
# assignment/literal destructuring, open arrays, generic defaults, qualified
# type names, stream API calls, and effect-provider declarations. Effect
# annotations needed by the annotated compiler and standard library are parsed
# and validated, while transitive body effect checking is hosted-only. Public
# check and LSP are hosted features.
set -eu

seed=${1:?seed compiler required}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-seed.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

fail() {
    printf 'seed subset failure: %s\n' "$*" >&2
    exit 1
}

# The compiler bundle itself must stay inside the bootstrap import subset.
if grep -hE '^import ' "$root"/compiler/*.hlo |
    grep -vE '^import (arena|array|buffer|io|process|text);$' > "$work/bad-imports"; then
    cat "$work/bad-imports" >&2
    fail "compiler modules import outside the bootstrap seed subset"
fi

# The moved compiler policy must stay out of the hosted runtime shim, and the
# retained host-header surface must match its reviewed allowlist.
if grep -Eq 'h_compiler_(model_new|model_copy|codegen_line)' "$root/runtime/helio_host.h"; then
    fail "runtime host shim retains compiler policy helpers"
fi
sh "$root/tests/host-shim.sh" "$root" > /dev/null

printf 'import arena;\nimport array;\nimport buffer;\nimport io;\nimport process;\nimport text;\nfunc main() { }\n' \
    > "$work/all-modules.hlo"
"$seed" emit-c "$work/all-modules.hlo" --bootstrap-compiler > "$work/all-modules.c" \
    2> "$work/err" || {
    cat "$work/err" >&2
    fail "seed rejected the bundled import subset"
}
[ -s "$work/all-modules.c" ] || fail "seed emitted no C for bundled imports"

printf 'func main() { }\n' > "$work/hello.hlo"

for command in \
    "check $work/hello.hlo" \
    "lsp" \
    "run $work/hello.hlo" \
    "bootstrap-check"
do
    # shellcheck disable=SC2086
    status=0
    "$seed" $command > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 2 ] || fail "seed accepted hosted command: $command (status $status)"
done

status=0
"$seed" build "$work/hello.hlo" -o "$work/out" > "$work/out.log" 2> "$work/err" || status=$?
[ "$status" -eq 2 ] || fail "seed accepted public build without internal flag"
status=0
"$seed" emit-c "$work/hello.hlo" > "$work/out.log" 2> "$work/err" || status=$?
[ "$status" -eq 2 ] || fail "seed accepted public emit-c without internal flag"

mkdir "$work/local"
printf 'pub func value() -> int { 7; }\n' > "$work/local/helper.hlo"
printf 'import "./local/helper.hlo";\nfunc main() { helper.value(); }\n' > "$work/local.hlo"
status=0
"$seed" build "$work/local.hlo" -o "$work/local-out" --bootstrap-compiler \
    > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] || fail "seed compiled a local source module"
grep -F "outside the bootstrap seed subset" "$work/err" > /dev/null ||
    fail "seed local-module diagnostic missing subset reason"
[ ! -e "$work/local-out" ] || fail "seed published output for unsupported source"

printf 'import math;\nfunc main() { }\n' > "$work/math.hlo"
status=0
"$seed" build "$work/math.hlo" -o "$work/math-out" --bootstrap-compiler \
    > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] || fail "seed accepted math module import"
grep -F "outside the bootstrap seed subset" "$work/err" > /dev/null ||
    fail "seed math-import diagnostic missing subset reason"
[ ! -e "$work/math-out" ] || fail "seed published output for math import"

printf 'import hash;\nfunc main() { }\n' > "$work/hash.hlo"
status=0
"$seed" build "$work/hash.hlo" -o "$work/hash-out" --bootstrap-compiler \
    > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] || fail "seed accepted hash module import"
grep -F "outside the bootstrap seed subset" "$work/err" > /dev/null ||
    fail "seed hash-import diagnostic missing subset reason"
[ ! -e "$work/hash-out" ] || fail "seed published output for hash import"

printf 'import map;\nfunc main() { }\n' > "$work/map.hlo"
status=0
"$seed" build "$work/map.hlo" -o "$work/map-out" --bootstrap-compiler \
    > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] || fail "seed accepted map module import"
grep -F "outside the bootstrap seed subset" "$work/err" > /dev/null ||
    fail "seed map-import diagnostic missing subset reason"
[ ! -e "$work/map-out" ] || fail "seed published output for map import"

printf 'import set;\nfunc main() { }\n' > "$work/set.hlo"
status=0
"$seed" build "$work/set.hlo" -o "$work/set-out" --bootstrap-compiler \
    > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] || fail "seed accepted set module import"
grep -F "outside the bootstrap seed subset" "$work/err" > /dev/null ||
    fail "seed set-import diagnostic missing subset reason"
[ ! -e "$work/set-out" ] || fail "seed published output for set import"

expect_reject() {
    label=$1
    file=$2
    message=$3
    out="$work/$label-out"
    rm -f "$out" "$work/out"
    status=0
    "$seed" build "$file" -o "$out" --bootstrap-compiler \
        > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 1 ] || fail "seed accepted $label (status $status)"
    grep -F "error: $message" "$work/err" > /dev/null ||
        fail "$label diagnostic missing subset reason: $message"
    [ ! -s "$work/out" ] || fail "$label wrote stdout on failure"
    [ ! -e "$out" ] || fail "$label published output for unsupported source"
}

cat > "$work/enum.hlo" <<'HLO'
enum Color { red, blue }
func main() { }
HLO
expect_reject enum "$work/enum.hlo" "enum declarations are outside the bootstrap seed subset"
cat > "$work/provides.hlo" <<'HLO'
@provides console
func main() { }
HLO
expect_reject provides "$work/provides.hlo" "effect providers are restricted to bundled standard library sources"

cat > "$work/unknown-effect.hlo" <<'HLO'
@uses network
func main() { }
HLO
expect_reject unknown-effect "$work/unknown-effect.hlo" "unknown effect 'network'"


cat > "$work/stream.hlo" <<'HLO'
import io;
@uses filesystem
func main() { stream read "missing" as handle { } }
HLO
expect_reject stream "$work/stream.hlo" "stream scopes are outside the bootstrap seed subset"

cat > "$work/try.hlo" <<'HLO'
import io;
@uses console
func main() { val value = text.parse_int("1")?; io.println(value); }
HLO
expect_reject try "$work/try.hlo" "'?' propagation is outside the bootstrap seed subset"

cat > "$work/tag.hlo" <<'HLO'
func main() { val value = tag option[int].some(1); }
HLO
expect_reject tag "$work/tag.hlo" "tag constructors are outside the bootstrap seed subset"

cat > "$work/nested-match.hlo" <<'HLO'
import io;
@uses console
func main() { match io.read_line() { some(none) { } none { } } }
HLO
expect_reject nested-match "$work/nested-match.hlo" "nested match patterns are outside the bootstrap seed subset"

cat > "$work/enum-match.hlo" <<'HLO'
func main() { val value = 1; match value { E.a { } } }
HLO
expect_reject enum-match "$work/enum-match.hlo" "qualified enum match patterns are outside the bootstrap seed subset"

cat > "$work/foreach.hlo" <<'HLO'
func main() { val values = [1, 2]; for value in values { } }
HLO
expect_reject foreach "$work/foreach.hlo" "for iteration over collections is outside the bootstrap seed subset"

cat > "$work/tuple-assign.hlo" <<'HLO'
func main() { var left = 1; var right = 2; (left, right) = (right, left); }
HLO
expect_reject tuple-assign "$work/tuple-assign.hlo" "tuple assignment to existing bindings is outside the bootstrap seed subset"

cat > "$work/tuple-literal.hlo" <<'HLO'
func main() { val (left, right) = (1, 2); }
HLO
expect_reject tuple-literal "$work/tuple-literal.hlo" "tuple literal destructuring is outside the bootstrap seed subset"

cat > "$work/tuple-nested.hlo" <<'HLO'
func pair() -> (int, int) { return (1, 2); }
func main() { val (left, (middle, right)) = pair(); }
HLO
expect_reject tuple-nested "$work/tuple-nested.hlo" "nested tuple patterns are outside the bootstrap seed subset"

cat > "$work/open-array.hlo" <<'HLO'
func visit(values: [int]) { }
func main() { }
HLO
expect_reject open-array "$work/open-array.hlo" "length-independent array types are outside the bootstrap seed subset"

cat > "$work/generic-default.hlo" <<'HLO'
func identity[T = int](value: T) -> T { value; }
func main() { }
HLO
expect_reject generic-default "$work/generic-default.hlo" "generic type parameter defaults are outside the bootstrap seed subset"

cat > "$work/qualified-type.hlo" <<'HLO'
import io;
func fail(error: io.IoError) { }
func main() { }
HLO
expect_reject qualified-type "$work/qualified-type.hlo" "qualified type names are outside the bootstrap seed subset"

cat > "$work/stream-api.hlo" <<'HLO'
import io;
@uses filesystem
func main() { val handle = io.open_read("missing"); }
HLO
expect_reject stream-api "$work/stream-api.hlo" "stream API calls are outside the bootstrap seed subset"

printf 'PASS: Stage 0 bootstrap seed subset enforces bundled imports, CLI boundary, and concrete language subset\n'
