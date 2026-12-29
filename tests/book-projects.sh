#!/bin/sh
# Check interactive and multi-file cookbook programs in an isolated directory.
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$root"
check() {
    expected_status=$1
    expected_out=$2
    expected_err=$3
    shift 3
    status=0
    "$@" > "$work/out" 2> "$work/err" || status=$?
    printf '%s' "$expected_out" > "$work/expected-out"
    printf '%s' "$expected_err" > "$work/expected-err"
    if [ "$status" -ne "$expected_status" ]; then
        printf 'Expected status %s, got %s\n' "$expected_status" "$status" >&2
        cat "$work/err" >&2
        exit 1
    fi
    diff -u "$work/expected-out" "$work/out"
    diff -u "$work/expected-err" "$work/err"
}
./helio build doc/examples/io/standard_streams.hlo -o "$work/echo"
printf 'hello\n\n' > "$work/input"
check 0 'hello

' 'stderr: hello
stderr: 
' "$work/echo" < "$work/input"
./helio build doc/examples/modules/main.hlo -o "$work/modules"
check 0 '6
42
' '' "$work/modules"
./helio build doc/examples/modules/generic_main.hlo -o "$work/generic"
check 0 '5
hi
' '' "$work/generic"
./helio build doc/examples/io/record_reader.hlo -o "$work/reader"
printf '12\n0\n' > "$work/input"
check 0 'valid records: 2
' '' "$work/reader" "$work/input"
printf '12\noops\n-2\n' > "$work/input"
check 1 '' 'line 2: invalid integer
line 3: negative number
' "$work/reader" "$work/input"
check 2 '' 'Usage: record-reader INPUT
' "$work/reader"
./helio build doc/cookbook/projects/expenses/main.hlo -o "$work/expenses"
printf '125\n300\n' > "$work/input"
check 0 'entries: 2
total cents: 425
' '' "$work/expenses" "$work/input"
printf '125\nbad\n1000001\n' > "$work/input"
check 1 '' 'line 2: invalid integer
line 3: amount out of range
' "$work/expenses" "$work/input"
check 2 '' 'Usage: expenses INPUT
' "$work/expenses"
cp doc/cookbook/projects/expenses/amounts.hlo "$work/amounts.hlo"
mkdir "$work/nested"
sed 's@\./amounts.hlo@../amounts.hlo@' doc/cookbook/projects/expenses/main.hlo > "$work/nested/main.hlo"
./helio build "$work/nested/main.hlo" -o "$work/nested-expenses"
printf '125\n' > "$work/input"
check 0 'entries: 1
total cents: 125
' '' "$work/nested-expenses" "$work/input"
printf 'import io;\nimport "./amounts.hlo";\nfunc main() { io.println(amounts.in_range(5)); }\n' > "$work/private.hlo"
status=0
./helio emit-c "$work/private.hlo" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && grep -F "private member 'in_range'" "$work/err" > /dev/null || exit 1
printf 'PASS: cookbook interactive and multi-file projects\n'
