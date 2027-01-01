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
printf 'import io;\nimport "./amounts.hlo";\n@uses console\nfunc main() { io.println(amounts.in_range(5)); }\n' > "$work/private.hlo"
status=0
./helio emit-c "$work/private.hlo" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && grep -F "private member 'in_range'" "$work/err" > /dev/null || exit 1

./helio build doc/examples/io/process_env.hlo -o "$work/process-env"
check 0 'greeting=none
empty-name=none
equals-name=none
' '' env -u HELIO_EXAMPLE_GREETING "$work/process-env"
check 0 'greeting=<hello world> len=11
empty-name=none
equals-name=none
' '' env HELIO_EXAMPLE_GREETING='hello world' "$work/process-env"
check 0 'greeting=<> len=0
empty-name=none
equals-name=none
' '' env HELIO_EXAMPLE_GREETING='' "$work/process-env"

./helio build doc/cookbook/projects/tic-tac-toe/main.hlo -o "$work/tic-tac-toe"
run_ttt() {
    printf '%b' "$1" > "$work/input"
    status=0
    "$work/tic-tac-toe" < "$work/input" > "$work/out" 2> "$work/err" || status=$?
    if [ "$status" -ne 0 ] || [ -s "$work/err" ]; then
        printf 'tic-tac-toe failed: status %s\n' "$status" >&2
        cat "$work/err" >&2
        exit 1
    fi
}
require_ttt() {
    grep -Fq -- "$1" "$work/out" || {
        printf 'tic-tac-toe missing output: %s\n' "$1" >&2
        cat "$work/out" >&2
        exit 1
    }
}
reject_ttt() {
    if grep -Fq -- "$1" "$work/out"; then
        printf 'tic-tac-toe unexpected output: %s\n' "$1" >&2
        cat "$work/out" >&2
        exit 1
    fi
}
count_ttt() {
    expected_count=$1
    pattern=$2
    actual_count=$(grep -Fc -- "$pattern" "$work/out" || true)
    [ "$actual_count" -eq "$expected_count" ] || {
        printf 'tic-tac-toe expected %s x %s, got %s\n' "$expected_count" "$pattern" "$actual_count" >&2
        cat "$work/out" >&2
        exit 1
    }
}

# Row win.
run_ttt '1\n4\n2\n5\n3\nn\n'
require_ttt ' X | X | X'
count_ttt 1 'Player X wins!'
reject_ttt 'Player O wins!'
reject_ttt "It's a draw!"
reject_ttt 'Input closed. Goodbye.'

# Column win.
run_ttt '1\n2\n4\n3\n7\nn\n'
count_ttt 1 'Player X wins!'
count_ttt 1 'Goodbye.'
reject_ttt "It's a draw!"
reject_ttt 'Input closed. Goodbye.'

# Diagonal win.
run_ttt '1\n2\n5\n3\n9\nn\n'
count_ttt 1 'Player X wins!'
require_ttt 'Goodbye.'
reject_ttt "It's a draw!"

# Draw.
run_ttt '1\n2\n3\n5\n6\n4\n8\n9\n7\nn\n'
count_ttt 1 "It's a draw!"
reject_ttt 'Player X wins!'
reject_ttt 'Player O wins!'
require_ttt 'Goodbye.'

# Reject invalid and occupied input without changing turns, then replay.
run_ttt 'abc\n0\n10\n1\n1\n4\n2\n4\n5\n3\nmaybe\ny\n3\n4\n5\n6\n7\nn\n'
count_ttt 3 'Invalid input. Enter a number from 1 to 9.'
count_ttt 1 'Square 1 is already taken.'
count_ttt 1 'Square 4 is already taken.'
count_ttt 1 'Please answer y or n.'
count_ttt 2 'Player X wins!'
count_ttt 2 'Play again? (y/n)'
count_ttt 2 ' 1 | 2 | 3'
require_ttt 'Goodbye.'
reject_ttt 'Input closed. Goodbye.'

# End of input before a move and at the replay prompt.
run_ttt '1\n'
count_ttt 1 'Input closed. Goodbye.'
reject_ttt 'Play again? (y/n)'
run_ttt '1\n2\n4\n3\n7\n'
count_ttt 1 'Player X wins!'
count_ttt 1 'Input closed. Goodbye.'

printf 'PASS: cookbook interactive and multi-file projects\n'
