#!/bin/sh
set -eu
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-placement.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
export HELIO_REPORT_CC="${CC:-cc}"
"$HELIO_REPORT_CC" -std=c99 -Wall -Wextra -Werror -pedantic -Iruntime \
    -DHELIO_TEXT_REPORT -DHELIO_RUNTIME_SHARED "-DHELIO_ROOT=\"$PWD\"" \
    stage0/common.c stage0/seed_parser.c \
    stage0/checker.c stage0/codegen.c stage0/seed_compile.c stage0/driver.c \
    -o "$work/stage0" -lm

# Enable the same test-only report in the two hosted compilers.
cat >"$work/report-cc" <<'CC'
#!/bin/sh
for arg in "$@"; do
    case "$arg" in
        *stage0*)
            echo "FAIL: hosted compiler build linked stage0 support: $arg" >&2
            exit 97
            ;;
    esac
done
exec "$HELIO_REPORT_CC" -DHELIO_TEXT_REPORT "$@"
CC
chmod +x "$work/report-cc"
for stage in 1 2; do
    CC="$work/report-cc" "$work/stage$((stage - 1))" build build/compiler.hlo \
        -o "$work/stage$stage" --bootstrap-compiler 2>"$work/build.log" ||
        { cat "$work/build.log" >&2; exit 1; }
done

cat >"$work/input.hlo" <<'HLO'
import array;
import buffer;
import io;
@uses console func main() {
    arena m {
        val xs = array.alloc(m, 1, 0);
        val ys = array.alloc(m, 1, 1);
        val view1 = if true { array.slice(xs, 0, 1); } else { array.slice(ys, 0, 1); };
        val view2 = array.slice(view1, 0, 1);
        var current = array.slice(xs, 0, 1);
        for i in 0..2 {
            val previous = current;
            current = array.slice(ys, 0, 1);
            io.println(previous[0]);
        }
        val moved = xs;
        val bytes = buffer.new(m);
        val reserved = buffer.with_capacity(m, 8);
        val localArray = array.alloc(0, 0);
        val localBytes = buffer.new();
        val localReserved = buffer.with_capacity(8);
        io.println(view2[0]);
    }
}
func make() -> owned[int] { array.alloc(0, 0); }
func forward() -> owned[int] { make(); }
@uses console func local(n: int) {
    io.println("value $n");
    for i in 0..n {
        val values = array.alloc(1, i);
        val label = buffer.new();
        io.println("row $i");
    }
}
@uses console func tupleText() {
    val (label, count) = ("local " + "tuple", 1);
    io.println(label);
    io.println(count);
}
@uses console func tupleResult() -> string {
    val (word, count) = ("result " + "tuple", 2);
    io.println(count);
    word;
}
@uses console func tupleLoop() {
    var saved = "";
    var count = 0;
    for i in 0..2 {
        (saved, count) = ("row $i", i);
        val (_, n) = ("discard " + "text", i);
        io.println(saved);
        io.println(n);
    }
    io.println(count);
}
struct TupleHeld { text: string }
@uses console func tupleKeeper(value: string) {
    var row = TupleHeld { text: "" };
    row.text = value;
    io.println(row.text);
}
@uses console func tupleRetainCallee() {
    for i in 0..2 {
        val (label, count) = ("callee $i", i);
        tupleKeeper(label);
        io.println(count);
    }
}
@uses console func tupleRetainCollection() {
    var saved = ["", ""];
    for i in 0..2 {
        val (label, count) = ("collect $i", i);
        saved[i] = label;
        io.println(count);
    }
    io.println(saved[1]);
}
func textPair(n: int) -> (int, string) {
    return (n, "pair $n");
}
func textPairForward(n: int) -> (int, string) {
    return textPair(n);
}
@uses console func textPairLocal() {
    val (_, label) = textPair(7);
    io.println(label);
}
@uses console func textPairLoop() {
    for i in 0..2 {
        val (_, label) = textPairForward(i);
        io.println(label);
    }
}
func textReturnCopy(n: int) -> (int, string) {
    val (_, label) = textPairForward(n);
    return (n, label + "!");
}
HLO
for stage in 1 2; do
    "$work/stage$stage" emit-c "$work/input.hlo" >"$work/$stage.c" 2>"$work/$stage.report" ||
        { cat "$work/$stage.report" >&2; exit 1; }
    diff -u "$work/1.report" "$work/$stage.report"
    cmp "$work/1.c" "$work/$stage.c"
done
report="$work/1.report"
grep -Fq 'binding view2 (producer 6:24)' "$report"
grep -Fq 'binding view2 (producer 7:24)' "$report"
grep -Fq 'binding previous (producer 6:24)' "$report"
grep -Fq 'binding previous (producer 7:24)' "$report"
grep -Fq 'binding moved (producer 6:24)' "$report"
[ "$(grep -c 'explicit collection (arena argument)' "$report")" -eq 4 ]
[ "$(grep -c 'function collection (omitted arena)' "$report")" -eq 3 ]
[ "$(grep -c 'iteration collection (omitted arena)' "$report")" -eq 2 ]
[ "$(grep -c 'result collection (omitted arena)' "$report")" -eq 2 ]
grep -Fq 'function text (local use)' "$report"
grep -Fq 'iteration text (local use)' "$report"
grep -Eq '^tupleText:[0-9]+:[0-9]+ function text \(local use\)$' "$report"
grep -Eq '^tupleResult:[0-9]+:[0-9]+ function text \(local use\)$' "$report"
grep -Eq '^tupleLoop:[0-9]+:[0-9]+ function text \(local use\)$' "$report"
grep -Eq '^tupleLoop:[0-9]+:[0-9]+ iteration text \(local use\)$' "$report"
grep -Eq '^tupleRetainCallee:[0-9]+:[0-9]+ process text \(retained or unknown\)$' "$report"
grep -Eq '^tupleRetainCollection:[0-9]+:[0-9]+ process text \(retained or unknown\)$' "$report"
grep -Eq '^textPair:[0-9]+:[0-9]+ result text \(caller destination\)$' "$report"
grep -Eq '^textReturnCopy:[0-9]+:[0-9]+ result text \(caller destination\)$' "$report"
grep -Eq '^textPairLocal:[0-9]+:[0-9]+ function text \(local use\)$' "$report"
grep -Eq '^textPairLoop:[0-9]+:[0-9]+ iteration text \(local use\)$' "$report"

echo 'func main() -> int { 1 + 2; }' >"$work/arithmetic.hlo"
"$work/stage2" emit-c "$work/arithmetic.hlo" >"$work/arithmetic.c" 2>"$work/arithmetic.report"
test ! -s "$work/arithmetic.report"
if grep -q 'h_arena_init' "$work/arithmetic.c"; then
    echo 'unexpected arena in arithmetic-only program' >&2
    exit 1
fi
echo 'PASS: storage placement and producer reports agree across hosted Stages 1–2'
