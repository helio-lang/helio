#!/bin/sh
# Keep frontend diagnostics separate from runtime traps.
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$root"
source=doc/cookbook/projects/diagnostics/type_error.hlo
status=0
./helio emit-c "$source" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] || exit 1
printf '%s:3:8: error: type mismatch: expected bool, got int\n    if 3 { io.println(1); }\n       ^\n' "$source" > "$work/expected"
diff -u "$work/expected" "$work/err"
source=doc/cookbook/projects/diagnostics/generic_escape.hlo
status=0
./helio emit-c "$source" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] || exit 1
printf '%s:6:9: error: generic type argument cannot escape its arena\n        identity(xs);\n        ^^^^^^^^\n' "$source" > "$work/expected"
diff -u "$work/expected" "$work/err"
source=doc/cookbook/projects/diagnostics/empty_array.hlo
./helio build "$source" -o "$work/trap"
status=0
"$work/trap" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] || exit 1
printf '%s:5:15: error: cannot pop an empty array\n        array.array_pop(values);\n              ^^^^^^^^^\n' "$source" > "$work/expected"
diff -u "$work/expected" "$work/err"
printf 'PASS: cookbook diagnostic locations and runtime trap\n'
