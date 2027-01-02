#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
examples="$root/doc/examples"
compiler=${1:?path to compiler is required}
artifacts=${2:-}
suite=$(mktemp -d "${TMPDIR:-/tmp}/helio-suite.XXXXXX")
trap 'rm -rf -- "$suite"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

cc=${CC:-cc}
count=0

fail() {
    printf 'FAIL: %s\n' "$*" >&2
    if [ -f "$suite/stderr" ]; then cat "$suite/stderr" >&2; fi
    exit 1
}

pass() {
    count=$((count + 1))
    printf 'ok %02d - %s\n' "$count" "$1"
}

status_is() {
    expected_status=$1
    shift
    observed=0
    "$@" > "$suite/stdout" 2> "$suite/stderr" || observed=$?
    [ "$observed" -eq "$expected_status" ] ||
        fail "$* returned $observed, wanted $expected_status"
}

positive() {
    label=$1
    file=$2
    expected=$3
    exit_status=${4:-0}
    printf '%s' "$expected" > "$suite/expected"

    status_is 0 "$compiler" build "$file" -o "$suite/native output"
    [ ! -s "$suite/stdout" ] && [ ! -s "$suite/stderr" ] || fail "$label build produced output"
    status_is "$exit_status" "$suite/native output"
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] ||
        fail "$label native build output"

    status_is "$exit_status" "$compiler" run "$file"
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] ||
        fail "$label run output"

    status_is 0 "$compiler" emit-c "$file"
    [ ! -s "$suite/stderr" ] || fail "$label emit-c stderr"
    cp "$suite/stdout" "$suite/emitted.c"
    status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
        "$suite/emitted.c" -o "$suite/from-c" -lm
    status_is "$exit_status" "$suite/from-c"
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] ||
        fail "$label emitted C output"
    if [ -n "$artifacts" ]; then
        sed "s|$suite/|<fixture>/|g" "$suite/emitted.c" > "$artifacts/$label.raw"
    fi
    pass "$label"
}

negative() {
    label=$1
    source=$2
    location=$3
    message=$4
    excerpt=$5
    underline=$6
    printf '%s\n' "$source" > "$suite/bad.hlo"
    printf '%s:%s: error: %s\n%s\n%s\n' "$suite/bad.hlo" "$location" "$message" "$excerpt" "$underline" > "$suite/expected"
    status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/bad.hlo" -o "$suite/bad-output"
    [ ! -s "$suite/stdout" ] && cmp -s "$suite/expected" "$suite/stderr" ||
        fail "$label diagnostic differs from oracle"
    [ ! -e "$suite/bad-output" ] && [ ! -e "$suite/cc-invoked" ] ||
        fail "$label reached native compilation"
    if [ -n "$artifacts" ]; then
        sed '1s/^.*\/bad\.hlo:/bad.hlo:/' "$suite/stderr" > "$artifacts/$label.raw"
    fi
    pass "$label"
}

cat > "$suite/forbidden-cc" <<'PROGRAM'
#!/bin/sh
touch "$(dirname "$0")/cc-invoked"
exit 90
PROGRAM
chmod +x "$suite/forbidden-cc"

positive hello "$examples/basics/hello_world.hlo" 'Hello, Helio!
'
positive tuple-assignment "$examples/basics/tuple_assignment.hlo" '1
2
3
4
2
1
true
5
'
positive tuple-text-assignment "$examples/basics/tuple_text_assignment.hlo" 'start
1
ready 2!
3
sketch
draft
value pair 1/2
9
sketch: 4
3
'
positive multiple-returns "$examples/functions/multiple_returns.hlo" '4
5
true
3.5
0
1
false
3.5
1
true
'
positive text-return-shapes "$examples/functions/text_return_shapes.hlo" '4
true
ready 3
ready 0
ready 1
12
ready 11
ready 7
'
grep -q 'h_f_status(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_f_forward(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_f_forward(h_function_text,' "$suite/emitted.c" ||
    fail "text return shapes did not use caller and loop destinations"
source='func pair() -> (int, bool) { return (1, true); } func main() { val x = pair(); }'
negative tuple-call-scalar 'func pair() -> (int, bool) { return (1, true); } func main() { val x = pair(); }' 1:72 'multiple return call requires destructuring or return' 'func pair() -> (int, bool) { return (1, true); } func main() { val x = pair(); }' '                                                                       ^^^^'
source='func pair() -> (int, bool) { return (1, true); } func main() { val (a, (b, c)) = pair(); }'
negative tuple-call-shape 'func pair() -> (int, bool) { return (1, true); } func main() { val (a, (b, c)) = pair(); }' 1:72 'tuple shape mismatch' 'func pair() -> (int, bool) { return (1, true); } func main() { val (a, (b, c)) = pair(); }' '                                                                       ^'
source='import io;
func pair() -> (int, bool) { return (1, true); } func main() { io.println(pair()); }'
negative tuple-call-argument 'import io;
func pair() -> (int, bool) { return (1, true); } func main() { io.println(pair()); }' 2:75 'multiple return call requires destructuring or return' 'func pair() -> (int, bool) { return (1, true); } func main() { io.println(pair()); }' '                                                                          ^^^^'
source='func pair() -> (int, bool) { return (1, true); } func main() { pair(); }'
negative tuple-call-statement 'func pair() -> (int, bool) { return (1, true); } func main() { pair(); }' 1:64 'multiple return call requires destructuring or return' 'func pair() -> (int, bool) { return (1, true); } func main() { pair(); }' '                                                               ^^^^'
source='func bad() -> (int, bool) { return (1, 2); } func main() {}'
negative tuple-return-leaf 'func bad() -> (int, bool) { return (1, 2); } func main() {}' 1:40 'type mismatch: expected bool, got int' 'func bad() -> (int, bool) { return (1, 2); } func main() {}' '                                       ^'
source='func bad() -> int { return (1, 2); } func main() {}'
negative tuple-return-in-scalar 'func bad() -> int { return (1, 2); } func main() {}' 1:28 'tuple return requires a multiple return signature' 'func bad() -> int { return (1, 2); } func main() {}' '                           ^'
source='func bad() -> (int, [int; 2]) { return (1, [1, 2]); } func main() {}'
negative tuple-return-leaf-unsupported 'func bad() -> (int, [int; 2]) { return (1, [1, 2]); } func main() {}' 1:21 'multiple return leaves must be int, float, bool, or string' 'func bad() -> (int, [int; 2]) { return (1, [1, 2]); } func main() {}' '                    ^'
source='func bad() -> (int, string) { return (1, 2); } func main() {}'
negative tuple-return-text-leaf 'func bad() -> (int, string) { return (1, 2); } func main() {}' 1:42 'type mismatch: expected string, got int' 'func bad() -> (int, string) { return (1, 2); } func main() {}' '                                         ^'
source='func bad() -> (int, string) { arena scratch { return (1, "a" + "b"); } } func main() {}'
negative tuple-return-text-escape 'func bad() -> (int, string) { arena scratch { return (1, "a" + "b"); } } func main() {}' 1:62 'scoped value would escape its arena' 'func bad() -> (int, string) { arena scratch { return (1, "a" + "b"); } } func main() {}' '                                                             ^'
source='func bad() -> (int, string) { arena scratch { val (label, n) = ("a" + "b", 1); return (n, label); } } func main() {}'
negative tuple-return-text-declaration-escape 'func bad() -> (int, string) { arena scratch { val (label, n) = ("a" + "b", 1); return (n, label); } } func main() {}' 1:91 'scoped value would escape its arena' 'func bad() -> (int, string) { arena scratch { val (label, n) = ("a" + "b", 1); return (n, label); } } func main() {}' '                                                                                          ^^^^^'
source='func bad(m: arena) -> (int, string) in m { return (1, "a" + "b"); } func main() {}'
negative tuple-return-text-in-clause 'func bad(m: arena) -> (int, string) in m { return (1, "a" + "b"); } func main() {}' 1:6 'only arena-backed or temporary string return types may use an in clause' 'func bad(m: arena) -> (int, string) in m { return (1, "a" + "b"); } func main() {}' '     ^^^'
source='func pair() -> (int, string) { return (1, "x"); } func bad() -> (string, int) { return pair(); } func main() {}'
negative tuple-return-text-shape 'func pair() -> (int, string) { return (1, "x"); } func bad() -> (string, int) { return pair(); } func main() {}' 1:88 'tuple return shape mismatch: expected (string, int), got (int, string)' 'func pair() -> (int, string) { return (1, "x"); } func bad() -> (string, int) { return pair(); } func main() {}' '                                                                                       ^^^^'
source='import io;
func bad() -> (int, bool) { io.println(1); } func main() {}'
negative tuple-missing-return 'import io;
func bad() -> (int, bool) { io.println(1); } func main() {}' 2:6 'missing return value' 'func bad() -> (int, bool) { io.println(1); } func main() {}' '     ^^^'
source='func pair() -> (int, bool) { return (1, true); } func bad() -> (bool, int) { return pair(); } func main() {}'
negative tuple-forward-shape 'func pair() -> (int, bool) { return (1, true); } func bad() -> (bool, int) { return pair(); } func main() {}' 1:85 'tuple return shape mismatch: expected (bool, int), got (int, bool)' 'func pair() -> (int, bool) { return (1, true); } func bad() -> (bool, int) { return pair(); } func main() {}' '                                                                                    ^^^^'
source='func main() { val (a, b) = (1, (2, 3)); }'
negative tuple-shape 'func main() { val (a, b) = (1, (2, 3)); }' 1:23 'tuple shape mismatch' 'func main() { val (a, b) = (1, (2, 3)); }' '                      ^'
source='func main() { val (a, a) = (1, 2); }'
negative tuple-duplicate 'func main() { val (a, a) = (1, 2); }' 1:23 'duplicate binding' 'func main() { val (a, a) = (1, 2); }' '                      ^'
source='func main() { val (a, b) = (1, 2); (a, b) = (2, 1); }'
negative tuple-immutable 'func main() { val (a, b) = (1, 2); (a, b) = (2, 1); }' 1:37 'cannot assign to val binding' 'func main() { val (a, b) = (1, 2); (a, b) = (2, 1); }' '                                    ^'
source='func main() { var (a, b) = (1, true); (a, b) = (2, 3); }'
negative tuple-leaf-type 'func main() { var (a, b) = (1, true); (a, b) = (2, 3); }' 1:52 'type mismatch: expected bool, got int' 'func main() { var (a, b) = (1, true); (a, b) = (2, 3); }' '                                                   ^'
source='func main() { val (xs, n) = ([1, 2], 1); }'
negative tuple-leaf-unsupported 'func main() { val (xs, n) = ([1, 2], 1); }' 1:30 'tuple assignment requires int, float, bool, or string leaves' 'func main() { val (xs, n) = ([1, 2], 1); }' '                             ^'
source='func main() { var (label, n) = ("x", 1); (label, n) = (2, 1); }'
negative tuple-text-type 'func main() { var (label, n) = ("x", 1); (label, n) = (2, 1); }' 1:56 'type mismatch: expected string, got int' 'func main() { var (label, n) = ("x", 1); (label, n) = (2, 1); }' '                                                       ^'
source='func main() { var name = ""; var n = 0; arena scratch { (name, n) = ("a" + "b", 1); } }'
negative tuple-text-escape 'func main() { var name = ""; var n = 0; arena scratch { (name, n) = ("a" + "b", 1); } }' 1:74 'scoped value would escape its arena' 'func main() { var name = ""; var n = 0; arena scratch { (name, n) = ("a" + "b", 1); } }' '                                                                         ^'
source='func bad() -> string { arena scratch { val (s, n) = ("a" + "b", 1); return s; } } func main() {}'
negative tuple-text-declaration-escape 'func bad() -> string { arena scratch { val (s, n) = ("a" + "b", 1); return s; } } func main() {}' 1:76 'scoped value would escape its arena' 'func bad() -> string { arena scratch { val (s, n) = ("a" + "b", 1); return s; } } func main() {}' '                                                                           ^'
source='func main() { val (x, y) = ("${1 /*", 2); }'
negative tuple-interpolation-unterminated-block-comment 'func main() { val (x, y) = ("${1 /*", 2); }' 1:34 'unterminated block comment' 'func main() { val (x, y) = ("${1 /*", 2); }' '                                 ^^'
positive fib "$examples/functions/recursive_fibonacci.hlo" '55
'
positive generic-functions "$examples/functions/generic_identity.hlo" '42
hello
true
7
2
3
'
positive generic-nested-types "$examples/functions/generic_nested_types.hlo" '4
yes
9
6
true
8
z
'
positive generic-value-structs "$examples/aggregates/generic_value_structs.hlo" '12
blue
3
5
7
red
2
'
positive generic-explicit-defaults "$examples/functions/generic_explicit_defaults.hlo" '7
9
12
7
7
blue
'
positive generic-owner "$examples/functions/generic_owner.hlo" '42
2
1
'
negative generic-repeated-type 'func same[T](a: T, b: T) -> T { a; }
func main() { same(1, "x"); }' 2:23 'type mismatch: expected T, got string' 'func main() { same(1, "x"); }' '                      ^^^'
negative generic-explicit-mismatch 'import io;
func first[T](value: T) -> T { value; }
func main() { io.println(first[string](1)); }' 3:40 'type mismatch: expected T, got int' 'func main() { io.println(first[string](1)); }' '                                       ^'
negative generic-uninferred 'import io;
func seven[T]() -> T { 7; }
func main() { io.println(seven()); }' 3:26 'cannot infer type argument '"'"'T'"'"'' 'func main() { io.println(seven()); }' '                         ^^^^^'
negative generic-return-only-specialization 'import io;
func one[T]() -> T { 1; }
func main() { io.println(one[int]()); io.println(one[float]()); }' 2:22 'type mismatch: expected float, got int' 'func one[T]() -> T { 1; }' '                     ^'
negative generic-function-arity 'func first[T](value: T) -> T { value; }
func main() { first[int, string](1); }' 2:15 'wrong number of function type arguments: expected at most 1, got 2' 'func main() { first[int, string](1); }' '              ^^^^^'
negative generic-owner-reuse 'import arena;
func identity[T](value: T) -> T { value; }
func main() { val owner = arena.new(); val moved = identity(owner); arena.destroy(owner); }' 3:83 'use of moved arena owner '"'"'owner'"'"'' 'func main() { val owner = arena.new(); val moved = identity(owner); arena.destroy(owner); }' '                                                                                  ^^^^^'
negative generic-scoped-reuse 'import array;
import io;
func length[T](value: T) -> int { value.len; }
func main() { arena scratch { val xs = array.alloc(scratch, 1, 0); io.println(length(xs)); io.println(xs.len); } }' 4:103 'use of moved owned handle '"'"'xs'"'"'' 'func main() { arena scratch { val xs = array.alloc(scratch, 1, 0); io.println(length(xs)); io.println(xs.len); } }' '                                                                                                      ^^'
negative generic-owned-argument 'import array;
func identity[T](value: T) -> T { value; }
func main() { arena scratch { val xs = array.alloc(scratch, 1, 0); identity(xs); } }' 3:68 'generic type argument cannot escape its arena' 'func main() { arena scratch { val xs = array.alloc(scratch, 1, 0); identity(xs); } }' '                                                                   ^^^^^^^^'
negative generic-nested-mismatch 'func both[T](a: option[T], b: option[T]) -> bool { true; }
func main() { both(tag option[int].some(1), tag option[string].some("x")); }' 2:64 'type mismatch: expected option[T], got option[string]' 'func main() { both(tag option[int].some(1), tag option[string].some("x")); }' '                                                               ^^^^'
negative generic-struct-arity 'struct Box[T] { value: T; }
func main() { val box = Box[int, string] { value: 1 }; }' 2:25 'wrong number of type arguments: expected 1, got 2' 'func main() { val box = Box[int, string] { value: 1 }; }' '                        ^^^'
negative generic-struct-owned 'struct Box[T] { value: T; }
func main() { val x: Box[owned[int]] = 0; }' 2:22 'generic struct type argument must be an unscoped value type or associated handle' 'func main() { val x: Box[owned[int]] = 0; }' '                     ^^^'

cat > "$suite/generic-contextual-constructors.hlo" <<'PROGRAM'
import io;
func keep_result[T](value: result[T, string]) -> result[T, string] { value; }
func keep_option[T](value: option[T]) -> option[T] { value; }
func keep_nested[T](value: result[option[T], string]) -> result[option[T], string] { value; }
@uses console
func main() {
    val kept_result = keep_result[int](ok(9));
    match kept_result { ok(n) { io.println(n); } err(e) { io.println(e); } }
    val failed_result = keep_result[int](err("no"));
    match failed_result { ok(n) { io.println(n); } err(e) { io.println(e); } }
    val kept_option = keep_option[string](some("yes"));
    match kept_option { some(v) { io.println(v); } none { io.println("missing"); } }
    val empty_option = keep_option[int](none());
    match empty_option { some(n) { io.println(n); } none { io.println("empty"); } }
    val nested = keep_nested[int](ok(some(4)));
    match nested {
        ok(inner) { match inner { some(n) { io.println(n); } none { io.println("empty"); } } }
        err(e) { io.println(e); }
    }
}
PROGRAM
positive generic-contextual-constructors "$suite/generic-contextual-constructors.hlo" '9
no
yes
empty
4
'
negative generic-contextual-result-payload 'func keep[T](value: result[T, string]) -> result[T, string] { value; }
func main() { keep[int](ok("wrong")); }' 2:28 'type mismatch: expected int, got string' 'func main() { keep[int](ok("wrong")); }' '                           ^^^^^^^'
negative generic-contextual-option-payload 'func keep[T](value: option[T]) -> option[T] { value; }
func main() { keep[int](some("wrong")); }' 2:30 'type mismatch: expected int, got string' 'func main() { keep[int](some("wrong")); }' '                             ^^^^^^^'
positive aggregates "$examples/aggregates/array_of_structs.hlo" '15
'
positive length-independent-arrays "$examples/aggregates/length_independent_parameters.hlo" '6
150
'
positive float-limits "$examples/basics/float_limits.hlo" 'true
true
'
cat > "$suite/float-literal-boundaries.hlo" <<'PROGRAM'
import io;
import text;
@uses console
func main() {
    io.println(1.7976931348623157e308 > 0.0);
    io.println(1.7976931348623158e308 == 1.7976931348623157e308);
    io.println(4.9406564584124654e-324 > 0.0);
    io.println(5e-324 > 0.0);
    io.println(1e-323 > 5e-324);
    io.println(2.225073858507201e-308 > 0.0);
    io.println(2.2250738585072014e-308 > 2.225073858507201e-308);
    io.println(0e-9999 == 0.0);
    match "5e-324".parse_float { some(value) { io.println("some"); } none { io.println("none"); } }
    match "1e-400".parse_float { some(value) { io.println("some"); } none { io.println("none"); } }
    match "1.7976931348623157e308".parse_float {
        some(value) { io.println(value == 1.7976931348623157e308); }
        none { io.println("none"); }
    }
}
PROGRAM
positive float-literal-boundaries "$suite/float-literal-boundaries.hlo" 'true
true
true
true
true
true
true
true
none
none
true
'
cat > "$suite/float-literal-runtime.c" <<'PROGRAM'
#include "helio_rt.h"

int main(void) {
    const char input[] = "1.5e2junk";
    if (h_float_literal_value(h_string(input, 3)) != 1.5) return 1;
    if (h_float_literal_value(h_string(input, 5)) != 150.0) return 2;
    if (h_float_literal_flags(h_string(input, 3)) !=
        (H_FLOAT_LITERAL_FINITE | H_FLOAT_LITERAL_NONZERO)) return 3;
    if (h_float_literal_flags(h_string("1e-400", 6)) !=
        (H_FLOAT_LITERAL_FINITE | H_FLOAT_LITERAL_ERANGE)) return 4;
    if (h_float_literal_flags(h_string("1e309", 5)) !=
        (H_FLOAT_LITERAL_ERANGE | H_FLOAT_LITERAL_NONZERO)) return 5;
    int64_t subnormal = h_float_literal_flags(h_string("5e-324", 6));
    if (subnormal != (H_FLOAT_LITERAL_FINITE | H_FLOAT_LITERAL_NONZERO) &&
        subnormal != (H_FLOAT_LITERAL_FINITE | H_FLOAT_LITERAL_ERANGE | H_FLOAT_LITERAL_NONZERO))
        return 6;
    return 0;
}
PROGRAM
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/float-literal-runtime.c" -o "$suite/float-literal-runtime" -lm
status_is 0 "$suite/float-literal-runtime"
pass float-literal-runtime-bounds
positive integer-limits "$examples/basics/integer_limits.hlo" '-9223372036854775808
9223372036854775807
'
positive primitive-values-and-scopes "$examples/basics/primitive_values_and_scopes.hlo" 'inner count: 1
3 items at rate 12
true
false
'
positive operators-and-short-circuiting "$examples/basics/operators_and_short_circuiting.hlo" 'total: 17, quotient: 3, remainder: 2
float arithmetic: -0.5
comparisons: true, true, true, true
equality: true, true, true
false
true
right operand evaluated
true
'
cat > "$suite/numeric-utilities.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() {
    val whole = math.to_int(3.9);
    val decimal = math.to_float(whole);
    io.println("$whole / $decimal");
    io.println(~0);
    io.println((5 & 3) | (8 ^ 1));
    io.println(1 << 4);
    io.println(-16 >> 2);
    io.println(1 + 2 << 3 == 24);
}
PROGRAM
positive numeric-utilities "$suite/numeric-utilities.hlo" '3 / 3
-1
9
16
-4
true
'
negative bitwise-float 'import io;
func main() { io.println(1.0 & 1.0); }' 2:30 'bitwise operators require int operands' 'func main() { io.println(1.0 & 1.0); }' '                             ^'
negative integer-conversion-argument 'import io;
import math;
func main() { io.println(math.to_int(1)); }' 3:38 'type mismatch: expected float, got int' 'func main() { io.println(math.to_int(1)); }' '                                     ^'
cat > "$suite/invalid-shift.hlo" <<'PROGRAM'
import io;
@uses console
func main() { io.println(1 << 64); }
PROGRAM
status_is 0 "$compiler" build "$suite/invalid-shift.hlo" -o "$suite/invalid-shift"
status_is 1 "$suite/invalid-shift"
grep -F 'integer overflow or invalid shift count' "$suite/stderr" >/dev/null || fail 'invalid shift trap'
pass invalid-shift-trap
cat > "$suite/invalid-conversion.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() { io.println(math.to_int(9223372036854775808.0)); }
PROGRAM
status_is 0 "$compiler" build "$suite/invalid-conversion.hlo" -o "$suite/invalid-conversion"
status_is 1 "$suite/invalid-conversion"
grep -F 'numeric conversion out of range' "$suite/stderr" >/dev/null || fail 'invalid conversion trap'
pass invalid-conversion-trap
positive line-and-block-comments "$examples/basics/line_and_block_comments.hlo" '4
// and /* */ are ordinary text inside a string
'
positive string-operations-and-interpolation "$examples/basics/string_operations_and_interpolation.hlo" 'Order: notebook
3 copies of "notebook" at $2.5 each. In stock: true
$item is literal here; \ is one backslash.
byte order: true, equal: true
embedded NUL is part of the string: true
'"$(printf 'one\ttwo\nthree\r')
"
positive text-inspection-and-parsing "$examples/basics/text_inspection_and_parsing.hlo" 'bytes: 3
middle byte: 0
tail bytes: 2
invalid slice
int: -42
not an int
float: 125
not a float
'
positive parsing-extensions "$examples/basics/parsing_extensions.hlo" '12
134
0.45000000000000001
287.89999999999998
invalid
12
once
7
66
invalid
ell
invalid
ell
once
7
once
55
'
positive zero-argument-receivers "$examples/basics/zero_argument_receivers.hlo" '42
3.5
99
98
2
2
5
5
0
5
true
hello
0
65
1
3.5
7
3
2.5
3
2
1
84
'
positive if-statements-and-expressions "$examples/control-flow/if_statements_and_expressions.hlo" 'cool
bring a jacket
nonzero reading
'
positive conditional-expression-evaluation "$examples/control-flow/conditional_expression_evaluation.hlo" 'first
second
selected second
20
0
7
'
positive condition-loops-and-loop-control "$examples/control-flow/condition_loops_and_loop_control.hlo" '1
3
5
stopped at 7
'
positive half-open-range-loops "$examples/control-flow/half_open_range_loops.hlo" '2
3
4
done
'
positive explicit-and-final-expression-returns "$examples/functions/explicit_and_final_expression_returns.hlo" '6
'
positive named-and-default-arguments "$examples/functions/named_and_default_arguments.hlo" 'world (3)
Helio (2)
recipe (5)
evaluated tea
evaluated cake
cake and tea
2
'
positive fixed-arrays-and-value-copies "$examples/aggregates/fixed_arrays_and_value_copies.hlo" 'before: 4, after: 9, length: 3
10
'
positive struct-fields-and-value-copies "$examples/aggregates/struct_fields_and_value_copies.hlo" 'before: (1, 2)
after: (6, 2)
'
positive fieldless-enums "$examples/aggregates/fieldless_enums.hlo" 'end
identifier
integer
symbol
true
true
true
false
'
grep -q 'typedef enum {' "$suite/emitted.c" &&
    grep -q 'H_ENUM_' "$suite/emitted.c" &&
    grep -q '} h_enum_' "$suite/emitted.c" ||
    fail "fieldless enums did not use a dedicated C99 enum representation"
pass enum-c99-representation
cat > "$suite/single-case-enum-match.hlo" <<'PROGRAM'
import io;

enum One { only }

@uses console
func subject(n: int) -> One {
    io.println("subject $n");
    One.only;
}

@uses console
func main() {
    match One.only { One.only {} }
    val chosen = match subject(1) {
        One.only { io.println("value arm"); 7; }
    };
    io.println(chosen);
    match subject(2) {
        One.only {
            io.println("nested");
            match subject(3) { One.only { io.println("inner"); } }
        }
    }
}
PROGRAM
positive single-case-enum-match "$suite/single-case-enum-match.hlo" 'subject 1
value arm
7
subject 2
nested
subject 3
inner
'
positive lexical-and-owned-arenas "$examples/memory/lexical-and-owned-arenas.hlo" 'Day 1: 12
Day 2: 30
'
positive arena-owner-struct "$examples/memory/arena-owner-struct.hlo" '42
7
3
'
cat > "$suite/owner-struct-exits.hlo" <<'PROGRAM'
import arena;
import array;
import buffer;
import io;
struct Batch { values: owned[int] in store, store: arena_owner, label: owned[buffer] in store }
func fill(m: arena, n: int) -> owned[int] in m { array.alloc(m, 2, n); }
func make(n: int) -> Batch {
    val pool = arena.new();
    arena m in pool {
        var name = buffer.new(m);
        buffer.append(name, "batch");
        return Batch { store: pool, values: fill(m, n), label: name };
    }
}
func consume(b: Batch, n: int) -> int { b.values[0] + n; }
func early() -> int {
    consume(make(0), tag option[int].none()? else return 17);
}
@uses console
func main() {
    var current = make(3);
    val later = make(4);
    current = make(5);
    io.println(buffer.string(later.label));
    io.println(later.values[1]);
    val moved = if true { current; } else { make(6); };
    io.println(consume(moved, 4));
    io.println(early());
    make(7);
}
PROGRAM
positive owner-struct-exits "$suite/owner-struct-exits.hlo" 'batch
4
9
17
'
# Check before atexit can hide a missed scope teardown.
sed '/^    h_f_main();/a\
    if (h_arenas) return 125;
' "$suite/emitted.c" > "$suite/check-owner-cleanup.c"
grep -q "if (h_arenas) return 125;" "$suite/check-owner-cleanup.c" || fail "missing owner cleanup assertion"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/check-owner-cleanup.c" -o "$suite/check-owner-cleanup" -lm
status_is 0 "$suite/check-owner-cleanup"
pass owner-struct-cleanup
positive function-text "$examples/memory/function-text.hlo" 'Processing 7
Finished 7
'
[ "$(grep -c 'h_arena_init()' "$suite/emitted.c")" -eq 1 ] &&
    [ "$(grep -c 'h_interpolate_in(h_function_text,' "$suite/emitted.c")" -eq 2 ] &&
    [ "$(grep -c 'h_arena_destroy(h_function_text);' "$suite/emitted.c")" -eq 1 ] ||
    fail "direct prints must share one arena with no arena in main"

cat > "$suite/text-exits.hlo" <<'PROGRAM'
import io;
@uses console
func count(n: int) -> int {
    io.println("down $n");
    if n == 0 { return 0; }
    count(n - 1) + 1;
}
@uses console
func attempt(value: option[int]) -> option[int] {
    io.println("try ${1}");
    arena inner {
        io.println("inner ${2}");
        val n = value?;
        return tag option[int].some(n);
    }
}
@uses console
func main() {
    io.println(count(2));
    attempt(tag option[int].none());
    attempt(tag option[int].some(4));
}
PROGRAM
positive function-text-exits "$suite/text-exits.hlo" 'down 2
down 1
down 0
2
try 1
inner 2
try 1
inner 2
'
check_text_cleanup() {
    # Observe both allocation lists before the runtime's atexit handler runs.
    sed '/^    h_f_main();/a\
    if (h_arenas || h_allocations) return 125;
' "$suite/emitted.c" > "$suite/check-text.c"
    grep -q 'if (h_arenas || h_allocations)' "$suite/check-text.c" || fail "missing text cleanup assertion"
    status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
        "$suite/check-text.c" -o "$suite/check-text" -lm
    status_is 0 "$suite/check-text"
}
check_text_cleanup
pass function-text-cleanup

cat > "$suite/text-mixed.hlo" <<'PROGRAM'
import arena;
import io;
@uses console
func show(dest: arena) {
    io.println("cap ${3}");
}
@uses console
func create(n: int) -> string {
    io.println("start $n");
    "saved $n";
}
@uses console
func main() {
    val saved = create(4);
    io.println("outside ${1}");
    arena outer {
        arena inner {
            io.println("inside ${2}");
            arena.relocate(inner, outer);
        }
        show(outer);
    }
    val pool = arena.new();
    arena borrow in pool {
        io.println("borrow ${4}");
    }
    io.println(saved);
    for i in 0..2 { io.println("loop $i"); }
    io.println("end ${5}");
}
PROGRAM
positive function-text-mixed "$suite/text-mixed.hlo" 'start 4
outside 1
inside 2
cap 3
borrow 4
saved 4
loop 0
loop 1
end 5
'
for destination in dest inner borrow; do
    grep -q "h_interpolate_in(h_v_${destination}_" "$suite/emitted.c" ||
        fail "lost explicit text destination $destination"
done
[ "$(grep -c 'h_interpolate_in(h_function_text,' "$suite/emitted.c")" -eq 3 ] &&
    [ "$(grep -c 'h_interpolate_in(h_iteration_' "$suite/emitted.c")" -eq 1 ] &&
    [ "$(grep -c 'h_interpolate_in(h_result_text,' "$suite/emitted.c")" -eq 1 ] ||
    fail "returned and loop text must use different storage"

cat > "$suite/text-unmarked.hlo" <<'PROGRAM'
import io;
func add(n: int) -> int { n + 1; }
@uses console
func main() {
    val saved = "value 2";
    io.println(saved);
    io.print("print "); io.print(add(2));
    for i in 0..1 { io.print("loop "); io.println(i); }
}
PROGRAM
positive function-text-unmarked "$suite/text-unmarked.hlo" 'value 2
print 3loop 0
'
if grep -q 'h_arena_init()' "$suite/emitted.c"; then fail "unmarked function gained an arena"; fi

cat > "$suite/text-local.hlo" <<'PROGRAM'
import io;
import text;
func inspect(text: string) -> int { text.len; }
func echo(text: string) -> string { text; }
@uses console
func render(flag: bool) {
    val start = "ab" + "cd";
    var label = if flag { "first $start"; } else { "last " + start; };
    label += "!";
    val piece = text.slice(echo(label), 0, 3);
    val prefix = match piece { some(x) { x; } none { "empty"; } };
    io.println("$prefix ${inspect(label)}");
    io.println((start + "x") == "abcdx");
}
@uses console
func main() {
    render(true);
    render(false);
}
PROGRAM
positive text-local "$suite/text-local.hlo" 'fir 11
true
las 10
true
'
# Neither arm, the slice, nor the user calls should require process storage.
if grep -Eq 'h_(concat|interpolate)\(' "$suite/emitted.c"; then fail "local text escaped"; fi
check_text_cleanup
pass text-local-cleanup

cat > "$suite/text-tuple-local.hlo" <<'PROGRAM'
import io;
func greet(n: int) -> string { "hi $n"; }
func forward() -> string {
    val (word, count) = (greet(2) + "!", 3);
    word;
}
@uses console
func main() {
    io.println(forward());
    val (greeting, extra) = (greet(5), 6);
    io.println(greeting);
    io.println(extra);
    var saved = "";
    var count = 0;
    for i in 0..2 {
        (saved, count) = ("row $i", i);
        io.println(saved);
    }
    io.println(saved);
    io.println(count);
    arena scratch {
        val (label, n) = ("local " + "text", 4);
        io.println(label);
        io.println(n);
    }
    for i in 0..2 {
        val (_, n) = ("discard " + "text", i);
        io.println(n);
    }
}
PROGRAM
positive text-tuple-local "$suite/text-tuple-local.hlo" 'hi 2!
hi 5
6
row 0
row 1
row 1
1
local text
4
0
1
'
grep -q 'h_concat_in(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_concat_in(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_concat_in(h_v_scratch_' "$suite/emitted.c" &&
    [ "$(grep -c 'h_interpolate_in(h_result_text,' "$suite/emitted.c")" -eq 1 ] ||
    fail "tuple text did not use the expected storage destinations"
if grep -Eq 'h_(concat|interpolate)\(' "$suite/emitted.c"; then
    fail "local tuple text escaped to process storage"
fi
check_text_cleanup
pass text-tuple-cleanup

cat > "$suite/text-tuple-retain.hlo" <<'PROGRAM'
import array;
import io;
struct Row { text: string }
@uses console
func remember(value: string) {
    var row = Row { text: "" };
    row.text = value;
    io.println(row.text);
}
@uses console
func fill(rows: owned[string], n: int) {
    var copy = rows;
    for i in 0..n {
        val (label, count) = ("row $i!", i);
        remember(label);
        copy[i] = label;
        io.println(count);
    }
}
@uses console
func main() {
    var held = ["", ""];
    for i in 0..2 {
        val (label, count) = ("held $i", i);
        held[i] = label;
    }
    io.println(held[0]);
    io.println(held[1]);
    var rows = array.alloc(2, "");
    val view = array.slice(rows, 0, 2);
    fill(rows, 2);
    io.println(view[0]);
    io.println(view[1]);
}
PROGRAM
positive text-tuple-retain "$suite/text-tuple-retain.hlo" 'held 0
held 1
row 0!
0
row 1!
1
row 0!
row 1!
'
[ "$(grep -c '= h_interpolate(' "$suite/emitted.c")" -eq 2 ] &&
    ! grep -q 'h_interpolate_in' "$suite/emitted.c" &&
    grep -q 'h_result_copy(.*\.arena' "$suite/emitted.c" ||
    fail "retained tuple text did not use process storage and collection copies"

cat > "$suite/text-tuple-retain-explicit.hlo" <<'PROGRAM'
import array;
import io;
func place(rows: owned[string], value: string) {
    var copy = rows;
    copy[0] = value;
}
@uses console
func main() {
    var saved = array.alloc(1, "");
    val view = array.slice(saved, 0, 1);
    arena outer {
        var filled = array.alloc(outer, 0, "");
        arena inner {
            val (label, count) = ("inner ${3}", 3);
            place(saved, label);
            filled = array.alloc(outer, 1, label);
        }
        io.println(filled[0]);
    }
    io.println(view[0]);
}
PROGRAM
positive text-tuple-retain-explicit "$suite/text-tuple-retain-explicit.hlo" 'inner 3
inner 3
'
grep -q 'h_interpolate_in(h_v_inner_' "$suite/emitted.c" &&
    grep -q 'h_result_copy(h_tmp_[0-9]*\.arena' "$suite/emitted.c" &&
    grep -q 'h_arena_fill' "$suite/emitted.c" ||
    fail "retained explicit tuple text was not copied into its collection"

cat > "$suite/text-return-storage.hlo" <<'PROGRAM'
import array;
import io;
struct Row { text: string }
func pair(n: int) -> (int, string) {
    return (n, "row $n");
}
func echo(n: int, text: string) -> (int, string) {
    return (n, text);
}
func forward(n: int) -> (int, string) {
    return pair(n);
}
func relay(n: int) -> (int, string) {
    return forward(n);
}
func alias(n: int) -> (int, string) {
    val (_, label) = pair(n);
    return echo(n, label);
}
@uses console
func keep(value: string) {
    var row = Row { text: "" };
    row.text = value;
    io.println("kept ${row.text}");
}
@uses console
func main() {
    val (count, label) = forward(2);
    io.println(count);
    io.println(label);
    val (a, copied) = alias(3);
    io.println(a);
    io.println(copied);
    val (relay_n, relay_label) = relay(4);
    io.println(relay_n);
    io.println(relay_label);
    var (saved_n, saved_label) = (0, "");
    for i in 0..2 {
        val (n, local) = pair(i);
        io.println(local);
        (saved_n, saved_label) = forward(i + 10);
    }
    io.println(saved_n);
    io.println(saved_label);
    var rows = array.alloc(1, "");
    for i in 0..2 {
        val (_, label) = pair(i + 20);
        rows[0] = label;
    }
    io.println(rows[0]);
    val (kept_n, retained) = pair(5);
    keep(retained);
    io.println(kept_n);
    val (_, _) = pair(9);
}
PROGRAM
positive text-return-storage "$suite/text-return-storage.hlo" '2
row 2
3
row 3
4
row 4
row 0
row 1
11
row 11
row 21
kept row 5
5
'
grep -q 'h_f_forward(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_f_pair(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_f_forward(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_f_pair(NULL,' "$suite/emitted.c" &&
    grep -q 'h_f_echo(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_result_copy(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_result_copy(h_tmp_[0-9]*\.arena' "$suite/emitted.c" ||
    fail "text return forwarding, copying or caller storage placement"

cat > "$suite/text-return-cleanup.hlo" <<'PROGRAM'
import io;
func pair(n: int) -> (int, string) {
    return (n, "temp $n");
}
func forward(n: int) -> (int, string) {
    return pair(n);
}
@uses console
func main() {
    for i in 0..3 {
        val (_, label) = forward(i);
        io.println(label);
    }
    val (n, value) = pair(8);
    io.println(n);
    io.println(value);
}
PROGRAM
positive text-return-local "$suite/text-return-cleanup.hlo" 'temp 0
temp 1
temp 2
8
temp 8
'
grep -q 'h_f_pair(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_f_forward(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_f_pair(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_result_text,' "$suite/emitted.c" ||
    fail "text return cleanup destinations"
if grep -Eq 'h_(concat|interpolate)\(' "$suite/emitted.c"; then
    fail "local tuple return text escaped to process storage"
fi
check_text_cleanup
pass text-return-cleanup

cat > "$suite/text-escape.hlo" <<'PROGRAM'
import io;
import text;
struct Row { name: string }
func echo(text: string) -> string { text; }
func select(flag: bool) -> option[string] {
    var value = "left" + "!";
    if flag { value = "right ${1}"; }
    val alias = echo(value);
    text.slice(alias, 0, 4);
}
func row(n: int) -> Row {
    val part = "item $n";
    Row { name: part + "!" };
}
func extend() -> string {
    var value = "x" + "y";
    value += "z";
    value;
}
@uses console
func main() {
    val a = select(false);
    val b = select(true);
    val r = row(7);
    val text = extend();
    match a { some(x) { io.println(x); } none {} }
    match b { some(x) { io.println(x); } none {} }
    io.println(r.name);
    io.println(text);
}
PROGRAM
positive text-escape "$suite/text-escape.hlo" 'left
righ
item 7!
xyz
'
[ "$(grep -c 'h_concat_in(h_function_text,' "$suite/emitted.c")" -eq 3 ] &&
    [ "$(grep -c 'h_concat_in(h_result_text,' "$suite/emitted.c")" -eq 1 ] &&
    [ "$(grep -c 'h_interpolate_in(h_function_text,' "$suite/emitted.c")" -eq 2 ] ||
    fail "slice, aggregate, or compound assignment lifetime"
check_text_cleanup

cat > "$suite/text-retain.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
func keep(m: arena, text: string) -> owned[string] in m {
    array.alloc(m, 1, text);
}
func send(m: arena) -> owned[string] in m {
    val copy = buffer.new(m);
    buffer.append(copy, "retained");
    keep(m, buffer.string(copy));
}
@uses console
func main() {
    arena m {
        val saved = send(m);
        io.println(saved[0]);
    }
}
PROGRAM
positive text-retain "$suite/text-retain.hlo" 'retained
'
grep -q 'h_buffer_string(' "$suite/emitted.c" || fail "callee retains snapshot through alloc"

cat > "$suite/text-io.hlo" <<'PROGRAM'
import buffer;
import io;
import process;
func snapshot() -> string {
    arena scratch {
        val data = buffer.new(scratch);
        buffer.append(data, "saved");
        return buffer.string(data);
    }
}
@uses console, filesystem, process
func main() {
    var local = "";
    arena scratch {
        val data = buffer.new(scratch);
        buffer.append(data, "local");
        local = buffer.string(data);
        buffer.clear(data);
    }
    io.println(local);
    io.println(snapshot());
    val path = process.arg_at(0);
    val bytes = io.read_file(path);
    io.println(bytes.len);
    val file = io.file_open_read(path);
    val line = io.file_read_line(file);
    io.file_close(file);
    match line { some(s) { io.println(s.len); } none { io.println(0); } }
    val input = io.read_line();
    match input { some(s) { io.println(s.len); } none { io.println(0); } }
}
PROGRAM
status_is 0 "$compiler" emit-c "$suite/text-io.hlo"
cp "$suite/stdout" "$suite/text-io.c"
for helper in buffer_string read_file file_read_line read_line; do
    grep -q "h_${helper}_in(h_function_text" "$suite/text-io.c" || fail "missing local $helper"
done
grep -q 'h_buffer_string_in(h_result_text,' "$suite/text-io.c" || fail "returned snapshot must survive"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/text-io.c" -o "$suite/text-io" -lm
printf 'a\000b\nend' > "$suite/bytes"
printf '%080d' 1 > "$suite/long-line"
status_is 0 "$suite/text-io" "$suite/bytes" < "$suite/long-line"
printf 'local\nsaved\n7\n3\n80\n' > "$suite/expected"
cmp -s "$suite/expected" "$suite/stdout" || fail "temporary text I/O lengths"
status_is 0 "$suite/text-io" /dev/null < /dev/null
printf 'local\nsaved\n0\n0\n0\n' > "$suite/expected"
cmp -s "$suite/expected" "$suite/stdout" || fail "empty input and EOF"
if [ -n "$artifacts" ]; then sed "s|$suite/|<fixture>/|g" "$suite/text-io.c" > "$artifacts/text-io.raw"; fi
pass text-io

cat > "$suite/text-flow.hlo" <<'PROGRAM'
import io;
import text;
func fail() -> result[int, string] {
    val error = "bad" + " input";
    val value = tag result[int, string].err(error)?;
    tag result[int, string].ok(value);
}
func chain() -> string {
    val start = "cycle" + "!";
    var result_text = "";
    var prior = start;
    for i in 0..2 {
        result_text = prior;
        prior = "next";
        if i == 0 { break; }
    }
    result_text;
}
func recursive(text: string, n: int) -> string {
    if n == 0 { return text; }
    recursive(text, n - 1);
}
func project() -> string {
    val label = recursive("ab" + "cd", 2);
    val wrapped = text.slice(label, 1, 3);
    match wrapped { some(piece) { piece; } none { ""; } };
}
@uses console
func main() {
    match fail() { ok(n) { io.println(n); } err(message) { io.println(message); } }
    io.println(chain());
    io.println(project());
}
PROGRAM
positive text-flow "$suite/text-flow.hlo" 'bad input
cycle!
bc
'
[ "$(grep -c 'h_concat(' "$suite/emitted.c")" -eq 1 ] &&
    grep -q 'h_f_recursive(h_result_text,' "$suite/emitted.c" &&
    grep -q 'payload.second = h_result_copy(h_result_text,' "$suite/emitted.c" ||
    fail "propagation, loop alias or recursive slice lost its source"

cat > "$suite/text-explicit.hlo" <<'PROGRAM'
import io;
@uses console
func report(m: arena, id: int) {
    var label = "id";
    label += ":";
    io.println(label + " $id");
}
@uses console
func main() {
    val local = "outside" + "!";
    arena scratch { report(scratch, 42); }
    io.println(local);
}
PROGRAM
positive text-explicit "$suite/text-explicit.hlo" 'id: 42
outside!
'
[ "$(grep -c 'h_concat_in(h_v_m_' "$suite/emitted.c")" -eq 2 ] &&
    grep -q 'h_interpolate_in(h_v_m_' "$suite/emitted.c" &&
    grep -q 'h_concat_in(h_function_text,' "$suite/emitted.c" ||
    fail "explicit arena must win for concatenation, += and interpolation"

positive iteration-text "$examples/memory/iteration-text.hlo" 'item 0
item 1
item 2
saved 2
'
grep -q 'h_interpolate_in(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_function_text,' "$suite/emitted.c" ||
    fail "last label must outlive iteration"
check_text_cleanup

cat > "$suite/iteration-exits.hlo" <<'PROGRAM'
import arena;
import io;
@uses console
func attempt(input: option[int]) -> option[int] {
    for i in 0..2 {
        val msg = "attempt $i";
        arena explicit {
            val owner = arena.new();
            val n = input?;
            io.println(msg);
            return tag option[int].some(n);
        }
    }
    tag option[int].none();
}
@uses console
func main() {
    for unused in 0..0 { io.println("skip $unused"); }
    var i = 0;
    for "n$i" != "n4" {
        i += 1;
        val text = "step $i";
        arena explicit {
            val owner = arena.new();
            if i < 3 { continue; }
            io.println(text);
        }
    }
    for j in 0..4 {
        val label = "break $j";
        arena nested {
            io.println(label);
            break;
        }
    }
    attempt(tag option[int].none());
    attempt(tag option[int].some(7));
}
PROGRAM
positive iteration-exits "$suite/iteration-exits.hlo" 'step 3
step 4
break 0
attempt 0
'
check_text_cleanup

cat > "$suite/iteration-conditions.hlo" <<'PROGRAM'
import io;
func probe(input: option[int]) -> option[int] {
    for ("xy" + "!").len < input? {
        break;
    }
    tag option[int].some(3);
}
@uses console
func main() {
    probe(tag option[int].none());
    probe(tag option[int].some(1));
    for i in 0..3 {
        val msg = "outer $i";
        for if i == 0 { continue; } else { ("z" + "!").len == 2; } {
            io.println(msg);
            break;
        }
    }
}
PROGRAM
positive iteration-conditions "$suite/iteration-conditions.hlo" 'outer 1
outer 2
'
check_text_cleanup

cat > "$suite/iteration-nested.hlo" <<'PROGRAM'
import io;
import text;
func echo(text: string) -> string { text; }
@uses console
func main() {
    var saved = "";
    for i in 0..("a" + "b").len {
        var outer = "";
        for j in 0..2 {
            val target = "row $i-$j";
            outer = echo(target);
            val piece = text.slice("keep $i-$j", 0, 8);
            match piece { some(s) { saved = s; } none {} }
            io.println("inner $j");
        }
        io.println(outer);
    }
    io.println(saved);
}
PROGRAM
positive iteration-nested "$suite/iteration-nested.hlo" 'inner 0
inner 1
row 0-1
inner 0
inner 1
row 1-1
keep 1-1
'
outer=$(awk '/HArena \*h_iteration_/ {sub(/^\*/, "", $2); print $2; exit}' "$suite/emitted.c")
[ -n "$outer" ] && grep -q "h_f_echo($outer," "$suite/emitted.c" &&
    grep -q 'h_concat_in(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_function_text,' "$suite/emitted.c" ||
    fail "outer iteration, range bounds or slice lifetime"
check_text_cleanup

cat > "$suite/iteration-explicit.hlo" <<'PROGRAM'
import arena;
import io;
@uses console
func main() {
    for i in 0..2 {
        val label = "item $i";
        arena outer {
            arena inner {
                io.println("explicit $i");
                arena.relocate(inner, outer);
            }
            io.println(label);
        }
    }
    arena retained {
        for j in 0..2 { io.println("retained $j"); }
    }
}
PROGRAM
positive iteration-explicit "$suite/iteration-explicit.hlo" 'explicit 0
item 0
explicit 1
item 1
retained 0
retained 1
'
[ "$(grep -c 'HArena \*h_iteration_' "$suite/emitted.c")" -eq 1 ] &&
    grep -q 'h_interpolate_in(h_v_inner_' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_v_retained_' "$suite/emitted.c" ||
    fail "explicit storage must win without redundant iteration arenas"
check_text_cleanup

positive collection-text "$examples/memory/collection-text.hlo" 'row 1
edited
'
cat >"$suite/element-text.hlo" <<'HELIO'
import array;
import io;
struct Row { names: [string; 2], detail: option[string] }
@uses console
func initial(n: int) -> Row {
    io.println(n);
    Row { names: ["left $n", ""], detail: tag option[string].some("detail $n") };
}
@uses console
func records(n: int) -> owned[Row] {
    var rows = array.alloc(2, initial(n));
    array.push(rows, rows[0]);
    rows[0].names[0] = "changed $n";
    rows[0].names[0] += "!";
    rows;
}
func read(rows: view[Row]) -> string { rows[0].names[0]; }
@uses console
func main() {
    var saved = "";
    var popped = "";
    for i in 0..3 {
        var rows = records(i);
        saved = read(array.slice(rows, 0, 1));
        val row = array.pop(rows);
        popped = match row.detail { some(s) { s; } none { ""; } };
        io.println(row.names[0]);
        io.println(row.names[1].len);
    }
    io.println(saved);
    io.println(popped);
    var bytes = array.alloc(1, "a\0b");
    array.push(bytes, bytes[0]);
    io.println(array.pop(bytes).len);
    val failure = tag result[int, option[string]].err(tag option[string].some(saved));
    var results = array.alloc(1, failure);
    match array.pop(results) {
        ok(n) { io.println(n); }
        err(reason) { match reason { some(s) { io.println(s); } none { io.println("missing"); } } }
    }
}
HELIO
positive element-text "$suite/element-text.hlo" '0
left 0
0
1
left 1
0
2
left 2
0
changed 2!
detail 2
3
changed 2!
'
grep -q "h_result_copy(h_result_owned," "$suite/emitted.c" &&
    grep -q "h_result_copy(h_v_rows_.*\.arena," "$suite/emitted.c" ||
    fail "text stores must use the backing arena"
check_text_cleanup

positive fresh-collections "$examples/memory/fresh-collections.hlo" '7
row 0
row 1
9
'
grep -q 'h_arena_fill(h_result_owned,' "$suite/emitted.c" &&
    grep -q 'h_f_samples(h_function_text,' "$suite/emitted.c" &&
    [ "$(grep -c 'h_arena_destroy(h_function_text);' "$suite/emitted.c")" -eq 1 ] &&
    ! grep -Eq 'h_arena_destroy\(h_result_owned\)|h_result_copy' "$suite/emitted.c" ||
    fail 'fresh result must borrow the caller arena'
check_text_cleanup

cat > "$suite/fresh-forward.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
func forward(n: int = 0) -> owned[int] { even(n); }
func even(n: int) -> owned[int] {
    if n == 0 { return array.alloc(0, 0); }
    odd(n - 1);
}
func odd(n: int) -> owned[int] { even(n - 1); }
func fresh(n: int) -> owned[buffer] {
    val scratch = buffer.new();
    buffer.append(scratch, "row $n");
    val out = buffer.with_capacity(0);
    buffer.append(out, buffer.string(scratch));
    out;
}
func choose(n: option[int]) -> owned[int] {
    val count = n? else return forward();
    if count == 0 { array.alloc(1, 4); } else { array.alloc(count, 5); };
}
func copyFirst(items: [int]) -> owned[int] { array.alloc(items.len, items[0]); }
@uses console
func main() {
    var a = forward(n: 4);
    array.push(a, 19);
    io.println(a[0]);
    for i in 0..2 {
        val b = fresh(i);
        buffer.append(b, "!");
        io.println(buffer.string(b));
    }
    var empty = choose(tag option[int].none());
    array.push(empty, 8);
    io.println(empty[0]);
    io.println(choose(tag option[int].some(0))[0]);
    io.println(choose(tag option[int].some(1))[0]);
    io.println(copyFirst([6])[0]);
    io.println(copyFirst([7, 8])[1]);
}
PROGRAM
positive fresh-forward "$suite/fresh-forward.hlo" '19
row 0!
row 1!
8
4
5
6
7
'
grep -q 'h_f_even(h_result_owned,' "$suite/emitted.c" &&
    grep -q 'h_f_odd(h_result_owned,' "$suite/emitted.c" &&
    grep -q 'h_f_forward(h_result_owned,' "$suite/emitted.c" &&
    grep -q 'h_f_fresh(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_buffer_new(h_function_text)' "$suite/emitted.c" &&
    grep -q 'h_buffer_with_capacity(h_result_owned,' "$suite/emitted.c" &&
    ! grep -Eq 'h_f_.*\(NULL|h_arena_destroy\(h_result_owned\)|h_result_copy' "$suite/emitted.c" ||
    fail 'fresh forwarding, scratch or iteration destination'
check_text_cleanup

cat > "$suite/fresh-moves.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
func bytes() -> owned[buffer] { buffer.new(); }
func build(n: int) -> owned[int] {
    for i in 0..n {
        val temp = bytes();
        buffer.append(temp, "hello");
        var xs = array.alloc(0, 0);
        array.push(xs, buffer.len(temp));
        val moved = xs;
        return moved;
    }
    array.alloc(1, 2);
}
func select() -> owned[int] {
    val box = tag option[owned[int]].some(build(1));
    match box { some(data) { data; } none { build(0); } };
}
@uses console
func main() {
    var saved = array.slice(array.alloc(1, 0), 0, 1);
    for i in 0..2 {
        val x = select();
        saved = array.slice(x, 0, 1);
        bytes();
    }
    io.println(saved[0]);
}
PROGRAM
positive fresh-moves "$suite/fresh-moves.hlo" '5
'
grep -q 'h_f_select(h_function_text)' "$suite/emitted.c" &&
    grep -q 'h_f_build(h_result_owned,' "$suite/emitted.c" &&
    grep -q 'h_f_bytes(h_iteration_' "$suite/emitted.c" ||
    fail 'retained fresh slice and discarded buffer require different lifetimes'
check_text_cleanup

fresh_error='owned result must come from a fresh automatic allocation'
source='func bad(x: owned[int]) -> owned[int] { x; } func main() {}'
negative fresh-parameter 'func bad(x: owned[int]) -> owned[int] { x; } func main() {}' 1:41 "$fresh_error" 'func bad(x: owned[int]) -> owned[int] { x; } func main() {}' '                                        ^'
source='import array;
func bad() -> owned[int] { arena a { return array.alloc(a, 1, 0); } } func main() {}'
negative fresh-explicit 'import array;
func bad() -> owned[int] { arena a { return array.alloc(a, 1, 0); } } func main() {}' 2:51 "$fresh_error" 'func bad() -> owned[int] { arena a { return array.alloc(a, 1, 0); } } func main() {}' '                                                  ^^^^^'
source='import array;
func bad(a: arena) -> owned[int] { if true { array.alloc(1, 0); } else { array.alloc(a, 1, 0); }; } func main() {}'
negative fresh-mixed 'import array;
func bad(a: arena) -> owned[int] { if true { array.alloc(1, 0); } else { array.alloc(a, 1, 0); }; } func main() {}' 2:36 "$fresh_error" 'func bad(a: arena) -> owned[int] { if true { array.alloc(1, 0); } else { array.alloc(a, 1, 0); }; } func main() {}' '                                   ^^'
source='import array;
func bad(m: arena) -> owned[int] { val n = tag option[int].none()? else return array.alloc(m, 0, 0); array.alloc(n, 0); } func main() {}'
negative fresh-fallback 'import array;
func bad(m: arena) -> owned[int] { val n = tag option[int].none()? else return array.alloc(m, 0, 0); array.alloc(n, 0); } func main() {}' 2:86 "$fresh_error" 'func bad(m: arena) -> owned[int] { val n = tag option[int].none()? else return array.alloc(m, 0, 0); array.alloc(n, 0); } func main() {}' '                                                                                     ^^^^^'
source='func one() -> owned[int] { two(); } func two() -> owned[int] { one(); } func main() {}'
negative fresh-cycle 'func one() -> owned[int] { two(); } func two() -> owned[int] { one(); } func main() {}' 1:6 'owned result has no concrete fresh allocation' 'func one() -> owned[int] { two(); } func two() -> owned[int] { one(); } func main() {}' '     ^^^'
source='import array;
func bad() -> owned[int] { return bad(); array.alloc(1, 0); } func main() {}'
negative fresh-dead 'import array;
func bad() -> owned[int] { return bad(); array.alloc(1, 0); } func main() {}' 2:6 'owned result has no concrete fresh allocation' 'func bad() -> owned[int] { return bad(); array.alloc(1, 0); } func main() {}' '     ^^^'
source='import array;
func bad() -> owned[int] { var x = array.alloc(1, 0); x = bad(); x; } func main() {}'
negative fresh-overwritten 'import array;
func bad() -> owned[int] { var x = array.alloc(1, 0); x = bad(); x; } func main() {}' 2:6 'owned result has no concrete fresh allocation' 'func bad() -> owned[int] { var x = array.alloc(1, 0); x = bad(); x; } func main() {}' '     ^^^'
source='import array;
import io;
func f() -> owned[int] { array.alloc(1, 0); } func main() { val b = f(); val a = b; io.println(b.len); }'
negative fresh-moved 'import array;
import io;
func f() -> owned[int] { array.alloc(1, 0); } func main() { val b = f(); val a = b; io.println(b.len); }' 3:96 'use of moved owned handle '"'"'b'"'"'' 'func f() -> owned[int] { array.alloc(1, 0); } func main() { val b = f(); val a = b; io.println(b.len); }' '                                                                                               ^'

positive nested-collections "$examples/memory/iteration-collections.hlo" '2
12
'
outer=$(awk '/HArena \*h_iteration_/ { print substr($2, 2); exit }' "$suite/emitted.c")
[ -n "$outer" ] && [ "$(grep -c "h_arena_fill($outer," "$suite/emitted.c")" -eq 2 ] &&
    [ "$(grep -c 'HArena \*h_iteration_' "$suite/emitted.c")" -eq 2 ] &&
    grep -q 'h_buffer_new(h_iteration_' "$suite/emitted.c" &&
    ! grep -q "h_buffer_new($outer)\|h_function_text" "$suite/emitted.c" ||
    fail 'slice must retain its producer in the outer iteration only'
check_text_cleanup

cat > "$suite/collection-joins.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
@uses console
func main() {
    var saved = array.slice(array.alloc(1, 0), 0, 1);
    var previous = saved;
    var bytes = buffer.new();
    var snapshot = "";
    for i in 0..3 {
        previous = saved;
        val owner = if i == 1 { array.alloc(1, 8); } else { array.alloc(1, i); };
        val moved = owner;
        val tagView = tag option[view[int]].some(array.slice(moved, 0, 1));
        saved = match tagView { some(v) { v; } none { previous; } };
        bytes = buffer.with_capacity(0);
        buffer.append(bytes, "saved $i");
        val temp = buffer.new();
        buffer.append(temp, "copy $i");
        snapshot = buffer.string(temp);
    }
    io.println(previous[0]);
    io.println(saved[0]);
    io.println(buffer.string(bytes));
    io.println(snapshot);
}
PROGRAM
positive collection-joins "$suite/collection-joins.hlo" '8
2
saved 2
copy 2
'
[ "$(grep -c 'h_arena_fill(h_function_text,' "$suite/emitted.c")" -eq 3 ] &&
    grep -q 'h_buffer_with_capacity(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_buffer_new(h_iteration_' "$suite/emitted.c" &&
    [ "$(grep -c 'h_buffer_string_in(h_function_text,' "$suite/emitted.c")" -eq 2 ] ||
    fail 'branch sources and snapshots need independent storage'
check_text_cleanup

cat > "$suite/collection-exits.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
func attempt(input: option[int]) -> option[int] {
    for array.alloc(1, 0).len == 1 {
        val b = buffer.new();
        buffer.append(b, "hello");
        val n = input?;
        return tag option[int].some(n);
    }
    tag option[int].none();
}
func grow(input: owned[int]) -> int {
    var items = input;
    array.push(items, 3);
    items[0];
}
@uses console
func main() {
    attempt(tag option[int].none());
    attempt(tag option[int].some(1));
    var i = 0;
    for buffer.len(buffer.new()) == 0 && i < 3 {
        i += 1;
        if i == 1 { continue; }
        io.println(grow(array.alloc(0, 0)));
    }
    for j in 0..array.alloc(3, 0).len {
        val scratch = buffer.with_capacity(0);
        buffer.append(scratch, "ok");
        io.println(buffer.len(scratch));
        break;
    }
}
PROGRAM
positive collection-exits "$suite/collection-exits.hlo" '3
3
2
'
[ "$(grep -c 'h_arena_fill(h_iteration_' "$suite/emitted.c")" -eq 2 ] &&
    [ "$(grep -c 'h_arena_fill(h_function_text,' "$suite/emitted.c")" -eq 1 ] ||
    fail 'loop conditions repeat and range bounds run once'
check_text_cleanup

source='import array;
func main() { var v = array.slice(array.alloc(1, 0), 0, 1); arena a { var xs = array.alloc(1, 0); xs = array.alloc(a, 1, 1); v = array.slice(xs, 0, 1); } }'
negative mixed-collection-escape 'import array;
func main() { var v = array.slice(array.alloc(1, 0), 0, 1); arena a { var xs = array.alloc(1, 0); xs = array.alloc(a, 1, 1); v = array.slice(xs, 0, 1); } }' 2:136 'scoped value would escape its arena' 'func main() { var v = array.slice(array.alloc(1, 0), 0, 1); arena a { var xs = array.alloc(1, 0); xs = array.alloc(a, 1, 1); v = array.slice(xs, 0, 1); } }' '                                                                                                                                       ^^^^^'
source='import array;
func main() { val xs = array.alloc(1, 2); for i in 0..2 { val moved = xs; } }'
negative outer-collection-move 'import array;
func main() { val xs = array.alloc(1, 2); for i in 0..2 { val moved = xs; } }' 2:71 'cannot move an outer owned handle in a repeating loop' 'func main() { val xs = array.alloc(1, 2); for i in 0..2 { val moved = xs; } }' '                                                                      ^^'
source='import array;
func f(m: arena) -> owned[int] in m { val x = tag option[int].none()? else return array.alloc(1, 0); array.alloc(m, x, 0); } func main() {}'
negative fallback-collection-escape 'import array;
func f(m: arena) -> owned[int] in m { val x = tag option[int].none()? else return array.alloc(1, 0); array.alloc(m, x, 0); } func main() {}' 2:89 'scoped value would escape its arena' 'func f(m: arena) -> owned[int] in m { val x = tag option[int].none()? else return array.alloc(1, 0); array.alloc(m, x, 0); } func main() {}' '                                                                                        ^^^^^'
source='import array;
func f(m: arena) -> result[int, owned[int]] in m { val x = tag result[int, owned[int]].err(array.alloc(1, 0))?; f(m); } func main() {}'
negative propagated-collection-escape 'import array;
func f(m: arena) -> result[int, owned[int]] in m { val x = tag result[int, owned[int]].err(array.alloc(1, 0))?; f(m); } func main() {}' 2:110 'cannot propagate scoped storage from 2:98 outside its arena' 'func f(m: arena) -> result[int, owned[int]] in m { val x = tag result[int, owned[int]].err(array.alloc(1, 0))?; f(m); } func main() {}' '                                                                                                             ^'

# Sample live chunk capacity at each print, immediately after allocation.
# Count before atexit cleanup and reject process allocations on every trip.
cat > "$suite/iteration-space.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
import process;
@uses console, process
func main() {
    val count = if process.arg_count() == 0 { 1000; } else { 100000; };
    for i in 0..count {
        var values = array.alloc(0, 0);
        array.push(values, i);
        val bytes = buffer.with_capacity(0);
        buffer.append(bytes, "item ");
        buffer.append(bytes, "value");
        io.println("item $i");
    }
}
PROGRAM
status_is 0 "$compiler" emit-c "$suite/iteration-space.hlo"
cat > "$suite/iteration-space.c" <<'C'
#include "helio_rt.h"
static size_t calls, peak;
static void sample(HString value) {
    if (h_allocations || !h_arenas || h_arenas->outer) exit(121);
    size_t live = 0;
    for (HArenaChunk *chunk = h_arenas->chunks; chunk; chunk = chunk->next)
        live += chunk->capacity;
    if (!live || (peak && live > peak)) exit(122);
    if (live > peak) peak = live;
    calls++;
    h_print_string(value);
}
#define h_print_string sample
C
sed '/^    h_f_main();/a\
    if (h_arenas || h_allocations || calls != (argc == 1 ? 1000u : 100000u)) return 123;\
    fprintf(stderr, "%zu\\n", peak);
' "$suite/stdout" >> "$suite/iteration-space.c"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/iteration-space.c" -o "$suite/iteration-space" -lm
"$suite/iteration-space" >/dev/null 2>"$suite/short-peak" || fail "short iteration allocation check"
"$suite/iteration-space" long >/dev/null 2>"$suite/long-peak" || fail "long iteration allocation check"
[ -s "$suite/short-peak" ] && cmp -s "$suite/short-peak" "$suite/long-peak" ||
    fail "iteration storage grew with trip count"
pass iteration-bounded-space

positive caller-text "$examples/memory/caller-text.hlo" 'Hello, Helio!
Hello, guest 0!
Hello, guest 1!
'
grep -q 'h_f_greet(h_function_text,' "$suite/emitted.c" &&
    grep -q 'h_f_greet(h_iteration_' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_result_text,' "$suite/emitted.c" ||
    fail "caller must select the greeting destination"
check_text_cleanup

cat > "$suite/result-direct.hlo" <<'PROGRAM'
import io;
func forward(n: int) -> string {
    if n == 0 { greet(); } else { forward(n - 1); };
}
func greet(name: string = "Helio", mark: string = "!") -> string {
    "Hello, $name$mark";
}
@uses console
func mark(n: int) -> string {
    io.println(n);
    "[$n]";
}
func literal() -> string { "static"; }
@uses console
func main() {
    var saved = "";
    arena scratch {
        saved = greet(mark: mark(1), name: mark(2));
        io.println("explicit ${1}");
    }
    io.println(saved);
    io.println(forward(2));
    io.println(literal());
    for i in 0..2 { io.println(greet(name: "you", mark: ".")); }
}
PROGRAM
positive result-direct "$suite/result-direct.hlo" '1
2
explicit 1
Hello, [2][1]
Hello, Helio!
static
Hello, you.
Hello, you.
'
grep -q 'h_f_forward(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_f_greet(h_result_text,' "$suite/emitted.c" &&
    grep -q 'h_interpolate_in(h_v_scratch_' "$suite/emitted.c" ||
    fail "forwarded, recursive or explicit destination"
if grep -q 'h_result_copy(' "$suite/emitted.c"; then fail "direct results should not be copied"; fi
check_text_cleanup

cat > "$suite/result-aggregate.hlo" <<'PROGRAM'
import io;
struct Row { names: [string; 2], detail: option[string] }
func row(n: int) -> Row {
    Row { names: ["left $n", "right $n"], detail: tag option[string].some("detail $n") };
}
func wrap(value: Row, ok: bool) -> result[Row, Row] {
    if ok { tag result[Row, Row].ok(value); }
    else { tag result[Row, Row].err(value); };
}
func pass(value: result[Row, Row]) -> result[Row, Row] { value; }
func check(n: int) -> result[string, Row] {
    val item = pass(wrap(row(n), n == 1))?;
    tag result[string, Row].ok(item.names[1]);
}
func names(value: [string; 2]) -> [string; 2] { value; }
func first(value: [string]) -> string { value[0]; }
@uses console
func main() {
    for i in 0..2 {
        match check(i) {
            ok(text) { io.println(text); }
            err(r) {
                io.println(first(names(r.names)));
                match r.detail { some(msg) { io.println(msg); } none {} }
            }
        }
    }
}
PROGRAM
positive result-aggregate "$suite/result-aggregate.hlo" 'left 0
detail 0
right 1
'
check_text_cleanup

cat > "$suite/result-alias.hlo" <<'PROGRAM'
import io;
import text;
func identity(value: string) -> string { value; }
func slice_of(n: int) -> option[string] {
    val base = "x$n\0end";
    text.slice(base, 1, 6);
}
func fail(n: int) -> result[string, string] {
    val x = tag option[int].none()? else return tag result[string, string].err("error $n");
    tag result[string, string].ok("value $x");
}
@uses console
func main() {
    for i in 0..2 {
        val part = slice_of(i);
        match part {
            some(s) { io.println(identity(s) == "$i\0end"); }
            none { io.println(false); }
        }
        match fail(i) { ok(x) { io.println(x); } err(s) { io.println(s); } }
    }
}
PROGRAM
positive result-alias "$suite/result-alias.hlo" 'true
error 0
true
error 1
'
check_text_cleanup

cat > "$suite/result-retained.hlo" <<'PROGRAM'
import array;
import io;
func join(name: string) -> string { name + "!"; }
func alias(name: string) -> string { name; }
func make(i: int) -> string { "item $i"; }
func store(m: arena, name: string) -> owned[string] in m { array.alloc(m, 1, name); }
func retained(m: arena) -> owned[string] in m {
    store(m, alias(join(make(8))));
}
func scoped(m: arena, name: string) -> string in m { "scope $name"; }
@uses console
func main() {
    arena m {
        val saved = retained(m);
        io.println(saved[0]);
        io.println(scoped(m, "label"));
        io.println(store(m, make(9))[0]);
        io.println(store(m, join("kept"))[0]);
    }
}
PROGRAM
positive result-retained "$suite/result-retained.hlo" 'item 8!
scope label
item 9
kept!
'
for helper in alias make join; do
    grep -q "h_f_${helper}(NULL," "$suite/emitted.c" || fail "retained $helper result"
done
grep -q 'h_f_scoped(HArena \* h_v_m_' "$suite/emitted.c" || fail "explicit string result ABI"

cat > "$suite/result-side-effect.hlo" <<'PROGRAM'
import array;
import io;
func decorate(n: int) -> string { "kept $n"; }
func publish(data: owned[string], text: string) -> string {
    var slot = data;
    slot[0] = text;
    text;
}
@uses console
func main() {
    arena m {
        val arr = array.alloc(m, 1, "");
        io.println(publish(arr, decorate(4)));
    }
}
PROGRAM
positive result-side-effect "$suite/result-side-effect.hlo" 'kept 4
'
grep -q 'h_f_decorate(NULL,' "$suite/emitted.c" &&
    grep -q 'h_f_publish(h_function_text,' "$suite/emitted.c" ||
    fail "return copying must not shorten a retained argument"

cat > "$suite/result-owner.hlo" <<'PROGRAM'
import arena;
import io;
struct Record { pool: arena_owner, label: string }
func build(n: int) -> Record {
    Record { pool: arena.new(), label: "record $n" };
}
@uses console
func main() {
    val value = build(9);
    io.println(value.label);
}
PROGRAM
positive result-owner "$suite/result-owner.hlo" 'record 9
'
if grep -q 'h_result_text' "$suite/emitted.c"; then fail "owner struct gained a result arena"; fi
grep -q 'h_interpolate(' "$suite/emitted.c" || fail "owner label must outlive the producer"

# Inspect the live allocation before each print and before atexit. Each
# iteration must contain exactly the bytes of the directly returned string.
cat > "$suite/result-space.hlo" <<'PROGRAM'
import io;
func greeting(n: int) -> string { "hello $n"; }
@uses console
func main() {
    for i in 0..100000 { io.println(greeting(i)); }
}
PROGRAM
status_is 0 "$compiler" emit-c "$suite/result-space.hlo"
cat > "$suite/result-space.c" <<'C'
#include "helio_rt.h"
static size_t printed;
static void sample_result(HString value) {
    HArenaChunk *chunk = h_arenas ? h_arenas->chunks : NULL;
    if (h_allocations || !chunk || h_arenas->outer || chunk->next ||
        chunk->used != value.len || (const void *)chunk->data != value.data) exit(120);
    printed++;
    h_print_string(value);
}
#define h_print_string sample_result
C
sed '/^    h_f_main();/a\
    if (h_arenas || h_allocations || printed != 100000) return 121;
' "$suite/stdout" >> "$suite/result-space.c"
grep -q 'printed != 100000' "$suite/result-space.c" || fail "missing result cleanup check"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/result-space.c" -o "$suite/result-space" -lm
"$suite/result-space" >/dev/null 2>"$suite/stderr" || fail "unbounded or copied greeting result"
pass result-bounded-space


dataset='struct D { p: arena_owner, a: owned[int] in p }'
source='struct D { p: arena_owner, a: owned[int] in q } func main() {}'
negative owner-struct-invalid-link 'struct D { p: arena_owner, a: owned[int] in q } func main() {}' 1:45 'field association must name an arena_owner field' 'struct D { p: arena_owner, a: owned[int] in q } func main() {}' '                                            ^'
source='import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { arena n { return D { p: p, a: array.alloc(n, 1, 0) }; } } } func main() {}'
negative owner-struct-wrong-arena 'import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { arena n { return D { p: p, a: array.alloc(n, 1, 0) }; } } } func main() {}' 3:137 'field does not belong to the supplied arena owner' 'struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { arena n { return D { p: p, a: array.alloc(n, 1, 0) }; } } } func main() {}' '                                                                                                                                        ^^^^^'
source='import io;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d; io.println(d.a[0]); } func main() {}'
negative owner-struct-moved 'import io;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d; io.println(d.a[0]); } func main() {}' 2:86 'use of moved owner struct '"'"'d'"'"'' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d; io.println(d.a[0]); } func main() {}' '                                                                                     ^'
source='import arena;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { arena.destroy(d.p); } func main() {}'
negative owner-struct-destroy-field 'import arena;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { arena.destroy(d.p); } func main() {}' 2:80 'cannot extract an arena owner from its struct' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { arena.destroy(d.p); } func main() {}' '                                                                               ^'
source='struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d.a; } func main() {}'
negative owner-struct-extract 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d.a; } func main() {}' 1:74 'cannot extract an arena-backed field from its owner struct' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = d.a; } func main() {}' '                                                                         ^'
source='struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = [d]; } func main() {}'
negative owner-struct-array 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = [d]; } func main() {}' 1:73 'array element cannot be a scoped value' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { val x = [d]; } func main() {}' '                                                                        ^'
source='struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { var x = d; x.a[0] = 2; } func main() {}'
negative owner-struct-write 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { var x = d; x.a[0] = 2; } func main() {}' 1:82 'replace the whole owner struct instead of a field' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { var x = d; x.a[0] = 2; } func main() {}' '                                                                                 ^'
source='import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { val x = array.alloc(m, 1, 1); val d = D { p: p, a: x }; return d; } } func main() {}'
negative owner-struct-active-borrow 'import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { val x = array.alloc(m, 1, 1); val d = D { p: p, a: x }; return d; } } func main() {}' 3:146 'arena owner is borrowed' 'struct D { p: arena_owner, a: owned[int] in p } func f() -> D { val p = arena.new(); arena m in p { val x = array.alloc(m, 1, 1); val d = D { p: p, a: x }; return d; } } func main() {}' '                                                                                                                                                 ^'
source='import io;
struct D { p: arena_owner, a: owned[int] in p } func take(d: D) -> int { 0; } func f(d: D) { io.println(d.a[take(d)]); } func main() {}'
negative owner-struct-index-move 'import io;
struct D { p: arena_owner, a: owned[int] in p } func take(d: D) -> int { 0; } func f(d: D) { io.println(d.a[take(d)]); } func main() {}' 2:114 'cannot move an owner struct during indexing' 'struct D { p: arena_owner, a: owned[int] in p } func take(d: D) -> int { 0; } func f(d: D) { io.println(d.a[take(d)]); } func main() {}' '                                                                                                                 ^'
source='import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { arena n { val p = arena.new(); arena m in p { var x = array.alloc(m, 1, 1); x = array.alloc(n, 1, 1); return D { p: p, a: x }; } } } func main() {}'
negative owner-struct-reassigned 'import arena;
import array;
struct D { p: arena_owner, a: owned[int] in p } func f() -> D { arena n { val p = arena.new(); arena m in p { var x = array.alloc(m, 1, 1); x = array.alloc(n, 1, 1); return D { p: p, a: x }; } } } func main() {}' 3:187 'field does not belong to the supplied arena owner' 'struct D { p: arena_owner, a: owned[int] in p } func f() -> D { arena n { val p = arena.new(); arena m in p { var x = array.alloc(m, 1, 1); x = array.alloc(n, 1, 1); return D { p: p, a: x }; } } } func main() {}' '                                                                                                                                                                                          ^'
source='import io;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { if true { val x = d; } io.println(d.a.len); } func main() {}'
negative owner-struct-conditional 'import io;
struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { if true { val x = d; } io.println(d.a.len); } func main() {}' 2:98 'use of moved owner struct '"'"'d'"'"'' 'struct D { p: arena_owner, a: owned[int] in p } func f(d: D) { if true { val x = d; } io.println(d.a.len); } func main() {}' '                                                                                                 ^'
source='struct D { p: arena_owner, a: owned[string] in p } func main() {}'
negative owner-struct-text-element 'struct D { p: arena_owner, a: owned[string] in p } func main() {}' 1:28 'arena-backed field elements cannot contain strings' 'struct D { p: arena_owner, a: owned[string] in p } func main() {}' '                           ^'

positive arena-owner "$examples/memory/arena-owner.hlo" '42
still alive
'
cat > "$suite/owner-exits.hlo" <<'PROGRAM'
import arena;
import array;
import io;
func choose(a: arena_owner, use: bool) -> arena_owner {
    if use { return a; }
    arena.new();
}
@uses console
func main() {
    var a = arena.new();
    arena m in a {
        arena scratch {
            val another = arena.new();
            val x = array.alloc(scratch, 2, 9);
            arena.relocate(scratch, m);
            io.println(x[0]);
        }
    }
    a = choose(arena.new(), true);
    val b = if true { a; } else { arena.new(); };
    for i in 0..3 {
        val pool = choose(arena.new(), false);
        arena p in pool {
            if i == 0 { continue; }
            io.println(array.alloc(p, 1, i)[0]);
            break;
        }
    }
    arena m in b { io.println(array.alloc(m, 1, 5)[0]); }
}
PROGRAM
positive owner-exits "$suite/owner-exits.hlo" '9
1
5
'
negative owner-moved 'import arena;
func main() { val a = arena.new(); val b = a; arena.destroy(a); }' 2:61 'use of moved arena owner '"'"'a'"'"'' 'func main() { val a = arena.new(); val b = a; arena.destroy(a); }' '                                                            ^'
negative owner-borrow 'import arena;
func main() { val a = arena.new(); arena m in a { arena.destroy(a); } }' 2:65 'arena owner is borrowed' 'func main() { val a = arena.new(); arena m in a { arena.destroy(a); } }' '                                                                ^'
negative owner-relocate 'import arena;
func main() { val a = arena.new(); arena b { arena m in a { arena.relocate(m, b); } } }' 2:76 'cannot relocate a borrowed arena' 'func main() { val a = arena.new(); arena b { arena m in a { arena.relocate(m, b); } } }' '                                                                           ^'
negative owner-tag 'import arena;
func main() { val a = arena.new(); val x = tag option[arena_owner].some(a); }' 2:48 'arena owner cannot be a tagged payload' 'func main() { val a = arena.new(); val x = tag option[arena_owner].some(a); }' '                                               ^^^^^^'
negative owner-array 'import arena;
func main() { val a = arena.new(); val x = [a]; }' 2:45 'array element cannot be a scoped value' 'func main() { val a = arena.new(); val x = [a]; }' '                                            ^'
negative owner-buffer 'import arena;
import array;
func main() { val a = arena.new(); arena b { val x = array.alloc(b, 1, a); } }' 3:72 'buffer element must be a value type' 'func main() { val a = arena.new(); arena b { val x = array.alloc(b, 1, a); } }' '                                                                       ^'
escape='import arena;
import array;
func fill(m: arena) -> owned[int] in m { array.alloc(m, 1, 0); } func main() { val a = arena.new(); arena b { var x = array.alloc(b, 1, 0); arena m in a { x = fill(m); } } }'
negative owner-associated-escape 'import arena;
import array;
func fill(m: arena) -> owned[int] in m { array.alloc(m, 1, 0); } func main() { val a = arena.new(); arena b { var x = array.alloc(b, 1, 0); arena m in a { x = fill(m); } } }' 3:160 'scoped value would escape its arena' 'func fill(m: arena) -> owned[int] in m { array.alloc(m, 1, 0); } func main() { val a = arena.new(); arena b { var x = array.alloc(b, 1, 0); arena m in a { x = fill(m); } } }' '                                                                                                                                                               ^^^^'

positive arena-allocation-and-owned-moves "$examples/memory/arena_allocation_and_owned_moves.hlo" 'initializer evaluated
length: 3, last: 7
previous: 0
9
'
positive read-only-views-and-subslices "$examples/memory/read_only_views_and_subslices.hlo" 'middle length: 2
last value: 8
empty length: 0
moved length: 4, view still reads: 8
'
positive full-view-slices "$examples/memory/full_view_slices.hlo" '3
15
18
5
13
5
1
'
cat > "$suite/full-view-slices-generic.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func combine[T](values: view[T], marker: [int]) -> T {
    io.println(marker.len);
    values[0];
}
func pair[T](a: view[T], b: view[T]) -> T { a[0] + b[0]; }
func length[T](value: T) -> int { value.len; }
func first[T](value: view[T]) -> T { value[0]; }
@uses console
func main() {
    val rows = array.alloc(2, [4, 5]);
    val row_view = array.slice(rows);
    io.println(combine(row_view, [1, 2])[1]);
    io.println(combine(row_view, [1, 2, 3])[1]);
    val nums = array.alloc(2, 7);
    val nums_view = array.slice(nums);
    io.println(pair(nums_view, nums_view));
    io.println(length[view[int]](nums_view));
    io.println(length(nums_view));
    io.println(first[int](nums_view));
    io.println(nums[0]);
}
PROGRAM
positive full-view-slices-generic "$suite/full-view-slices-generic.hlo" '2
5
3
5
14
2
2
7
7
'
cat > "$suite/full-view-slices-order.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func mark(n: int) -> int { io.println("arg $n"); n; }
@uses console
func combine(a: view[int], n: int, b: view[int]) -> int {
    io.println("call ${a.len}:${b[0]}");
    a[0] + n + b[0];
}
@uses console
func make() -> owned[int] {
    io.println("make");
    array.alloc(2, 4);
}
func total(v: view[int]) -> int { var s = 0; for i in 0..v.len { s += v[i]; } s; }
func use(n: int, v: view[int]) -> int { n + v.len + v[0]; }
func named(v: view[int], n: int) -> int { n + v.len + v[0]; }
@uses console
func main() {
    var xs = array.alloc(2, 3);
    io.println(combine(array.slice(xs), mark(5), array.slice(xs)));
    val popped = array.pop(xs);
    io.println(combine(array.slice(xs), popped, array.slice(xs)));
    io.println(total(array.slice(make())));
    io.println(total(array.slice(array.alloc(2, 2))));
    var ys = array.alloc(2, 6);
    io.println(use(array.pop(ys), array.slice(ys)));
    var zs = array.alloc(2, 6);
    io.println(named(n: array.pop(zs), v: array.slice(zs)));
}
PROGRAM
positive full-view-slices-order "$suite/full-view-slices-order.hlo" 'arg 5
call 2:3
11
call 1:3
9
make
8
4
13
13
'
cat > "$suite/full-view-slices-growth.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func main() {
    var xs = array.alloc(2, 1);
    val full = array.slice(xs);
    xs[0] = 7;
    array.push(xs, 9);
    io.println(full.len);
    io.println(xs.len);
    io.println(full[0]);
    io.println(full[1]);
}
PROGRAM
positive full-view-slices-growth "$suite/full-view-slices-growth.hlo" '2
3
7
1
'
cat > "$suite/full-view-slices-empty.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func main() {
    val empty = array.slice(array.alloc(0, 0));
    val empty_view = array.slice(empty);
    io.println(empty.len);
    io.println(empty_view.len);
}
PROGRAM
positive full-view-slices-empty "$suite/full-view-slices-empty.hlo" '0
0
'
cat > "$suite/full-view-slices-lowering.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func make() -> owned[int] {
    io.println("make");
    array.alloc(2, 9);
}
@uses console
func main() {
    val full = array.slice(make());
    val again = array.slice(full);
    io.println(full.len);
    io.println(again[0]);
    io.println(full[1]);
}
PROGRAM
positive full-view-slices-lowering "$suite/full-view-slices-lowering.hlo" 'make
2
9
9
'
grep -q 'h_view_slice' "$suite/emitted.c" || fail "full-view slice did not lower through h_view_slice"
plus='import array;
func sum(values: [int]) -> int { values[0]; }
func main() { val xs = array.alloc(2, 1); sum(xs); }'
negative full-view-slice-fixed-array "$plus" 3:47 'type mismatch: expected [int; 0], got owned[int]' 'func main() { val xs = array.alloc(2, 1); sum(xs); }' '                                              ^^'
negative full-view-slice-fixed-source 'import array;
func main() { val view = array.slice([1, 2]); }' 2:38 'slice requires an owned handle or view' 'func main() { val view = array.slice([1, 2]); }' '                                     ^'
negative owned-view-argument-direct 'import array;
func total(v: view[int]) -> int { v.len; }
func main() { val xs = array.alloc(2, 1); total(xs); }' 3:49 'type mismatch: expected view[int], got owned[int]; use array.slice(...) to create a read-only view' 'func main() { val xs = array.alloc(2, 1); total(xs); }' '                                                ^^'
negative owned-view-argument-generic 'import array;
func first[T](v: view[T]) -> T { v[0]; }
func main() { val xs = array.alloc(2, 1); first(xs); }' 3:49 'type mismatch: expected view[T], got owned[int]; use array.slice(...) to create a read-only view' 'func main() { val xs = array.alloc(2, 1); first(xs); }' '                                                ^^'
negative owned-view-argument-explicit 'import array;
func length[T](value: T) -> int { value.len; }
func main() { val xs = array.alloc(2, 1); length[view[int]](xs); }' 3:61 'type mismatch: expected view[int], got owned[int]; use array.slice(...) to create a read-only view' 'func main() { val xs = array.alloc(2, 1); length[view[int]](xs); }' '                                                            ^^'
negative owned-view-argument-explicit-param 'import array;
func first[T](v: view[T]) -> T { v[0]; }
func main() { val xs = array.alloc(2, 1); first[int](xs); }' 3:54 'type mismatch: expected view[int], got owned[int]; use array.slice(...) to create a read-only view' 'func main() { val xs = array.alloc(2, 1); first[int](xs); }' '                                                     ^^'
negative owned-view-argument-element-type 'import array;
func read(values: view[int]) {}
func main() { val xs = array.alloc(2, true); read(xs); }' 3:51 'type mismatch: expected view[int], got owned[bool]' 'func main() { val xs = array.alloc(2, true); read(xs); }' '                                                  ^^'
negative owned-view-binding 'import array;
func main() { val xs = array.alloc(2, 1); val bad: view[int] = xs; }' 2:64 'type mismatch: expected view[int], got owned[int]' 'func main() { val xs = array.alloc(2, 1); val bad: view[int] = xs; }' '                                                               ^^'
negative owned-view-buffer 'import buffer;
func read(v: view[buffer]) -> int { v.len; }
func main() { val b = buffer.new(); read(b); }' 3:42 'type mismatch: expected view[buffer], got owned[buffer]' 'func main() { val b = buffer.new(); read(b); }' '                                         ^'
negative full-view-slice-buffer 'import array;
import buffer;
func main() { val b = buffer.new(); val v = array.slice(b); }' 3:57 'array.slice(source) requires an owned array or view' 'func main() { val b = buffer.new(); val v = array.slice(b); }' '                                                        ^'
negative full-view-slice-borrow-move-after 'import array;
func both(v: view[int], x: owned[int]) {}
func main() { val xs = array.alloc(2, 1); both(array.slice(xs), xs); }' 3:65 'cannot move an owned handle while it is borrowed' 'func main() { val xs = array.alloc(2, 1); both(array.slice(xs), xs); }' '                                                                ^^'
negative full-view-slice-borrow-move-before 'import array;
func both(x: owned[int], v: view[int]) {}
func main() { val xs = array.alloc(2, 1); both(xs, array.slice(xs)); }' 3:64 'use of moved owned handle '"'"'xs'"'"'' 'func main() { val xs = array.alloc(2, 1); both(xs, array.slice(xs)); }' '                                                               ^^'
negative full-view-slice-borrow-mutate-pop 'import array;
func use(v: view[int], n: int) {}
func main() { var xs = array.alloc(2, 1); use(array.slice(xs), array.pop(xs)); }' 3:74 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); use(array.slice(xs), array.pop(xs)); }' '                                                                         ^^'
negative full-view-slice-borrow-mutate-assign 'import array;
func use(v: view[int], n: int) {}
func main() { var xs = array.alloc(2, 1); use(array.slice(xs), xs[0] = 3); }' 3:64 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); use(array.slice(xs), xs[0] = 3); }' '                                                               ^^'
negative full-view-slice-borrow-index-mutate 'import array;
func main() { var xs = array.alloc(2, 1); array.slice(xs, 0, array.pop(xs)); }' 2:72 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); array.slice(xs, 0, array.pop(xs)); }' '                                                                       ^^'
negative full-view-slice-borrow-named-mutate 'import array;
func use(v: view[int], n: int) {}
func main() { var xs = array.alloc(2, 1); use(v: array.slice(xs), n: array.pop(xs)); }' 3:80 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); use(v: array.slice(xs), n: array.pop(xs)); }' '                                                                               ^^'
negative owned-parameter-moves 'import array;
import io;
func take(values: owned[int]) -> int { values[0]; }
func main() { val xs = array.alloc(2, 1); io.println(take(xs)); io.println(xs[0]); }' 4:76 'use of moved owned handle '"'"'xs'"'"'' 'func main() { val xs = array.alloc(2, 1); io.println(take(xs)); io.println(xs[0]); }' '                                                                           ^^'
negative generic-owned-parameter-moves 'import array;
import io;
func length[T](value: T) -> int { value.len; }
func main() { val xs = array.alloc(2, 1); io.println(length(xs)); io.println(xs[0]); }' 4:78 'use of moved owned handle '"'"'xs'"'"'' 'func main() { val xs = array.alloc(2, 1); io.println(length(xs)); io.println(xs[0]); }' '                                                                             ^^'
negative full-view-slice-return-arena 'import array;
func leak(v: view[int], m: arena) -> view[int] in m { array.slice(v); }
func main() {}' 2:61 'returned value is not valid for the declared arena '"'"'m'"'"'' 'func leak(v: view[int], m: arena) -> view[int] in m { array.slice(v); }' '                                                            ^^^^^'
negative full-view-slice-generic-return 'import array;
func leak[T](v: view[T]) -> view[T] { v; }
func main() {}' 2:6 'cannot return a scoped value' 'func leak[T](v: view[T]) -> view[T] { v; }' '     ^^^^'
negative full-view-slice-wrong-count 'import array;
func main() { array.slice(); }' 2:21 'expected array.slice(source) or array.slice(source, start, end)' 'func main() { array.slice(); }' '                    ^^^^^'
negative full-view-slice-two-args 'import array;
func main() { val xs = array.alloc(2, 1); array.slice(xs, 0); }' 2:49 'expected array.slice(source) or array.slice(source, start, end)' 'func main() { val xs = array.alloc(2, 1); array.slice(xs, 0); }' '                                                ^^^^^'
cat > "$suite/direct-array-iteration.hlo" <<'PROGRAM'
import array;
import io;
struct Point { x: int, y: int }
@uses console
func make() -> owned[int] {
    io.println("make");
    array.alloc(3, 4);
}
func sum_fixed(values: [int]) -> int {
    var total = 0;
    for value in values { total += value; }
    total;
}
func total(values: view[int]) -> int {
    var total = 0;
    for value in values { total += value; }
    total;
}
func first[T](values: [T]) -> T {
    for value in values { return value; }
    values[0];
}
func first_view[T](values: view[T]) -> T {
    for value in values { return value; }
    values[0];
}
@uses console
func main() {
    for value in make() { io.println("$value"); }
    val points = [Point { x: 1, y: 2 }, Point { x: 3, y: 4 }];
    for point in points { io.println("${point.x}:${point.y}"); }
    io.println(sum_fixed([1, 2, 3]));
    io.println(first([5, 6]));
    var values = array.alloc(4, 2);
    values[2] = 7;
    val full = array.slice(values);
    io.println(total(full));
    io.println(first_view(full));
    var sum = 0;
    for value in values {
        if value == 2 { continue; }
        sum += value;
    }
    io.println(sum);
    for value in values { io.println("stop $value"); break; }
    for i in 0..2 { io.print(i); }
    var n = 0;
    for n < 2 { io.print(n); n += 1; }
    io.println("");
    for value in values { io.print(value); }
    io.println("");
    for value in full { io.print(value); }
    io.println("");
    array.push(values, 9);
    io.println(values.len);
}
PROGRAM
positive direct-array-iteration "$suite/direct-array-iteration.hlo" 'make
4
4
4
1:2
3:4
6
5
13
2
7
stop 2
0101
2272
2272
5
'
grep -q 'h_view_read' "$suite/emitted.c" || fail "owned/view iteration did not lower through h_view_read"

cat > "$suite/direct-array-iteration-text.hlo" <<'PROGRAM'
import array;
import io;
func saved_fixed() -> string {
    var keep = "";
    for label in ["first" + " row", "second" + " row"] { keep = label; }
    keep;
}
func saved_owned() -> string {
    val rows = array.alloc(2, "a");
    var keep = "";
    for label in rows { keep = label; }
    keep;
}
func saved_iteration() -> string {
    var keep = "";
    for i in 0..2 {
        val rows = array.alloc(1, "row $i");
        for label in rows { keep = label; }
    }
    keep;
}
@uses console
func main() {
    io.println(saved_fixed());
    io.println(saved_owned());
    io.println(saved_iteration());
}
PROGRAM
positive direct-array-iteration-text "$suite/direct-array-iteration-text.hlo" 'second row
a
row 1
'

negative array-iteration-immutable 'func main() { for value in [1, 2] { value = 3; } }' 1:43 'cannot assign through a val binding' 'func main() { for value in [1, 2] { value = 3; } }' '                                          ^'
negative array-iteration-invalid 'func main() { for value in 3 { } }' 1:28 'for iteration requires a fixed array, owned array, or view' 'func main() { for value in 3 { } }' '                           ^'
negative array-iteration-buffer 'import buffer;
func main() { val b = buffer.new(); for value in b { } }' 2:50 'for iteration requires a fixed array, owned array, or view' 'func main() { val b = buffer.new(); for value in b { } }' '                                                 ^'
negative array-iteration-owned-mutate 'import array;
func main() { var xs = array.alloc(2, 1); for value in xs { xs[0] = 2; } }' 2:61 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); for value in xs { xs[0] = 2; } }' '                                                            ^^'
negative array-iteration-owned-push 'import array;
func main() { var xs = array.alloc(2, 1); for value in xs { array.push(xs, 2); } }' 2:72 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); for value in xs { array.push(xs, 2); } }' '                                                                       ^^'
negative array-iteration-owned-move 'import array;
func main() { val xs = array.alloc(2, 1); for value in xs { val copy = xs; } }' 2:72 'cannot move an owned handle while it is borrowed' 'func main() { val xs = array.alloc(2, 1); for value in xs { val copy = xs; } }' '                                                                       ^^'
negative array-iteration-fixed-mutate 'func main() { var xs = [1, 2]; for value in xs { xs[0] = 3; } }' 1:50 'cannot mutate an array while it is borrowed' 'func main() { var xs = [1, 2]; for value in xs { xs[0] = 3; } }' '                                                 ^^'
negative array-iteration-fixed-reassign 'func main() { var xs = [1, 2]; for value in xs { xs = [3, 4]; } }' 1:50 'cannot mutate an array while it is borrowed' 'func main() { var xs = [1, 2]; for value in xs { xs = [3, 4]; } }' '                                                 ^^'
negative array-iteration-direct-slice-mutate 'import array;
func main() { var xs = array.alloc(2, 1); for v in array.slice(xs) { xs[0] = 2; } }' 2:70 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); for v in array.slice(xs) { xs[0] = 2; } }' '                                                                     ^^'
negative array-iteration-direct-slice-push 'import array;
func main() { var xs = array.alloc(2, 1); for v in array.slice(xs) { array.push(xs, 3); } }' 2:81 'cannot mutate an owned array while it is borrowed' 'func main() { var xs = array.alloc(2, 1); for v in array.slice(xs) { array.push(xs, 3); } }' '                                                                                ^^'
negative array-iteration-direct-slice-move 'import array;
func main() { val xs = array.alloc(2, 1); for v in array.slice(xs) { val copy = xs; } }' 2:81 'cannot move an owned handle while it is borrowed' 'func main() { val xs = array.alloc(2, 1); for v in array.slice(xs) { val copy = xs; } }' '                                                                                ^^'

cat > "$suite/direct-array-iteration-slice.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func main() {
    var xs = array.alloc(2, 1);
    xs[1] = 4;
    var sum = 0;
    for value in array.slice(xs) { sum += value; }
    for value in array.slice(xs, 0, 1) { sum += value; }
    io.println(sum);
    val alias = array.slice(xs);
    for value in alias {
        array.push(xs, value);
        io.println(value);
    }
    io.println(alias.len);
    io.println(xs.len);
    for value in array.slice(alias) { array.push(xs, value * 2); }
    io.println(xs.len);
}
PROGRAM
positive direct-array-iteration-slice "$suite/direct-array-iteration-slice.hlo" '6
1
4
2
4
6
'

positive arena-lifetimes-and-scope-exits "$examples/memory/arena_lifetimes_and_scope_exits.hlo" '7
2
'
cat > "$suite/scoped-temporary-text.hlo" <<'PROGRAM'
import io;
@uses console
func main() {
    arena scratch {
        val name = "Helio";
        val greeting = "hello, " + name;
        io.println("$greeting!");
        io.println("${greeting.len} bytes");
    }
}
PROGRAM
positive scoped-temporary-text "$suite/scoped-temporary-text.hlo" 'hello, Helio!
12 bytes
'
cat > "$suite/scoped-temporary-text-return.hlo" <<'PROGRAM'
import io;
func decorate(memory: arena, name: string) -> string in memory {
    "hello, " + name;
}

@uses console
func main() {
    arena memory { io.println(decorate(memory, "Helio")); }
}
PROGRAM
positive scoped-temporary-text-associated-return "$suite/scoped-temporary-text-return.hlo" 'hello, Helio
'
negative scoped-temporary-text-escape 'func main() { var saved = ""; arena scratch { saved = "hello, " + "Helio"; } }' 1:65 'scoped value would escape its arena' 'func main() { var saved = ""; arena scratch { saved = "hello, " + "Helio"; } }' '                                                                ^'
negative scoped-temporary-text-return 'func make() -> string { arena scratch { return "hello, " + "Helio"; } } func main() {}' 1:58 'scoped value would escape its arena' 'func make() -> string { arena scratch { return "hello, " + "Helio"; } } func main() {}' '                                                         ^'
positive reusable-buffers "$examples/memory/reusable_buffers.hlo" 'Helio
111
Heli
reused
'
cat > "$suite/buffer-api.hlo" <<'PROGRAM'
import buffer;
import io;
@uses console
func main() {
    arena outer {
        var b = buffer.new(outer);
        io.println(buffer.len(b));
        io.println(buffer.capacity(b));
        for i in 0..100 { buffer.push(b, 65); }
        io.println(buffer.len(b));
        io.println(buffer.capacity(b) >= 100);
        io.println(buffer.pop(b));
        io.println(buffer.len(b));
        val saved = buffer.string(b);
        buffer.clear(b);
        io.println(buffer.len(b));
        buffer.append(b, "ok");
        io.println(buffer.string(b));
        io.println(saved.len);
        arena inner {
            var nested = buffer.with_capacity(inner, 1);
            buffer.append(nested, "in");
            io.println(buffer.string(nested));
        }
    }
}
PROGRAM
positive buffer-api "$suite/buffer-api.hlo" '0
0
100
true
65
99
0
ok
99
in
'
negative buffer-byte-literal 'import buffer;
func main() { arena a { var b = buffer.new(a); buffer.push(b, 256); } }' 2:63 'buffer byte must be in 0..255' 'func main() { arena a { var b = buffer.new(a); buffer.push(b, 256); } }' '                                                              ^^^'
negative buffer-moved 'import buffer;
func main() { arena a { val b = buffer.new(a); val moved = b; buffer.len(b); } }' 2:74 'use of moved owned handle '"'"'b'"'"'' 'func main() { arena a { val b = buffer.new(a); val moved = b; buffer.len(b); } }' '                                                                         ^'
negative buffer-arena-escape 'import buffer;
func main() { arena a { var out = buffer.new(a); arena b { out = buffer.new(b); } } }' 2:73 'scoped value would escape its arena' 'func main() { arena a { var out = buffer.new(a); arena b { out = buffer.new(b); } } }' '                                                                        ^^^'
cat > "$suite/buffer-dynamic-byte.hlo" <<'PROGRAM'
import buffer;
func main() { arena a { var b = buffer.new(a); var byte = 256; buffer.push(b, byte); } }
PROGRAM
status_is 0 "$compiler" build "$suite/buffer-dynamic-byte.hlo" -o "$suite/buffer-dynamic-byte"
status_is 1 "$suite/buffer-dynamic-byte"
printf '%s\n' 'buffer byte must be in 0..255' > "$suite/expected"
cmp -s "$suite/expected" "$suite/stderr" || fail 'buffer dynamic byte trap'
pass buffer-dynamic-byte
cat > "$suite/buffer-empty-pop.hlo" <<'PROGRAM'
import buffer;
func main() { arena a { var b = buffer.new(a); buffer.pop(b); } }
PROGRAM
status_is 0 "$compiler" build "$suite/buffer-empty-pop.hlo" -o "$suite/buffer-empty-pop"
status_is 1 "$suite/buffer-empty-pop"
printf '%s\n' 'cannot pop an empty buffer' > "$suite/expected"
cmp -s "$suite/expected" "$suite/stderr" || fail 'buffer empty pop trap'
pass buffer-empty-pop
positive option-value-or-absence "$examples/recoverable-errors/option_value_or_absence.hlo" 'Tuesday
no day at that index
'
positive nested-tags-and-scoped-payloads "$examples/recoverable-errors/nested_tags_and_scoped_payloads.hlo" 'reading: 7
no reading
sensor unavailable
42
'
positive nested-match-patterns "$examples/recoverable-errors/nested_match_patterns.hlo" 'reading: 7
no reading
sensor unavailable
inner-ok: 4
inner-err: failed
outer-none
deep: 9
deep-none
deep-err: inner
top-err: outer
'
positive fallible-early-return "$examples/recoverable-errors/fallible_early_return.hlo" 'day: Tuesday
no day
12
not an integer
'
positive contextual-constructors-example "$examples/recoverable-errors/contextual_constructors.hlo" '12
not an integer
7
-1
5
8
1
ok 4
ok 1
err no
9
'
positive path-parts "$examples/io/path_parts.hlo" 'reports/2026/summary.txt
reports/2026
summary.txt
summary
.txt
false
'
positive path-edges "$examples/io/path_edges.hlo" 'true
true
true
true
true
true
true
true
true
true
true
true
'
positive filesystem-operations "$examples/io/filesystem_operations.hlo" 'created: true
wrote: 6
wrote: 5
file exists: true
directory exists: true
entries: 3
notes
notes.txt
todo.txt
renamed: true
old exists: false
new is file: true
cleaned: true
'
positive file-metadata "$examples/io/file_metadata.hlo" 'size: 5
file: true
directory: false
permissions known: true
timestamps: true true true
dir file: false
dir directory: true
missing: stat/not_found
missing code: true
invalid: path/invalid_path
invalid code zero: true
cleaned: true
'
cat > "$suite/bundled-path.hlo" <<'PROGRAM'
import io;
import path;
@uses console
func main() { io.println(path.join("dir", "file")); }
PROGRAM
positive bundled-path-outside-repository "$suite/bundled-path.hlo" 'dir/file
'
positive printing-to-stdout "$examples/io/printing_to_stdout.hlo" 'Answer: 42
2.5
true

'
positive command-line-arguments "$examples/io/command_line_arguments.hlo" 'arguments: 0
'
printf 'arguments: 2\n0: [Helio world]\n1: []\n' > "$suite/expected"
for executable in "$suite/native output" "$suite/from-c"; do
    status_is 0 "$executable" "Helio world" ""
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] ||
        fail "command-line arguments example with explicit arguments"
done
pass command-line-arguments-with-values

positive copy-whole-file "$examples/io/copy_whole_file.hlo" 'Usage: copy-whole-file INPUT OUTPUT
'
printf 'hello\000Helio\n' > "$suite/example-input"
printf 'File copied.\n' > "$suite/expected"
for executable in "$suite/native output" "$suite/from-c"; do
    printf 'previous contents that must be truncated\n' > "$suite/example-output"
    status_is 0 "$executable" "$suite/example-input" "$suite/example-output"
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] &&
        cmp -s "$suite/example-input" "$suite/example-output" || fail "whole-file copy example"
done
pass copy-whole-file-with-paths

positive recoverable-whole-file "$examples/io/recoverable_whole_file.hlo" 'Usage: recoverable-whole-file INPUT OUTPUT
' 2
printf 'hello\000Helio\n' > "$suite/recoverable-input"
printf 'Copied 12 bytes.\n' > "$suite/expected"
for executable in "$suite/native output" "$suite/from-c"; do
    rm -f "$suite/recoverable-output"
    status_is 0 "$executable" "$suite/recoverable-input" "$suite/recoverable-output"
    cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] &&
        cmp -s "$suite/recoverable-input" "$suite/recoverable-output" ||
        fail "recoverable whole-file copy example"
done
pass recoverable-whole-file-copy
for executable in "$suite/native output" "$suite/from-c"; do
    rm -f "$suite/recoverable-output-missing"
    status_is 1 "$executable" "$suite/recoverable-missing" "$suite/recoverable-output-missing"
    [ ! -s "$suite/stdout" ] &&
        grep -F "read $suite/recoverable-missing failed: open (not_found): " "$suite/stderr" >/dev/null &&
        [ ! -e "$suite/recoverable-output-missing" ] ||
        fail "recoverable whole-file missing input example"
done
pass recoverable-whole-file-missing

positive process-exit-status "$examples/io/process_exit_status.hlo" 'Returning status 3 from main.
' 3
for executable in "$suite/native output" "$suite/from-c"; do
    status_is 2 "$executable" immediate
    [ ! -s "$suite/stdout" ] && [ ! -s "$suite/stderr" ] || fail "immediate exit example"
done
pass process-exit-status-immediate

positive key-hashing "$examples/basics/key_hashing.hlo" 'true
true
true
true
true
true
-4767286540954276203
'
positive typed-maps "$examples/memory/typed_maps.hlo" 'true
true
false
2
Ada
Grace
37
-1
'
positive map-storage "$examples/memory/map_storage.hlo" '2
first
second
value two
third
value one
'
positive typed-sets "$examples/memory/typed_sets.hlo" 'true
true
false
2
Ada
Grace
true
false
'
positive set-storage "$examples/memory/set_storage.hlo" '2
first1
second2
third3
third3
true
true
'
positive process-env-example "$examples/io/process_env.hlo" 'greeting=none
empty-name=none
equals-name=none
'
positive process-run-example "$examples/io/process_run.hlo" 'child: <two words>|<>
status: 7 signal: 0
missing: exec/not_found
'

positive integer-math-helpers "$examples/math/integer_math_helpers.hlo" 'abs: 7
min: -4, max: 7
clamp: 20
gcd: 6, lcm: 126
integer square root: 7
'
positive float-math-and-constants "$examples/math/float_math_and_constants.hlo" 'abs: 2.5, clamp: 1
floor: -3, ceiling: -2, round: -3
square root: 9, power: 256
sin(0): 0, cos(PI): -1
E is between 2 and 3: true
'
cat > "$suite/block-comments.hlo" <<'PROGRAM'
import io;
/* Block comments end at the first */ import/* module */math;
@uses console
/**/func/* between tokens */main() {
    io.println(8/**//2);
    io.println("/* literal */");
    // The following /* inside a line comment does nothing.
    io.println("${math.isqrt(16) /* } // " /* remain comment text
        until the first closing delimiter */ + 1}");
}/* trailing comment */
PROGRAM
positive block-comments "$suite/block-comments.hlo" '4
/* literal */
5
'
positive is-prime-example "$examples/algorithms/primality_by_trial_division.hlo" '-7: false
0: false
1: false
2: true
3: true
4: false
17: true
25: false
49: false
97: true
221: false
'
positive sieve-example "$examples/algorithms/sieve_of_eratosthenes.hlo" '2 3 5 7 11 13 17 19 23 29
10 primes up to 30
'
positive math-demo-example "$examples/math/named_arguments_in_math.hlo" 'gcd(42, 18) = 6
lcm(42, 18) = 126
clamp_int = 20
clamp_float = 1
sqrt(81) = 9
sin(0) = 0
cos(angle) = -1
pow(2, 8) = 256
angle is PI: true
'

positive recoverable-errors-example "$examples/recoverable-errors/result_success_and_error.hlo" 'half: 21
error: expected an even integer
'

cat > "$suite/text-parsing-boundaries.hlo" <<'PROGRAM'
import io;
import text;
@uses console
func byte_or_missing(text: string, index: int) {
    match text.byte(text, index) {
        some(value) { io.println(value); }
        none { io.println(-1); }
    }
}
@uses console
func slice_length(text: string, start: int, end: int) {
    match text.slice(text, start, end) {
        some(value) { io.println(value.len); }
        none { io.println(-1); }
    }
}
@uses console
func integer(text: string) {
    match text.parse_int(text) { some(value) { io.println(value); } none { io.println(-1); } }
}
@uses console
func floating(text: string) {
    match text.parse_float(text) { some(value) { io.println(value); } none { io.println(-1.0); } }
}
@uses console
func main() {
    val bytes = "\0x";
    byte_or_missing(bytes, 0);
    byte_or_missing(bytes, bytes.len);
    slice_length(bytes, 0, 0);
    slice_length(bytes, bytes.len, bytes.len);
    slice_length(bytes, 1, 0);
    slice_length(bytes, 0, bytes.len + 1);
    integer("+17");
    integer("");
    integer("12x");
    integer("9223372036854775808");
    floating(".5");
    floating("1e9999");
    floating("0x1");
    floating("1.0x");
}
PROGRAM
positive text-parsing-boundaries "$suite/text-parsing-boundaries.hlo" '0
-1
0
0
-1
-1
17
-1
-1
-1
0.5
-1
-1
-1
'

cat > "$suite/text-receiver-calls.hlo" <<'PROGRAM'
import array;
import io;

struct Fields { byte: int, slice: string }

@uses console
func source(label: string) -> string {
    io.println("recv $label");
    label;
}
@uses console
func index(value: int) -> int {
    io.println("idx $value");
    value;
}
func slice_of(n: int) -> option[string] {
    val held = "x${n}\0tail";
    held.slice(1, 7);
}
func slice_of_named_array(n: int) -> option[string] {
    val array = "x${n}\0tail";
    array.slice(1, 7);
}
func array_parameter(array: string) -> option[string] {
    array.slice(0, 2);
}
@uses console
func shadowed_receivers() -> int {
    val fields = Fields { byte: 65, slice: "field" };
    io.println(fields.byte);
    io.println(fields.slice);
    val array = source("array");
    match array.slice(0, 1) { some(part) { io.println(part); } none { io.println("invalid"); } }
    val io = "AB";
    match io.byte(1) { some(value) { return value; } none { return -1; } }
}
@uses console
func main() {
    val text = "A\0BC";
    match text.byte(1) { some(value) { io.println(value); } none { io.println(-1); } }
    match text.byte(-1) { some(value) { io.println(value); } none { io.println(-1); } }
    match text.byte(5) { some(value) { io.println(value); } none { io.println(-1); } }
    match text.slice(2, 4) { some(part) { io.println(part.len); } none { io.println(-1); } }
    match text.slice(4, 2) { some(part) { io.println(part); } none { io.println("invalid"); } }
    match text.slice(0, 5) { some(part) { io.println(part); } none { io.println("invalid"); } }
    match "AB".slice(1, 1) { some(part) { io.println(part.len); } none { io.println("invalid"); } }
    match source("byte").byte(index(1)) { some(value) { io.println(value); } none { io.println(-1); } }
    match source("slice").slice(index(1), index(4)) { some(part) { io.println(part); } none { io.println("invalid"); } }
    match "Hello".slice(1, 4) { some(part) { io.println(part); } none { io.println("invalid"); } }
    match slice_of(3) { some(part) { io.println(part.len); match part.byte(0) { some(value) { io.println(value); } none { io.println(-1); } } } none { io.println("none"); } }
    var saved = "";
    for i in 0..2 {
        val row = "row $i";
        match row.slice(0, 5) { some(part) { saved = part; } none {} }
    }
    io.println(saved);
    var named = "";
    for i in 0..2 {
        val array = "named $i";
        match array.slice(0, 7) { some(part) { named = part; } none {} }
    }
    io.println(named);
    match slice_of_named_array(3) { some(part) { io.println(part.len); match part.byte(0) { some(value) { io.println(value); } none { io.println(-1); } } } none { io.println("none"); } }
    match array_parameter("ABC") { some(part) { io.println(part); } none { io.println("invalid"); } }
    io.println(shadowed_receivers());
    var values = array.alloc(2, 7);
    val view = array.slice(values, 0, 1);
    io.println(view[0]);
}
PROGRAM
positive text-receiver-calls "$suite/text-receiver-calls.hlo" '0
-1
-1
2
invalid
invalid
0
recv byte
idx 1
121
recv slice
idx 1
idx 4
lic
ell
6
51
row 1
named 1
6
51
AB
65
field
recv array
a
66
7
'

negative receiver-byte-parentheses-free 'func main() { "A".byte; }' 1:19 "unknown field 'byte'" 'func main() { "A".byte; }' '                  ^^^^'
negative receiver-slice-parentheses-free 'func main() { "A".slice; }' 1:19 "unknown field 'slice'" 'func main() { "A".slice; }' '                  ^^^^^'
negative receiver-byte-arity 'func main() { "A".byte(); }' 1:19 'wrong argument count' 'func main() { "A".byte(); }' '                  ^^^^'
negative receiver-slice-arity 'func main() { "A".slice(0); }' 1:19 'wrong argument count' 'func main() { "A".slice(0); }' '                  ^^^^^'
negative receiver-byte-type 'func main() { "A".byte("x"); }' 1:24 'type mismatch: expected int, got string' 'func main() { "A".byte("x"); }' '                       ^^^'
negative receiver-slice-type 'func main() { "A".slice(0, "x"); }' 1:28 'type mismatch: expected int, got string' 'func main() { "A".slice(0, "x"); }' '                           ^^^'
negative receiver-byte-non-string 'func main() { 1.byte(0); }' 1:15 'type mismatch: expected string, got int' 'func main() { 1.byte(0); }' '              ^'
negative receiver-zeroarg-type 'func main() { 1.sqrt; }' 1:15 'type mismatch: expected float, got int' 'func main() { 1.sqrt; }' '              ^'
negative receiver-zeroarg-paren-type 'func main() { "A".sqrt(); }' 1:15 'type mismatch: expected float, got string' 'func main() { "A".sqrt(); }' '              ^^^'
negative receiver-zeroarg-isqrt-type 'func main() { 1.0.isqrt; }' 1:15 'type mismatch: expected int, got float' 'func main() { 1.0.isqrt; }' '              ^^^'
negative receiver-zeroarg-capacity-type 'func main() { "A".capacity; }' 1:15 'expected an owned typed array' 'func main() { "A".capacity; }' '              ^^^'
negative receiver-zeroarg-len-parens 'func main() { "A".len(); }' 1:19 "unknown field 'len'" 'func main() { "A".len(); }' '                  ^^^'

cat > "$suite/tagged-values.hlo" <<'PROGRAM'
import io;
struct Reading { value: option[int] }

@uses console
func sample(found: bool) -> option[int] {
    io.println("sample");
    if found { tag option[int].some(42); } else { tag option[int].none(); };
}

func render(reading: Reading = Reading { value: tag option[int].none() }) -> int {
    match reading.value {
        none { return -1; }
        some(value) { value; }
    };
}

@uses console
func main() {
    val readings = [Reading { value: sample(true) }, Reading { value: sample(false) }];
    for i in 0..readings.len { io.println(render(readings[i])); }
    io.println(render());
    val nested = tag result[string, option[int]].err(tag option[int].some(9));
    match nested {
        err(optional) {
            match optional { some(value) { io.println(value); } none { io.println(0); } }
        }
        ok(text) { io.println(text); }
    }
}
PROGRAM
positive tagged-values "$suite/tagged-values.hlo" 'sample
sample
42
-1
-1
9
'

negative parse-int-match-exhaustiveness 'import io;
import text;
func main() { match text.parse_int("1") { some(value) { io.println(value); } } }' 3:15 'match requires both some and none cases' 'func main() { match text.parse_int("1") { some(value) { io.println(value); } } }' '              ^^^^^'

cat > "$suite/tagged-memory.hlo" <<'PROGRAM'
import array;
import io;
func read_twice(wrapped: result[view[int], int]) -> int {
    val first = match wrapped {
        ok(part) { part[0]; }
        err(code) { code; }
    };
    match wrapped {
        ok(part) { return first + part[0]; }
        err(code) { return code; }
    }
}

func unwrap(wrapped: option[owned[int]], absent: int) -> int {
    match wrapped {
        some(handle) { handle[0]; }
        none { absent; }
    };
}

@uses console
func main() {
    arena storage {
        val handle = array.alloc(storage, 2, 7);
        val original_view = array.slice(handle, 0, 2);
        val wrapped = tag option[owned[int]].some(handle);
        val owned_again = match wrapped {
            some(payload) { payload; }
            none { array.alloc(storage, 1, 0); }
        };
        io.println(unwrap(tag option[owned[int]].some(owned_again), -1));
        io.println(unwrap(tag option[owned[int]].none(), -1));
        var borrowed = tag result[view[int], int].err(0);
        {
            val copy = tag result[view[int], int].ok(original_view);
            borrowed = copy;
        }
        io.println(read_twice(borrowed));
        io.println(read_twice(borrowed));
    }
}
PROGRAM
positive tagged-memory "$suite/tagged-memory.hlo" '7
-1
14
14
'

cat > "$suite/contextual-constructors.hlo" <<'PROGRAM'
import text;
import io;
struct Reading { value: option[int] }

@uses console
func mark(value: int) -> int { io.println("mark $value"); value; }

func parse_amount(line: string) -> result[int, string] {
    val amount = line.parse_int()? else return err("invalid integer");
    if amount < 0 { return err("amount out of range"); }
    ok(amount);
}

func describe(value: result[int, string]) -> string {
    match value {
        ok(number) { "ok $number"; }
        err(reason) { "err $reason"; }
    };
}

func lookup(found: bool) -> option[string] {
    if found { some("day"); } else { none(); };
}

@uses console
func show(value: option[string]) {
    match value {
        some(name) { io.println(name); }
        none { io.println("missing"); }
    }
}

func branch(flag: bool) -> result[int, string] {
    if flag { ok(1); } else { err("no"); };
}

@uses console
func main() {
    val explicit: result[int, string] = ok(mark(7));
    io.println(describe(explicit));
    io.println(describe(parse_amount("42")));
    io.println(describe(parse_amount("x")));
    io.println(describe(parse_amount("-1")));
    show(some("value"));
    show(none());
    show(lookup(false));
    var chosen: option[int] = none();
    chosen = some(3);
    match chosen { some(n) { io.println(n); } none { io.println(-1); } }
    val box = Reading { value: some(9) };
    match box.value { some(n) { io.println(n); } none {} }
    val list: [option[int]; 2] = [some(1), none()];
    match list[1] { some(n) { io.println(n); } none { io.println("empty"); } }
    val nested: result[option[int], string] = ok(some(5));
    match nested {
        ok(inner) { match inner { some(n) { io.println(n); } none {} } }
        err(reason) { io.println(reason); }
    }
    io.println(describe(branch(true)));
    io.println(describe(branch(false)));
    io.println(describe(ok(8)));
}
PROGRAM
positive contextual-constructors "$suite/contextual-constructors.hlo" 'mark 7
ok 7
ok 42
err invalid integer
err amount out of range
value
missing
missing
3
9
empty
5
ok 1
err no
ok 8
'

cat > "$suite/contextual-collisions.hlo" <<'PROGRAM'
import io;
func ok(value: int) -> result[int, string] {
    tag result[int, string].ok(value + 10);
}
func err(value: int) -> int { value * 2; }
func some(value: int) -> int { value - 1; }
func none() -> int { 5; }
@uses console
func main() {
    val chosen: result[int, string] = ok(1);
    match chosen { ok(n) { io.println(n); } err(reason) { io.println(reason); } }
    io.println(err(2));
    io.println(some(3));
    io.println(none());
    val explicit: option[int] = tag option[int].some(7);
    match explicit { some(n) { io.println(n); } none {} }
}
PROGRAM
positive contextual-collisions "$suite/contextual-collisions.hlo" '11
4
2
5
7
'

negative contextual-ambiguous 'func main() { val value = some(1); }' 1:27 'contextual constructor '"'"'some'"'"' requires an expected option or result type; use tag option[T].some(value)' 'func main() { val value = some(1); }' '                          ^^^^'
negative contextual-non-tagged-context 'func main() { val value: int = ok(1); }' 1:32 'contextual constructor '"'"'ok'"'"' requires an option or result type, got int; use tag result[T, E].ok(value)' 'func main() { val value: int = ok(1); }' '                               ^^'
negative contextual-wrong-variant 'func main() { val value: option[int] = ok(1); }' 1:40 'invalid variant '"'"'ok'"'"' for option[int]' 'func main() { val value: option[int] = ok(1); }' '                                       ^^'
negative contextual-wrong-payload 'func main() { val value: result[int, string] = ok("wrong"); }' 1:51 'type mismatch: expected int, got string' 'func main() { val value: result[int, string] = ok("wrong"); }' '                                                  ^^^^^^^'
negative contextual-missing-payload 'func main() { val value: option[int] = some(); }' 1:40 'variant requires a payload' 'func main() { val value: option[int] = some(); }' '                                       ^^^^'
negative contextual-extra-payload 'func main() { val value: option[int] = none(1); }' 1:40 'variant does not accept a payload' 'func main() { val value: option[int] = none(1); }' '                                       ^^^^'
negative contextual-user-function-wins 'func ok(value: int) -> int { value; } func main() { val value: result[int, string] = ok(1); }' 1:86 'type mismatch: expected result[int, string], got int' 'func ok(value: int) -> int { value; } func main() { val value: result[int, string] = ok(1); }' '                                                                                     ^^'
negative contextual-nested-mismatch 'func bad() -> result[int, option[int]] { ok(ok(1)); } func main() {}' 1:45 'contextual constructor '"'"'ok'"'"' requires an option or result type, got int; use tag result[T, E].ok(value)' 'func bad() -> result[int, option[int]] { ok(ok(1)); } func main() {}' '                                            ^^'
negative contextual-view-escape 'import array;
func main() { var out: option[view[int]] = none(); arena a { out = some(array.slice(array.alloc(a, 1, 9), 0, 1)); } }' 2:68 'scoped value would escape its arena' 'func main() { var out: option[view[int]] = none(); arena a { out = some(array.slice(array.alloc(a, 1, 9), 0, 1)); } }' '                                                                   ^^^^'
negative contextual-owned-moved 'import array;
func main() { arena a { val data = array.alloc(a, 1, 0); val wrapped: option[owned[int]] = some(data); val copy = data; } }' 2:115 'use of moved owned handle '"'"'data'"'"'' 'func main() { arena a { val data = array.alloc(a, 1, 0); val wrapped: option[owned[int]] = some(data); val copy = data; } }' '                                                                                                                  ^^^^'
negative contextual-fallback-escape 'import array;
func f(m: arena) -> result[int, owned[int]] in m { val x = (tag option[int].none())? else return err(array.alloc(1, 0)); ok(2); } func main() {}' 2:98 'scoped value would escape its arena' 'func f(m: arena) -> result[int, owned[int]] in m { val x = (tag option[int].none())? else return err(array.alloc(1, 0)); ok(2); } func main() {}' '                                                                                                 ^^^'

# Each cookbook recipe pairs a standalone Helio program with exact stdout.
for chapter in "$root"/doc/cookbook/[0-9][0-9]-*.md; do
    chapter_name=${chapter##*/}
    if ! awk -v prefix="$suite/cookbook-${chapter_name%.md}" '
        state == "source" {
            if ($0 == "```") {
                close(source)
                state = "expect"
            } else {
                print > source
            }
            next
        }
        state == "expect" {
            if ($0 ~ /^[[:space:]]*$/) next
            if ($0 != "```text") exit 1
            printf "%s", "" > stdout
            state = "stdout"
            next
        }
        state == "stdout" {
            if ($0 == "```") {
                close(stdout)
                state = ""
            } else {
                print > stdout
            }
            next
        }
        $0 == "```helio" {
            recipe = prefix "-" ++count
            source = recipe ".hlo"
            stdout = recipe ".stdout"
            printf "%s", "" > source
            state = "source"
        }
        END { if (state != "") exit 1 }
    ' "$chapter"; then
        fail "$chapter_name has an incomplete helio/text recipe pair"
    fi
done
set -- "$suite"/cookbook-*.hlo
[ -f "$1" ] || fail "no cookbook recipes found"
for recipe do
    label=${recipe##*/}
    # The sentinel preserves trailing newlines across command substitution.
    expected=$(cat "${recipe%.hlo}.stdout" && printf '.')
    positive "${label%.hlo}" "$recipe" "${expected%.}"
done

cat > "$suite/integer-math.hlo" <<'PROGRAM'
import io;
// The module is loaded through the standard frontend.
import math;
@uses console
func main() {
    val minimum = -9223372036854775808;
    io.println(math.abs_int(-7));
    io.println(math.min_int(-4, 7));
    io.println(math.max_int(-4, 7));
    io.println(math.clamp_int(-2, 0, 9));
    io.println(math.clamp_int(5, 0, 9));
    io.println(math.gcd(0, 0));
    io.println(math.gcd(minimum, -1));
    io.println(math.gcd(12, minimum));
    io.println(math.lcm(0, minimum));
    io.println(math.lcm(-21, 6));
    io.println(math.lcm(3037000500, 3037000500));
    io.println(math.isqrt(0));
    io.println(math.isqrt(1));
    io.println(math.isqrt(9223372030926249000));
    io.println(math.isqrt(9223372030926249001));
    io.println(math.isqrt(9223372036854775807));
}
PROGRAM
positive integer-math "$suite/integer-math.hlo" '7
-4
7
0
5
0
1
4
0
42
3037000500
0
1
3037000498
3037000499
3037000499
'

cat > "$suite/float-math.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() {
    val nan = math.sqrt(-1.0);
    val infinity = math.pow(2.0, 1024.0);
    val zero = -0.0;
    val clamped_nan = math.clamp_float(nan, 0.0, 1.0);
    io.println(nan != nan && math.sin(infinity) != math.sin(infinity));
    io.println(math.floor(nan) != math.floor(nan) && clamped_nan != clamped_nan);
    io.println(infinity > 1.7976931348623157e308 && math.sqrt(infinity) == infinity);
    io.println(math.floor(-infinity) == -infinity && math.ceil(infinity) == infinity);
    io.println(math.round(-2.5) == -3.0 && math.round(2.5) == 3.0);
    io.println(math.floor(-2.25) == -3.0 && math.ceil(-2.25) == -2.0);
    io.println(math.pow(math.sqrt(zero), -3.0) == -infinity && math.pow(math.sin(zero), -3.0) == -infinity);
    io.println(math.pow(math.ceil(-0.25), -3.0) == -infinity && math.pow(math.round(-0.25), -3.0) == -infinity);
    io.println(math.pow(math.fabs(zero), -3.0) == infinity && math.fabs(-infinity) == infinity && math.fabs(nan) != nan);
    io.println(math.pow(math.clamp_float(zero, 0.0, 1.0), -3.0) == -infinity);
    io.println(math.clamp_float(infinity, -1.0, 1.0) == 1.0 && math.clamp_float(-infinity, -1.0, 1.0) == -1.0);
    io.println(math.E == 2.718281828459045 && math.PI == 3.141592653589793);
    io.println(math.cos(0.0) == 1.0 && math.pow(nan, 0.0) == 1.0);
}
PROGRAM
positive float-math "$suite/float-math.hlo" 'true
true
true
true
true
true
true
true
true
true
true
true
true
'

cat > "$suite/no-math-import.hlo" <<'PROGRAM'
import io;
func sqrt(x: int) -> int { x; }
func isqrt() -> int { 6; }
@uses console
func main() { val PI = 3; io.println(sqrt(PI) + isqrt()); }
PROGRAM
positive math-names-opt-in "$suite/no-math-import.hlo" '9
'
cat > "$suite/qualified-math.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() {
    val PI = 0.0;
    io.println(math.sqrt(81.0));
    io.println(math.gcd(42, 18));
    io.println(math.PI > 3.0 && math.E > 2.0 && PI == 0.0);
}
PROGRAM
positive qualified-math "$suite/qualified-math.hlo" '9
6
true
'

mkdir -p "$suite/modules/nested"
cat > "$suite/modules/nested/number.hlo" <<'PROGRAM'
pub func twice(value: int) -> int { value * 2; }
PROGRAM
cat > "$suite/modules/util.hlo" <<'PROGRAM'
import "./nested/number.hlo";
pub struct Pair { value: int }
pub func make(value: int) -> Pair { Pair { value: number.twice(value) }; }
PROGRAM
cat > "$suite/modules/main.hlo" <<'PROGRAM'
import io;
import "./util.hlo";
import math;
@uses console
func main() { val pair = util.make(3); io.println(pair.value + math.isqrt(9)); }
PROGRAM
positive local-modules "$suite/modules/main.hlo" '9
'
cat > "$suite/modules/generic.hlo" <<'PROGRAM'
pub struct Box[T] { value: T; }
pub func lift[T](value: T) -> Box[T] { Box[T] { value: value }; }
PROGRAM
cat > "$suite/modules/generic-main.hlo" <<'PROGRAM'
import io;
import "./generic.hlo";
func get(box: generic.Box[int]) -> int { box.value; }
@uses console
func main() {
    val number = generic.Box[int] { value: 5 };
    io.println(get(number));
    io.println(generic.lift[string]("hi").value);
}
PROGRAM
positive generic-modules "$suite/modules/generic-main.hlo" '5
hi
'
cat > "$suite/modules/generic_private.hlo" <<'PROGRAM'
struct Secret[T] { value: T; }
PROGRAM
cat > "$suite/modules/generic_private_main.hlo" <<'PROGRAM'
import "./generic_private.hlo";
func main() { val value = generic_private.Secret[int] { value: 1 }; }
PROGRAM
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/modules/generic_private_main.hlo" -o "$suite/private-output"
grep -F "private member 'Secret'" "$suite/stderr" >/dev/null || fail "generic-private-access diagnostic"
[ ! -e "$suite/cc-invoked" ] || fail "generic-private-access reached native compilation"
pass generic-private-access
cat > "$suite/modules/private.hlo" <<'PROGRAM'
func hidden() -> int { 1; }
PROGRAM
cat > "$suite/modules/private-main.hlo" <<'PROGRAM'
import "./private.hlo";
func main() { private.hidden(); }
PROGRAM
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/modules/private-main.hlo" -o "$suite/private-output"
grep -F "private member 'hidden'" "$suite/stderr" >/dev/null || fail "module-private-access diagnostic"
[ ! -e "$suite/cc-invoked" ] || fail "module-private-access reached native compilation"
pass module-private-access
cat > "$suite/modules/mode.hlo" <<'PROGRAM'
pub enum Mode { read, write }
enum Hidden { secret }
pub func label(mode: Mode) -> string {
    match mode {
        Mode.read { "read"; }
        Mode.write { "write"; }
    };
}
PROGRAM
cat > "$suite/modules/enum_main.hlo" <<'PROGRAM'
import io;
import "./mode.hlo";
@uses console
func main() {
    val first = mode.Mode.read;
    val second = mode.Mode.write;
    io.println(mode.label(first));
    io.println(first == mode.Mode.read);
    io.println(first != second);
    match second {
        mode.Mode.read { io.println("R"); }
        mode.Mode.write { io.println("W"); }
    }
}
PROGRAM
positive module-enum "$suite/modules/enum_main.hlo" 'read
true
true
W
'
cat > "$suite/modules/private_enum_main.hlo" <<'PROGRAM'
import "./mode.hlo";
func main() { val value = mode.Hidden.secret; }
PROGRAM
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/modules/private_enum_main.hlo" -o "$suite/private-output"
grep -F "private member 'Hidden'" "$suite/stderr" >/dev/null || fail "enum-private-access diagnostic"
[ ! -e "$suite/cc-invoked" ] || fail "enum-private-access reached native compilation"
pass enum-private-access

negative unknown-module 'import extra; func main() {}' 1:8 'unknown module '"'"'extra'"'"'' 'import extra; func main() {}' '       ^^^^^'
negative math-nonexport 'import math; func main() { math.print(1); }' 1:33 'unknown export '"'"'print'"'"'' 'import math; func main() { math.print(1); }' '                                ^^^^^'
negative duplicate-path-import 'import path; import path; func main() {}' 1:21 'duplicate import' 'import path; import path; func main() {}' '                    ^^^^'
negative duplicate-math-import 'import math; import math; func main() {}' 1:21 'duplicate math import' 'import math; import math; func main() {}' '                    ^^^^'
negative math-needs-import 'func main() { math.sqrt(4.0); }' 1:15 "unknown module 'math'" 'func main() { math.sqrt(4.0); }' '              ^^^^'
negative math-native-collision 'import math; func sqrt() {} func main() {}' 1:19 'duplicate or reserved function name' 'import math; func sqrt() {} func main() {}' '                  ^^^^'
negative math-helio-collision 'import math; func gcd() {} func main() {}' 1:19 'duplicate or reserved function name' 'import math; func gcd() {} func main() {}' '                  ^^^'
negative math-private-trap 'import math; func main() { negative_isqrt(); }' 1:28 'undefined function '"'"'negative_isqrt'"'"'' 'import math; func main() { negative_isqrt(); }' '                           ^^^^^^^^^^^^^^'
negative math-wrong-type 'import math; func main() { math.sqrt(4); }' 1:38 'type mismatch: expected float, got int' 'import math; func main() { math.sqrt(4); }' '                                     ^'

cat > "$suite/isqrt-negative.hlo" <<'PROGRAM'
import io;
import process;
import math;
@uses console, process
func main() { io.println(math.isqrt(process.arg_count() - 1)); }
PROGRAM
cat > "$suite/expected" <<DIAGNOSTIC
stdlib/math.hlo:37:16: error: isqrt requires a nonnegative integer
    if n < 0 { negative_isqrt(); }
               ^^^^^^^^^^^^^^
DIAGNOSTIC
status_is 1 "$compiler" run "$suite/isqrt-negative.hlo"
[ ! -s "$suite/stdout" ] && cmp -s "$suite/expected" "$suite/stderr" ||
    fail "negative isqrt diagnostic differs from oracle"
if [ -n "$artifacts" ]; then
    sed '1s|^.*stdlib/math\.hlo:|stdlib/math.hlo:|' "$suite/stderr" > "$artifacts/isqrt-negative.raw"
fi
pass isqrt-negative

cat > "$suite/owned-write.hlo" <<'PROGRAM'
import array;
import io;
struct Sample { items: [float; 2] }
@uses console
func main() {
    arena scratch {
        val source = array.alloc(scratch, 1000, Sample { items: [1.5, 2.0] });
        val view = array.slice(source, 998, 1000);
        var moved = source;
        moved[999].items[1] += 7.25;
        moved[998] = Sample { items: [3.0, 4.0] };
        io.println(view[0].items[0]);
        io.println(view[1].items[1]);
    }
}
PROGRAM
positive owned-write "$suite/owned-write.hlo" '3
9.25
'
negative owned-val-write 'import array;
func main() { arena a { val x = array.alloc(a, 1, 0); x[0] = 1; } }' 2:60 'cannot assign through a val binding' 'func main() { arena a { val x = array.alloc(a, 1, 0); x[0] = 1; } }' '                                                           ^'

cat > "$suite/expression.hlo" <<'PROGRAM'
import io;
func twice(x: int) -> int { x * 2; }
@uses console
func main() -> int {
    // Comments, leading zeroes, scientific notation and operator precedence.
    io.println(twice(002 + 3 * 4) % 9);
    io.println(6.25e-1 + 1.25);
    io.println(!false && 1 < 2 || false);
    io.println("a" + "b" == "ab");
    io.println("a\0b" < "a\0c");
    io.println("say \"hi\" \\");
    io.println("héllo??!");
    io.println(-9223372036854775808);
    var x = 1;
    io.println(x + (x = 3));
    io.println(false && (x = 20) == 20);
    io.println(true || (x = 30) == 30);
    io.println(x);
    { val x = if false { 6; } else if true { 7; } else { 8; }; io.println(x); }
    io.println(x);
    37;
}
PROGRAM
positive expressions "$suite/expression.hlo" '1
1.875
true
true
true
say "hi" \
héllo??!
-9223372036854775808
4
false
true
3
7
3
' 37

cat > "$suite/interpolation.hlo" <<'PROGRAM'
import io;
struct Point { x: int }
func format_point(p: Point) -> string { "Point(${p.x})"; }
@uses console
func main() {
    val name = "Helio";
    val count = -9223372036854775808;
    io.println("hi $name: $count, ${1.25}, ${!false}");
    io.println("\$name \${1} $5 \\$name");
    io.println("héllo ${"inner ${"}"}"} ${""}end");
    io.println("a${"\0"}b" == "a\0b");
    io.println("${if true { // brace in comment: }
        format_point(Point { x: 7 });
    } else { ""; }}");
    var x = 0;
    io.println("$x${x += 1}${x += 1}$x");
}
PROGRAM
positive interpolation "$suite/interpolation.hlo" 'hi Helio: -9223372036854775808, 1.25, true
$name ${1} $5 \Helio
héllo inner } end
true
Point(7)
0122
'

cat > "$suite/interpolation-lifetime.hlo" <<'PROGRAM'
import io;
struct Message { text: string }
func build_message(use_early: bool) -> Message {
    val local = "value";
    Message { text: "$local=${if use_early { return Message { text: "early" }; } else { 42; }}" };
}
@uses console
func main() {
    var outside = "";
    {
        val inside = build_message(false);
        outside = "(${inside.text})";
    }
    io.println(outside);
    io.println(build_message(true).text);
    for i in 0..4 {
        io.println("$i:${if i < 2 { continue; } else if i == 3 { break; } else { i; }}");
    }
}
PROGRAM
positive interpolation-lifetime "$suite/interpolation-lifetime.hlo" '(value=42)
early
2:2
'

cat > "$suite/named-defaults.hlo" <<'PROGRAM'
import io;
func greet(name: string = "world", count: int = (2 + 1) * 3) -> string { "$name:$count"; }
func number(a: int, b: int = 2, c: int) -> int { a * 100 + b * 10 + c; }
func countdown(n: int, step: int = 1) -> int {
    if n <= 0 { 0; } else { 1 + countdown(n: n - step); };
}
@uses console
func main() {
    io.println(greet());
    io.println(greet(count: 1));
    io.println(greet("hello", count: 2));
    io.println(number(c: 3, a: 1));
    io.println(number(5, 6, c: 7,));
    var x = 0;
    io.println(number(c: x += 1, a: x += 1, b: x += 1));
    io.println(number(c: number(a: 0, c: 1), a: 2));
    io.println(countdown(step: 2, n: 4));
    io.println(later(suffix: "!"));
    io.println(later());
}
func later(prefix: string = "n=${2 * 3}", suffix: string = "?") -> string { "$prefix$suffix"; }
PROGRAM
positive named-defaults "$suite/named-defaults.hlo" 'world:9
world:1
hello:2
123
567
231
241
3
n=6!
n=6?
'

cat > "$suite/default-constants.hlo" <<'PROGRAM'
import io;
struct Pair { numbers: [int; 2], label: string }
func with_pair(p: Pair = Pair { numbers: [4, 7], label: "x" }, f: float = - -1.25) -> string {
    "${p.label}:${p.numbers[1]}:$f";
}
func with_index(n: int = [3, 8][1], flag: bool = if 2 > 1 { !false && true; } else { [false][2]; }) -> string {
    "$n/$flag";
}
func lazy(n: int = 1 / 0) -> int { n; }
@uses console
func main() {
    io.println(with_pair());
    io.println(with_index());
    io.println(lazy(5));
}
PROGRAM
positive default-constants "$suite/default-constants.hlo" 'x:7:1.25
8/true
5
'

cat > "$suite/control.hlo" <<'PROGRAM'
import io;
import process;
func choose(x: bool) -> int {
    if x { return 9; } else { 6; };
}
func early(x: bool) -> int {
    if x { return 4; } else { return 5; };
}
@uses console, process
func main() {
    var count = 0;
    var limit = 5;
    for i in 0..limit {
        limit = 1;
        if i == 1 { continue; }
        if i == 4 { break; }
        count += i;
    }
    for count > 0 { count -= 1; }
    if !(count == 0) { process.exit_code(9); }
    if false { io.println(100); } else if true { io.println(early(false)); }
    io.println(choose(true));
    io.println(choose(false));
}
PROGRAM
positive control "$suite/control.hlo" '5
9
6
'

cat > "$suite/return-paths.hlo" <<'PROGRAM'
import io;
@uses console
func choose(first: bool, second: bool) -> int {
    if first { { return 1; } } else if second { return 2; } else { return 3; };
    io.println(99);
    "dead tail";
}
@uses console
func discard(flag: bool) {
    if flag { io.println(4); 9; } else { io.println(5); false; };
}
@uses console
func main() {
    io.println(choose(true, false));
    io.println(choose(false, true));
    io.println(choose(false, false));
    discard(true);
    discard(false);
}
PROGRAM
positive return-paths "$suite/return-paths.hlo" '1
2
3
4
5
'

cat > "$suite/block-scopes.hlo" <<'PROGRAM'
import io;
@uses console
func shadow(x: int) {
    { var x = x + 1; x += 1; io.println(x); }
    { val x = x + 3; io.println(x); }
    io.println(x);
}
@uses console
func main() {
    shadow(4);
    var i = 2;
    for i in i..3 {
        { var i = i; i += 8; io.println(i); }
        io.println(i);
    }
    i += 3;
    io.println(i);
}
PROGRAM
positive block-scopes "$suite/block-scopes.hlo" '6
7
4
10
2
5
'

cat > "$suite/nested.hlo" <<'PROGRAM'
import io;
func pack(left: int, right: int) -> int { left * 10 + right; }
@uses console
func main() {
    var x = 2;
    io.println(pack(x, x = 5));
    var hits = 0;
    for i in 0..4 {
        for if i < 2 { continue; } else { false; } {}
        hits += 1;
    }
    io.println(hits);
}
PROGRAM
positive evaluation-order "$suite/nested.hlo" '25
2
'

cat > "$suite/values.hlo" <<'PROGRAM'
import io;
struct Bucket { points: [Point; 2]; }
struct Point { x: int; }
func copy(input: Bucket) -> Bucket { input; }
@uses console
func main() {
    var bucket = Bucket { points: [Point { x: 1 }, Point { x: 2 }] };
    val saved = copy(bucket);
    bucket.points[0].x = 3;
    io.println(saved.points[0].x);
    io.println(bucket.points[0].x);
    io.println(bucket.points.len);
    var grid = [[2, 3], [4, 5]];
    grid[1][0] -= 3;
    io.println(grid[1][0]);
    io.println([if true { 9; } else { 4; }][0]);
}
PROGRAM
positive value-semantics "$suite/values.hlo" '1
3
2
1
9
'

cat > "$suite/io.hlo" <<'PROGRAM'
import io;
import process;
@uses console, filesystem, process
func main() {
    if process.arg_count() != 2 { process.exit_code(2); }
    val contents = io.read_file(process.arg_at(0));
    io.write_file(process.arg_at(1), contents + "\0tail");
    io.println(contents);
    process.exit_code(23);
}
PROGRAM
printf 'alpha\000beta' > "$suite/input"
printf 'alpha\000beta\n' > "$suite/expected"
printf 'alpha\000beta\000tail' > "$suite/expected-file"
status_is 0 "$compiler" build "$suite/io.hlo" -o "$suite/io"
status_is 23 "$suite/io" "$suite/input" "$suite/output"
cmp -s "$suite/expected" "$suite/stdout" && cmp -s "$suite/expected-file" "$suite/output" ||
    fail "runtime file and argument I/O"
pass file-and-argument-io

cat > "$suite/standard-streams.hlo" <<'PROGRAM'
import io;
@uses console
func main() {
    for true {
        match io.read_line() {
            some(line) {
                io.println(line);
                io.eprint("stderr: ");
                io.eprintln(line);
            }
            none { break; }
        }
    }
}
PROGRAM
printf 'first\000line\n\nlast' > "$suite/standard-input"
printf 'first\000line\n\nlast\n' > "$suite/expected-stdout"
printf 'stderr: first\000line\nstderr: \nstderr: last\n' > "$suite/expected-stderr"
status_is 0 "$compiler" build "$suite/standard-streams.hlo" -o "$suite/standard-streams"
status_is 0 sh -c '"$1" < "$2"' sh "$suite/standard-streams" "$suite/standard-input"
cmp -s "$suite/expected-stdout" "$suite/stdout" && cmp -s "$suite/expected-stderr" "$suite/stderr" ||
    fail "standard streams native output"
status_is 0 "$compiler" emit-c "$suite/standard-streams.hlo"
[ ! -s "$suite/stderr" ] || fail "standard streams emit-c stderr"
cp "$suite/stdout" "$suite/standard-streams.c"
grep -q 'h_read_line_in(h_iteration_' "$suite/standard-streams.c" || fail "stdin iteration storage"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/standard-streams.c" -o "$suite/standard-streams-c" -lm
status_is 0 sh -c '"$1" < "$2"' sh "$suite/standard-streams-c" "$suite/standard-input"
cmp -s "$suite/expected-stdout" "$suite/stdout" && cmp -s "$suite/expected-stderr" "$suite/stderr" ||
    fail "standard streams emitted C output"
pass standard-input-output-and-error

cat > "$suite/streaming-files.hlo" <<'PROGRAM'
import io;
import process;
@uses filesystem, process
func main() {
    val input = io.file_open_read(process.arg_at(0));
    val output = io.file_open_write(process.arg_at(1));
    for true {
        match io.file_read_line(input) {
            some(line) {
                io.file_write(output, line);
                io.file_write(output, "\n");
            }
            none { break; }
        }
    }
    io.file_close(input);
    io.file_close(output);
    val appended = io.file_open_append(process.arg_at(1));
    io.file_write(appended, "tail\0");
    io.file_close(appended);
}
PROGRAM
printf 'first\000line\n\nlast' > "$suite/stream-input"
printf 'old contents that must be truncated' > "$suite/stream-output"
printf 'first\000line\n\nlast\ntail\000' > "$suite/expected-stream-output"
status_is 0 "$compiler" build "$suite/streaming-files.hlo" -o "$suite/streaming-files"
status_is 0 "$suite/streaming-files" "$suite/stream-input" "$suite/stream-output"
cmp -s "$suite/expected-stream-output" "$suite/stream-output" && [ ! -s "$suite/stderr" ] ||
    fail "streaming files native output"
printf 'old contents that must be truncated' > "$suite/stream-output-c"
status_is 0 "$compiler" emit-c "$suite/streaming-files.hlo"
[ ! -s "$suite/stderr" ] || fail "streaming files emit-c stderr"
cp "$suite/stdout" "$suite/streaming-files.c"
grep -q 'h_file_read_line_in(h_iteration_' "$suite/streaming-files.c" || fail "file iteration storage"
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/streaming-files.c" -o "$suite/streaming-files-c" -lm
status_is 0 "$suite/streaming-files-c" "$suite/stream-input" "$suite/stream-output-c"
cmp -s "$suite/expected-stream-output" "$suite/stream-output-c" && [ ! -s "$suite/stderr" ] ||
    fail "streaming files emitted C output"
pass streaming-files

negative wrong-type 'func main() { val x: int = true; }' 1:28 'type mismatch: expected int, got bool' 'func main() { val x: int = true; }' '                           ^^^^'
negative val-reassignment 'func main() { val x = 1; x += 2; }' 1:28 'cannot assign through a val binding' 'func main() { val x = 1; x += 2; }' '                           ^^'
negative val-element 'func main() { val a = [1]; a[0] = 3; }' 1:33 'cannot assign through a val binding' 'func main() { val a = [1]; a[0] = 3; }' '                                ^'
negative undefined 'import io;
func main() { io.println(missing); }' 2:26 'undefined binding '"'"'missing'"'"'' 'func main() { io.println(missing); }' '                         ^^^^^^^'
negative arity 'import io;
func main() { io.println(); }' 2:18 'wrong argument count' 'func main() { io.println(); }' '                 ^^^^^^^'
negative read-line-arity 'import io;
func main() { io.read_line(1); }' 2:18 'wrong argument count' 'func main() { io.read_line(1); }' '                 ^^^^^^^^^'
negative file-write-type 'import io;
func main() { io.file_write("not-a-file", "text"); }' 2:29 'type mismatch: expected int, got string' 'func main() { io.file_write("not-a-file", "text"); }' '                            ^^^^^^^^^^^^'
negative error-print-aggregate 'import io;
func main() { io.eprintln([1]); }' 2:27 'print expects a primitive value' 'func main() { io.eprintln([1]); }' '                          ^'
negative undefined-function 'func main() { missing(); }' 1:15 'undefined function '"'"'missing'"'"'' 'func main() { missing(); }' '              ^^^^^^^'
negative excess-argument 'import process;
func main() { process.arg_count(missing); }' 2:23 'wrong argument count' 'func main() { process.arg_count(missing); }' '                      ^^^^^^^^^'
negative wrong-argument-type 'import process;
func main() { process.arg_at(true); }' 2:30 'type mismatch: expected int, got bool' 'func main() { process.arg_at(true); }' '                             ^^^^'
negative aggregate-print 'import io;
func main() { io.println([1]); }' 2:26 'print expects a primitive value' 'func main() { io.println([1]); }' '                         ^'
negative nominal-argument-type 'struct A { x: int }
struct B { x: int }
func f(a: A) {}
func main() { f(B { x: 1 }); }' 4:17 'type mismatch: expected A, got B' 'func main() { f(B { x: 1 }); }' '                ^'
negative duplicate-field-initializer 'struct A { x: int }
func main() { val a = A { x: 1, x: missing }; }' 2:33 'duplicate field initializer' 'func main() { val a = A { x: 1, x: missing }; }' '                                ^'
negative duplicate 'func main() { var x = 1; val x = 2; }' 1:30 'duplicate binding' 'func main() { var x = 1; val x = 2; }' '                             ^'
negative mixed-numeric 'import io;
func main() { io.println(2 + 2.5); }' 2:28 'type mismatch: expected int, got float' 'func main() { io.println(2 + 2.5); }' '                           ^'
negative bad-operator 'import io;
func main() { io.println(true + false); }' 2:31 'arithmetic requires numeric operands' 'func main() { io.println(true + false); }' '                              ^'
negative bad-index-type 'import io;
func main() { io.println([3][false]); }' 2:30 'type mismatch: expected int, got bool' 'func main() { io.println([3][false]); }' '                             ^^^^^'
negative bad-condition 'import io;
func main() { if 3 { io.println(1); } }' 2:18 'type mismatch: expected bool, got int' 'func main() { if 3 { io.println(1); } }' '                 ^'
negative if-expression-missing-else 'func main() { val n = if true { 1; }; }' 1:23 'if expression requires an else branch' 'func main() { val n = if true { 1; }; }' '                      ^^'
negative if-chain-missing-else 'func main() { val n = if true { 1; } else if false { 2; }; }' 1:43 'if expression requires an else branch' 'func main() { val n = if true { 1; } else if false { 2; }; }' '                                          ^^'
negative if-expression-branch-type 'func main() { val n = if true { 1; } else { "one"; }; }' 1:43 'type mismatch: expected int, got string' 'func main() { val n = if true { 1; } else { "one"; }; }' '                                          ^'
negative if-expression-void-branch 'import io;
func main() { val n = if true { 1; } else { io.println(0); }; }' 2:43 'type mismatch: expected int, got void' 'func main() { val n = if true { 1; } else { io.println(0); }; }' '                                          ^'
negative missing-return 'func main() -> int {}' 1:6 'missing return value' 'func main() -> int {}' '     ^^^^'
negative partial-return 'func main() -> int { if true { return 1; } }' 1:6 'missing return value' 'func main() -> int { if true { return 1; } }' '     ^^^^'
negative loop-only-return 'func main() -> int { for true { return 1; } }' 1:6 'missing return value' 'func main() -> int { for true { return 1; } }' '     ^^^^'
negative wrong-return-type 'func main() -> int { return true; }' 1:22 'type mismatch: expected int, got bool' 'func main() -> int { return true; }' '                     ^^^^^^'
negative wrong-tail-type 'func main() -> int { true; }' 1:22 'type mismatch: expected int, got bool' 'func main() -> int { true; }' '                     ^^^^'
negative missing-final-expression-semicolon 'func main() -> int { 0 }' 1:24 'expected ;' 'func main() -> int { 0 }' '                       ^'
negative missing-value-return-semicolon 'func main() -> int { return 0 }' 1:31 'expected ;' 'func main() -> int { return 0 }' '                              ^'
negative missing-void-return-semicolon 'func main() { return }' 1:22 'expected ;' 'func main() { return }' '                     ^'
negative missing-final-call-semicolon 'import io;
func main() { io.println(0) }' 2:29 'expected ;' 'func main() { io.println(0) }' '                            ^'
negative missing-if-branch-semicolon 'func main() { val n = if true { 1 } else { 0; }; }' 1:35 'expected ;' 'func main() { val n = if true { 1 } else { 0; }; }' '                                  ^'
negative missing-match-arm-semicolon 'func main() { val n = match (tag option[int].none()) { none { 0 } some(x) { x; } }; }' 1:65 'expected ;' 'func main() { val n = match (tag option[int].none()) { none { 0 } some(x) { x; } }; }' '                                                                ^'
negative standalone-if-missing-return 'func main() -> int { if true { 1; } else { 0; } }' 1:6 'missing return value' 'func main() -> int { if true { 1; } else { 0; } }' '     ^^^^'
negative bare-nonvoid-return 'func main() -> int { return; }' 1:22 'type mismatch: expected int, got void' 'func main() -> int { return; }' '                     ^^^^^^'
negative unreachable-statement 'import io;
func main() { return; io.println(dead); }' 2:34 'undefined binding '"'"'dead'"'"'' 'func main() { return; io.println(dead); }' '                                 ^^^^'
negative unreachable-tail 'func main() -> int { return 1; dead; }' 1:32 'undefined binding '"'"'dead'"'"'' 'func main() -> int { return 1; dead; }' '                               ^^^^'
negative branch-scope 'import io;
func main() { if true { val a = 1; } else { io.println(a); } }' 2:56 'undefined binding '"'"'a'"'"'' 'func main() { if true { val a = 1; } else { io.println(a); } }' '                                                       ^'
negative range-scope 'import io;
func main() { for i in 0..1 {} io.println(i); }' 2:43 'undefined binding '"'"'i'"'"'' 'func main() { for i in 0..1 {} io.println(i); }' '                                          ^'
negative parameter-redeclaration 'func f(x: int) { var x = 2; } func main() {}' 1:22 'duplicate binding' 'func f(x: int) { var x = 2; } func main() {}' '                     ^'
negative range-redeclaration 'func main() { for i in 0..1 { var i = 2; } }' 1:35 'duplicate binding' 'func main() { for i in 0..1 { var i = 2; } }' '                                  ^'
negative parameter-assignment 'func f(x: int) { x = 2; } func main() {}' 1:20 'cannot assign through a val binding' 'func f(x: int) { x = 2; } func main() {}' '                   ^'
negative range-assignment 'func main() { for i in 0..1 { i += 1; } }' 1:33 'cannot assign through a val binding' 'func main() { for i in 0..1 { i += 1; } }' '                                ^^'
negative void-binding 'import io;
func main() { var x = io.println(1); }' 2:19 'binding cannot have type void' 'func main() { var x = io.println(1); }' '                  ^'
negative continue-outside-loop 'func main() { for false {} continue; }' 1:28 'continue outside a loop' 'func main() { for false {} continue; }' '                           ^^^^^^^^'
negative break-in-own-loop-condition 'func main() { for if true { break; } else { false; } {} }' 1:29 'break outside a loop' 'func main() { for if true { break; } else { false; } {} }' '                            ^^^^^'
negative invalid-entry-signature 'func main(x: int) {}' 1:6 'main must take no parameters and return int or void' 'func main(x: int) {}' '     ^^^^'
negative recursive-type 'struct A { a: A } func main() {}' 1:8 'recursive value type' 'struct A { a: A } func main() {}' '       ^'
negative lexer 'func main() { # }' 1:15 'unexpected character' 'func main() { # }' '              ^'
negative unterminated 'import io;
func main() { io.println("hi); }' 2:26 'unterminated string' 'func main() { io.println("hi); }' '                         ^'
negative unterminated-block-comment 'func main() {
  /* missing closing delimiter
}' 2:3 'unterminated block comment' '  /* missing closing delimiter' '  ^^'
negative overlapping-block-comment '/*/' 1:1 'unterminated block comment' '/*/' '^^'
negative block-comment-crlf-span "$(printf 'func main() {\r\n  /* first\r\n  */ #\r\n}')" 3:6 \
    'unexpected character' '  */ #' '     ^'
negative parser 'func main() { val x = 1 val y = 2; }' 1:25 'expected ;' 'func main() { val x = 1 val y = 2; }' '                        ^^^'

negative invalid-escape 'import io;
func main() { io.println("bad\q"); }' 2:30 'invalid string escape' 'func main() { io.println("bad\q"); }' '                             ^^'
negative missing-exponent 'import io;
func main() { io.println(1e+); }' 2:26 'expected exponent digits' 'func main() { io.println(1e+); }' '                         ^'
negative integer-too-large 'import io;
func main() { io.println(9223372036854775808); }' 2:26 'integer literal out of range' 'func main() { io.println(9223372036854775808); }' '                         ^^^^^^^^^^^^^^^^^^^'
negative integer-too-small 'import io;
func main() { io.println(-9223372036854775809); }' 2:27 'integer literal out of range' 'func main() { io.println(-9223372036854775809); }' '                          ^^^^^^^^^^^^^^^^^^^'
negative float-literal-overflow 'import io;
func main() { io.println(1e309); }' 2:26 'float literal out of range' 'func main() { io.println(1e309); }' '                         ^^^^^'
negative float-literal-underflow-zero 'import io;
func main() { io.println(1e-400); }' 2:26 'float literal out of range' 'func main() { io.println(1e-400); }' '                         ^^^^^^'
negative float-literal-rounds-zero 'import io;
func main() { io.println(2e-324); }' 2:26 'float literal out of range' 'func main() { io.println(2e-324); }' '                         ^^^^^^'
negative float-literal-overflow-threshold 'import io;
func main() { io.println(1.7976931348623159e308); }' 2:26 'float literal out of range' 'func main() { io.println(1.7976931348623159e308); }' '                         ^^^^^^^^^^^^^^^^^^^^^^'
negative lazy-lexing 'func main() { val 3 = 0; # }' 1:19 'expected identifier' 'func main() { val 3 = 0; # }' '                  ^'
negative crlf-span "$(printf '// comment\r\nfunc main() {\r\n\t#\r\n}')" 3:2 \
    'unexpected character' "$(printf '\t#')" "$(printf '\t^')"

negative interpolation-unknown 'import io;
func main() { io.println("hello $missing"); }' 2:34 'undefined binding '"'"'missing'"'"'' 'func main() { io.println("hello $missing"); }' '                                 ^^^^^^^'
negative interpolation-scope 'import io;
func main() { { val local = 1; } io.println("$local"); }' 2:47 'undefined binding '"'"'local'"'"'' 'func main() { { val local = 1; } io.println("$local"); }' '                                              ^^^^^'
negative interpolation-array 'import io;
func main() { io.println("${[1, 2]}"); }' 2:29 'interpolation requires int, float, bool, or string' 'func main() { io.println("${[1, 2]}"); }' '                            ^'
negative interpolation-struct 'import io;
struct S { x: int } func main() { val s = S { x: 1 }; io.println("$s"); }' 2:68 'interpolation requires int, float, bool, or string' 'struct S { x: int } func main() { val s = S { x: 1 }; io.println("$s"); }' '                                                                   ^'
negative interpolation-void 'import io;
func main() { io.println("${io.println(1)}"); }' 2:32 'interpolation requires int, float, bool, or string' 'func main() { io.println("${io.println(1)}"); }' '                               ^^^^^^^'
negative interpolation-empty 'import io;
func main() { io.println("${}"); }' 2:29 'expected expression' 'func main() { io.println("${}"); }' '                            ^'
negative interpolation-missing-close 'import io;
func main() { io.println("${1); }' 2:30 'expected }' 'func main() { io.println("${1); }' '                             ^'
negative interpolation-invalid-escape 'import io;
func main() { io.println("${1}\q"); }' 2:31 'invalid string escape' 'func main() { io.println("${1}\q"); }' '                              ^^'
negative unknown-named-argument 'func f(x: int) {} func main() { f(y: 1); }' 1:35 'unknown parameter '"'"'y'"'"'' 'func f(x: int) {} func main() { f(y: 1); }' '                                  ^'
negative duplicate-named-argument 'func f(x: int) {} func main() { f(x: 1, x: 2); }' 1:41 'duplicate argument for parameter '"'"'x'"'"'' 'func f(x: int) {} func main() { f(x: 1, x: 2); }' '                                        ^'
negative duplicate-positional-and-named 'func f(x: int) {} func main() { f(1, x: 2); }' 1:38 'duplicate argument for parameter '"'"'x'"'"'' 'func f(x: int) {} func main() { f(1, x: 2); }' '                                     ^'
negative positional-after-named 'func f(x: int, y: int) {} func main() { f(y: 1, 2); }' 1:49 'positional argument after named argument' 'func f(x: int, y: int) {} func main() { f(y: 1, 2); }' '                                                ^'
negative missing-required-argument 'func f(x: int, y: int = 1) {} func main() { f(y: 2); }' 1:45 'missing required argument '"'"'x'"'"'' 'func f(x: int, y: int = 1) {} func main() { f(y: 2); }' '                                            ^'
negative missing-required-after-default 'func f(x: int = 1, y: int) {} func main() { f(); }' 1:45 'missing required argument '"'"'y'"'"'' 'func f(x: int = 1, y: int) {} func main() { f(); }' '                                            ^'
negative wrong-named-argument-type 'func f(x: int) {} func main() { f(x: true); }' 1:38 'type mismatch: expected int, got bool' 'func f(x: int) {} func main() { f(x: true); }' '                                     ^^^^'
negative wrong-unused-default-type 'func f(x: int = true) {} func main() {}' 1:17 'type mismatch: expected int, got bool' 'func f(x: int = true) {} func main() {}' '                ^^^^'
negative default-call 'import process;
func f(x: int = process.arg_count()) {} func main() { f(1); }' 2:25 'default value must be a constant expression' 'func f(x: int = process.arg_count()) {} func main() { f(1); }' '                        ^^^^^^^^^'
negative default-parameter-capture 'func f(x: int, y: int = x) {} func main() { f(2, 3); }' 1:25 'default value must be a constant expression' 'func f(x: int, y: int = x) {} func main() { f(2, 3); }' '                        ^'
negative default-interpolation-capture 'func f(s: string = "$local") {} func main() { val local = "x"; f(); }' 1:22 'default value must be a constant expression' 'func f(s: string = "$local") {} func main() { val local = "x"; f(); }' '                     ^^^^^'
negative default-branch-statement 'func f(x: int = if true { 1; } else { return 2; }) {} func main() {}' 1:39 'default value must be a constant expression' 'func f(x: int = if true { 1; } else { return 2; }) {} func main() {}' '                                      ^^^^^^'
negative default-assignment 'func f(x: int = (0 = 1)) {} func main() {}' 1:20 'default value must be a constant expression' 'func f(x: int = (0 = 1)) {} func main() {}' '                   ^'

negative arena-view-escape 'import array;
func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { out = array.slice(array.alloc(b, 1, 1), 0, 1); } } }' 2:98 'scoped value would escape its arena' 'func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { out = array.slice(array.alloc(b, 1, 1), 0, 1); } } }' '                                                                                                 ^^^^^'
negative arena-owned-escape 'import array;
func main() { arena a { var out = array.alloc(a, 1, 0); arena b { out = array.alloc(b, 1, 1); } } }' 2:79 'scoped value would escape its arena' 'func main() { arena a { var out = array.alloc(a, 1, 0); arena b { out = array.alloc(b, 1, 1); } } }' '                                                                              ^^^^^'
negative arena-branch-escape 'import array;
func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { out = if true { out; } else { array.slice(array.alloc(b, 1, 1), 0, 1); }; } } }' 2:92 'scoped value would escape its arena' 'func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { out = if true { out; } else { array.slice(array.alloc(b, 1, 1), 0, 1); }; } } }' '                                                                                           ^^'
negative arena-return-expression 'import array;
func f() -> int { arena a { return array.alloc(a, 1, 0); } } func main() {}' 2:42 'scoped value would escape its arena' 'func f() -> int { arena a { return array.alloc(a, 1, 0); } } func main() {}' '                                         ^^^^^'
negative arena-return-signature 'func leak(items: view[int]) -> view[int] { items; } func main() {}' 1:6 'cannot return a scoped value' 'func leak(items: view[int]) -> view[int] { items; } func main() {}' '     ^^^^'
negative arena-capability 'func main() { arena a { val copy = a; } }' 1:36 'arena name can only be used by alloc' 'func main() { arena a { val copy = a; } }' '                                   ^'
negative view-field 'struct S { items: view[int] } func main() {}' 1:12 'field cannot be a scoped value' 'struct S { items: view[int] } func main() {}' '           ^^^^^'
negative owned-array-element 'import array;
func main() { arena a { val data = array.alloc(a, 1, 0); val list = [data]; } }' 2:70 'array element cannot be a scoped value' 'func main() { arena a { val data = array.alloc(a, 1, 0); val list = [data]; } }' '                                                                     ^^^^'
negative view-read-only 'import array;
func main() { arena a { var v = array.slice(array.alloc(a, 1, 0), 0, 1); v[0] = 4; } }' 2:79 'expected an assignable binding, field, or element' 'func main() { arena a { var v = array.slice(array.alloc(a, 1, 0), 0, 1); v[0] = 4; } }' '                                                                              ^'
negative moved-binding 'import array;
import io;
func main() { arena a { val data = array.alloc(a, 1, 0); val other = data; io.println(data.len); } }' 3:87 'use of moved owned handle '"'"'data'"'"'' 'func main() { arena a { val data = array.alloc(a, 1, 0); val other = data; io.println(data.len); } }' '                                                                                      ^^^^'
negative moved-assignment 'import array;
import io;
func main() { arena a { val data = array.alloc(a, 1, 0); var other = array.alloc(a, 1, 1); other = data; io.println(data[0]); } }' 3:117 'use of moved owned handle '"'"'data'"'"'' 'func main() { arena a { val data = array.alloc(a, 1, 0); var other = array.alloc(a, 1, 1); other = data; io.println(data[0]); } }' '                                                                                                                    ^^^^'
negative moved-named 'import array;
func take(x: owned[int], y: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); take(y: data, x: data); } }' 2:118 'use of moved owned handle '"'"'data'"'"'' 'func take(x: owned[int], y: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); take(y: data, x: data); } }' '                                                                                                                     ^^^^'
negative moved-interpolation 'import array;
import io;
func take(x: owned[int]) -> int { x[0]; } func main() { arena a { val data = array.alloc(a, 1, 0); io.println("${take(data)} ${data.len}"); } }' 3:128 'use of moved owned handle '"'"'data'"'"'' 'func take(x: owned[int]) -> int { x[0]; } func main() { arena a { val data = array.alloc(a, 1, 0); io.println("${take(data)} ${data.len}"); } }' '                                                                                                                               ^^^^'
negative view-interpolation 'import array;
import io;
func main() { arena a { val v = array.slice(array.alloc(a, 1, 0), 0, 1); io.println("$v"); } }' 3:87 'interpolation requires int, float, bool, or string' 'func main() { arena a { val v = array.slice(array.alloc(a, 1, 0), 0, 1); io.println("$v"); } }' '                                                                                      ^'
negative moved-branch 'import array;
import io;
import process;
func take(x: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); if process.arg_count() == 0 { take(data); } io.println(data.len); } }' 4:141 'use of moved owned handle '"'"'data'"'"'' 'func take(x: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); if process.arg_count() == 0 { take(data); } io.println(data.len); } }' '                                                                                                                                            ^^^^'
negative moved-short-circuit 'import array;
import io;
import process;
func take(x: owned[int]) -> bool { true; } func main() { arena a { val data = array.alloc(a, 1, 0); val b = process.arg_count() == 0 && take(data); io.println(data.len); } }' 4:160 'use of moved owned handle '"'"'data'"'"'' 'func take(x: owned[int]) -> bool { true; } func main() { arena a { val data = array.alloc(a, 1, 0); val b = process.arg_count() == 0 && take(data); io.println(data.len); } }' '                                                                                                                                                               ^^^^'
negative moved-loop 'import array;
func take(x: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); for i in 0..2 { take(data); } } }' 2:107 'cannot move an outer owned handle in a repeating loop' 'func take(x: owned[int]) {} func main() { arena a { val data = array.alloc(a, 1, 0); for i in 0..2 { take(data); } } }' '                                                                                                          ^^^^'
negative moved-loop-condition 'import array;
func take(x: owned[int]) -> bool { false; } func main() { arena a { val data = array.alloc(a, 1, 0); for take(data) {} } }' 2:111 'cannot move an outer owned handle in a repeating loop' 'func take(x: owned[int]) -> bool { false; } func main() { arena a { val data = array.alloc(a, 1, 0); for take(data) {} } }' '                                                                                                              ^^^^'
negative owned-default 'import array;
func f(x: owned[int] = array.alloc(a, 1, 0)) {} func main() {}' 2:30 'default value must be a constant expression' 'func f(x: owned[int] = array.alloc(a, 1, 0)) {} func main() {}' '                             ^^^^^'

cat > "$suite/arena-views.hlo" <<'PROGRAM'
import array;
import io;
struct Cell { values: [int; 2], weight: float, label: string }
func read(cells: view[Cell]) -> string {
    val cell = cells[0];
    "${cell.values[1]}:${cell.weight}:${cell.label}";
}
@uses console
func main() {
    arena memory {
        val flag = array.alloc(memory, 1, true);
        val cells: owned[Cell] = array.alloc(memory, 3, Cell { values: [2, 7], weight: 1.5, label: "ready" });
        val first = array.slice(cells, 1, 3);
        val second = array.slice(first, 0, 1);
        val tail = array.slice(second, 1, 1);
        val empty = array.slice(array.alloc(memory, 0, 0), 0, 0);
        val large = array.alloc(memory, 2048, 11);
        io.println("${flag[0]} ${first.len} ${tail.len} ${empty.len} ${large[2047]}");
        io.println(read(second));
    }
}
PROGRAM
positive arena-views "$suite/arena-views.hlo" 'true 2 0 0 11
7:1.5:ready
'

positive arena-associated-returns "$examples/memory/arena-associated-returns.hlo" '14
'
positive arena-relocation "$examples/memory/arena-relocation.hlo" 'kept!
9
'
negative arena-relocation-source-use 'import arena;
import array;
func main() { arena outer { arena inner { arena.relocate(inner, outer); array.alloc(inner, 1, 0); } } }' 3:85 'use of moved arena owner '"'"'inner'"'"'' 'func main() { arena outer { arena inner { arena.relocate(inner, outer); array.alloc(inner, 1, 0); } } }' '                                                                                    ^^^^^'
negative arena-relocation-non-enclosing 'import arena;
func main() { arena outer { arena middle { arena inner { arena.relocate(inner, outer); } } } }' 2:64 'relocation destination must be the enclosing arena' 'func main() { arena outer { arena middle { arena inner { arena.relocate(inner, outer); } } } }' '                                                               ^^^^^^^^'
positive arena-associated-parameters "$examples/memory/arena-associated-parameters.hlo" '9
'
positive transitive-arena-allocation "$examples/memory/transitive-arena-allocation.hlo" '42
'
positive multiple-arena-capabilities "$examples/memory/multiple-arena-capabilities.hlo" '21
21
'
positive multiple-arena-aliases "$examples/memory/multiple-arena-aliases.hlo" '3
5
'

cat > "$suite/arena-teardown.hlo" <<'PROGRAM'
import array;
import io;
func read_before_return() -> int {
    arena first {
        arena second { return array.alloc(second, 2, 21)[1]; }
    }
}
@uses console
func main() {
    arena keep {
        val data = array.alloc(keep, 1, 5);
        for n in 0..5 {
            arena per_iteration {
                arena nested {
                    val each = array.alloc(per_iteration, 1024, n);
                    if n == 0 { continue; }
                    if n == 3 { break; }
                    io.println(each[0] + data[0]);
                }
            }
        }
        io.println(read_before_return());
        io.println(data[0]);
    }
    arena clean { io.println(array.alloc(clean, 1, 42)[0]); }
}
PROGRAM
positive arena-teardown "$suite/arena-teardown.hlo" '6
7
21
5
42
'

cat > "$suite/owned-order.hlo" <<'PROGRAM'
import array;
import io;
@uses console
func mark(value: int) -> int { io.println(value); value; }
func consume(first: owned[int], last: int, offset: int = 4) -> int { first[0] + last + offset; }
@uses console
func main() {
    arena memory {
        val data = array.alloc(memory, 1, 7);
        val held = array.slice(data, 0, 1);
        var target = array.alloc(memory, 1, 0);
        target = data;
        io.println("order=${mark(1)},${consume(last: mark(2), first: target)},${held[0]}");
    }
}
PROGRAM
positive owned-order "$suite/owned-order.hlo" '1
2
order=1,13,7
'

negative fallible-non-tag 'func main() { val value = 1?; }' 1:28 '? requires an option or result' 'func main() { val value = 1?; }' '                           ^'
negative fallible-incompatible-option 'func main() -> int { val value = tag option[int].none()?; value; }' 1:56 '? cannot propagate option[int] from a function returning int' 'func main() -> int { val value = tag option[int].none()?; value; }' '                                                       ^'
negative fallible-incompatible-result 'func bad() -> result[int, int] { val value = tag result[int, string].err("x")?; tag result[int, int].ok(value); } func main() {}' 1:78 '? cannot propagate result[int, string] from a function returning result[int, int]' 'func bad() -> result[int, int] { val value = tag result[int, string].err("x")?; tag result[int, int].ok(value); } func main() {}' '                                                                             ^'
negative fallible-fallback-type 'func main() { val value = tag option[int].none()? else return 1; }' 1:63 'type mismatch: expected void, got int' 'func main() { val value = tag option[int].none()? else return 1; }' '                                                              ^'

negative match-missing 'import io;
func main() { match (tag option[int].none()) { some(n) { io.println(n); } } }' 2:15 'match requires both some and none cases' 'func main() { match (tag option[int].none()) { some(n) { io.println(n); } } }' '              ^^^^^'
negative match-duplicate 'func main() { match (tag option[int].none()) { none {} none {} } }' 1:56 'duplicate match case' 'func main() { match (tag option[int].none()) { none {} none {} } }' '                                                       ^^^^'
negative match-wrong-variant 'func main() { match (tag option[int].none()) { err(message) {} none {} } }' 1:48 'invalid variant '"'"'err'"'"' for option[int]' 'func main() { match (tag option[int].none()) { err(message) {} none {} } }' '                                               ^^^'
negative match-missing-binding 'func main() { match (tag option[int].none()) { some {} none {} } }' 1:48 'pattern requires a payload binding' 'func main() { match (tag option[int].none()) { some {} none {} } }' '                                               ^^^^'
negative match-unexpected-binding 'func main() { match (tag option[int].none()) { none(x) {} some(n) {} } }' 1:48 'pattern does not accept a payload binding' 'func main() { match (tag option[int].none()) { none(x) {} some(n) {} } }' '                                               ^^^^'
negative match-wrong-type 'func main() { match 2 { none {} some(n) {} } }' 1:21 'match requires an option, result, or enum' 'func main() { match 2 { none {} some(n) {} } }' '                    ^'
negative enum-duplicate-case 'enum Mode { read, write, read } func main() {}' 1:26 'duplicate enum case' 'enum Mode { read, write, read } func main() {}' '                         ^^^^'
negative enum-empty 'enum Mode { } func main() {}' 1:6 'enum must have at least one case' 'enum Mode { } func main() {}' '     ^^^^'
negative enum-unknown-case 'enum Mode { read } func main() { val x = Mode.write; }' 1:47 "unknown enum case 'write' for Mode" 'enum Mode { read } func main() { val x = Mode.write; }' '                                              ^^^^^'
negative enum-distinct-types 'enum A { a } enum B { b } func main() { val x = A.a == B.b; }' 1:53 'type mismatch: expected A, got B' 'enum A { a } enum B { b } func main() { val x = A.a == B.b; }' '                                                    ^^'
negative enum-no-ordering 'enum Mode { read, write } func main() { val x = Mode.read < Mode.write; }' 1:59 'enum values support only == and !=' 'enum Mode { read, write } func main() { val x = Mode.read < Mode.write; }' '                                                          ^'
negative enum-no-arithmetic 'enum Mode { read } func main() { val x = Mode.read + 1; }' 1:52 'type mismatch: expected Mode, got int' 'enum Mode { read } func main() { val x = Mode.read + 1; }' '                                                   ^'
negative enum-match-missing 'enum Mode { read, write } func main() { match Mode.read { Mode.read {} } }' 1:41 'match pattern is not exhaustive: missing Mode.write' 'enum Mode { read, write } func main() { match Mode.read { Mode.read {} } }' '                                        ^^^^^'
negative enum-match-duplicate 'enum Mode { read, write } func main() { match Mode.read { Mode.read {} Mode.read {} } }' 1:77 'duplicate match case' 'enum Mode { read, write } func main() { match Mode.read { Mode.read {} Mode.read {} } }' '                                                                            ^^^^'
negative enum-match-wrong-enum 'enum A { a } enum B { b } func main() { match A.a { B.b {} } }' 1:55 'enum case belongs to B, not A' 'enum A { a } enum B { b } func main() { match A.a { B.b {} } }' '                                                      ^'
negative enum-match-bare 'enum Mode { read } func main() { match Mode.read { read {} } }' 1:52 'enum match arm requires an enum case pattern such as Mode.read' 'enum Mode { read } func main() { match Mode.read { read {} } }' '                                                   ^^^^'
negative enum-match-payload 'enum Mode { read } func main() { match Mode.read { Mode.read(x) {} } }' 1:61 'enum match pattern does not accept a payload' 'enum Mode { read } func main() { match Mode.read { Mode.read(x) {} } }' '                                                            ^'
negative enum-no-fields 'enum Mode { read } func main() { val a = Mode.read; val b = a.read; }' 1:63 'enum values do not have fields' 'enum Mode { read } func main() { val a = Mode.read; val b = a.read; }' '                                                              ^^^^'
negative enum-no-print 'import io; enum Mode { read } func main() { io.println(Mode.read); }' 1:61 'print expects a primitive value' 'import io; enum Mode { read } func main() { io.println(Mode.read); }' '                                                            ^^^^'
negative enum-no-implicit-int 'enum Mode { read } func main() { val x: int = Mode.read; }' 1:52 'type mismatch: expected int, got Mode' 'enum Mode { read } func main() { val x: int = Mode.read; }' '                                                   ^^^^'
negative enum-duplicate-type 'enum Mode { read } struct Mode { x: int } func main() {}' 1:27 'duplicate type' 'enum Mode { read } struct Mode { x: int } func main() {}' '                          ^^^^'
negative match-branch-type 'func main() { val value = match (tag result[int, string].ok(1)) { ok(n) { n; } err(e) { e; } }; }' 1:87 'type mismatch: expected int, got string' 'func main() { val value = match (tag result[int, string].ok(1)) { ok(n) { n; } err(e) { e; } }; }' '                                                                                      ^'
negative tag-payload-type 'func main() { val value = tag result[int, bool].ok("wrong"); }' 1:52 'type mismatch: expected int, got string' 'func main() { val value = tag result[int, bool].ok("wrong"); }' '                                                   ^^^^^^^'
negative tag-void-type 'func main() { val value = tag option[void].none(); }' 1:31 'tagged payload cannot be void' 'func main() { val value = tag option[void].none(); }' '                              ^^^^^^'
negative tag-payload-count 'func main() { val value = tag option[int].some(); }' 1:43 'variant requires a payload' 'func main() { val value = tag option[int].some(); }' '                                          ^^^^'
negative tag-absent-payload 'func main() { val value = tag option[int].none(2); }' 1:43 'variant does not accept a payload' 'func main() { val value = tag option[int].none(2); }' '                                          ^^^^'
negative tag-owned-source-moved 'import array;
import io;
func main() { arena a { val data = array.alloc(a, 1, 0); val wrapped = tag option[owned[int]].some(data); io.println(data.len); } }' 3:118 'use of moved owned handle '"'"'data'"'"'' 'func main() { arena a { val data = array.alloc(a, 1, 0); val wrapped = tag option[owned[int]].some(data); io.println(data.len); } }' '                                                                                                                     ^^^^'
negative tag-match-moved-twice 'func main() { arena a { val wrapped = tag option[owned[int]].none(); match wrapped { some(x) {} none {} } match wrapped { none {} some(x) {} } } }' 1:113 'use of moved tagged value '"'"'wrapped'"'"'' 'func main() { arena a { val wrapped = tag option[owned[int]].none(); match wrapped { some(x) {} none {} } match wrapped { none {} some(x) {} } } }' '                                                                                                                ^^^^^^^'
negative tag-match-payload-moved 'import array;
import io;
func main() { arena a { val wrapped = tag option[owned[int]].some(array.alloc(a, 1, 0)); match wrapped { some(x) { val copy = x; io.println(x.len); } none {} } } }' 3:141 'use of moved owned handle '"'"'x'"'"'' 'func main() { arena a { val wrapped = tag option[owned[int]].some(array.alloc(a, 1, 0)); match wrapped { some(x) { val copy = x; io.println(x.len); } none {} } } }' '                                                                                                                                            ^'
negative tag-nested-moved 'func main() { arena a { val inside = tag option[owned[int]].none(); val box = tag result[int, option[owned[int]]].err(inside); val copy = inside; } }' 1:139 'use of moved tagged value '"'"'inside'"'"'' 'func main() { arena a { val inside = tag option[owned[int]].none(); val box = tag result[int, option[owned[int]]].err(inside); val copy = inside; } }' '                                                                                                                                          ^^^^^^'
negative tag-view-escape 'import array;
func main() { var out = tag option[view[int]].none(); arena a { out = tag option[view[int]].some(array.slice(array.alloc(a, 1, 9), 0, 1)); } }' 2:93 'scoped value would escape its arena' 'func main() { var out = tag option[view[int]].none(); arena a { out = tag option[view[int]].some(array.slice(array.alloc(a, 1, 9), 0, 1)); } }' '                                                                                            ^^^^'
negative tag-view-unwrapped-escape 'import array;
func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { val v = tag option[view[int]].some(array.slice(array.alloc(b, 1, 9), 0, 1)); out = match v { some(part) { part; } none { out; } }; } } }' 2:169 'scoped value would escape its arena' 'func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { val v = tag option[view[int]].some(array.slice(array.alloc(b, 1, 9), 0, 1)); out = match v { some(part) { part; } none { out; } }; } } }' '                                                                                                                                                                        ^^^^^'
negative tag-view-return 'func leak(v: view[int]) -> result[int, option[view[int]]] { tag result[int, option[view[int]]].err(tag option[view[int]].some(v)); } func main() {}' 1:6 'cannot return a scoped value' 'func leak(v: view[int]) -> result[int, option[view[int]]] { tag result[int, option[view[int]]].err(tag option[view[int]].some(v)); } func main() {}' '     ^^^^'
negative tag-owned-field 'struct Box { items: option[owned[int]] } func main() {}' 1:14 'field cannot be a scoped value' 'struct Box { items: option[owned[int]] } func main() {}' '             ^^^^^'
negative tag-recursive-value 'struct Chain { next: option[Chain] } func main() {}' 1:22 'recursive value type' 'struct Chain { next: option[Chain] } func main() {}' '                     ^^^^^^'

cat > "$suite/owned-branches.hlo" <<'PROGRAM'
import array;
import io;
func consume(data: owned[int]) -> int { data[0]; }
func branch(flag: bool) -> int {
    arena memory {
        val data = array.alloc(memory, 1, 9);
        val joined = if flag { data; } else { data; };
        if flag { return consume(joined); }
        return joined[0] + 1;
    }
}
@uses console
func main() {
    io.println(branch(true));
    io.println(branch(false));
    for n in 0..2 {
        arena per_iteration { io.println(consume(array.alloc(per_iteration, 1, n))); }
    }
}
PROGRAM
positive owned-branches "$suite/owned-branches.hlo" '9
10
0
1
'

cat > "$suite/arena-exit.hlo" <<'PROGRAM'
import array;
import process;
@uses process
func main() { arena first { arena second { val a = array.alloc(second, 5000, 0); process.exit_code(7); } } }
PROGRAM
positive arena-process-exit "$suite/arena-exit.hlo" '' 7

cat > "$suite/arena-runtime.c" <<'PROGRAM'
#include "helio_rt.h"
#include <assert.h>

int main(int argc, char **argv) {
    h_start(argc, argv);
    HArena *outer = h_arena_init();
    unsigned char *byte = h_arena_alloc(outer, 1, 1);
    *byte = 42;
    double *aligned = h_arena_alloc(outer, sizeof(*aligned), sizeof(*aligned));
    *aligned = 2.5;
    HArena *inner = h_arena_init();
    int initial = 10;
    HView items = h_arena_fill(inner, 2000, &initial, sizeof(initial), "bad allocation");
    HView tail = h_view_slice(items, 1999, 2000, "bad slice");
    int last;
    h_view_read(tail, 0, &last, "bad index");
    assert(last == 10);
    h_arena_reset(inner);
    assert(inner->chunks == NULL);
    int *reused = h_arena_alloc(inner, sizeof(*reused), sizeof(*reused));
    *reused = 17;
    assert(*reused == 17);
    HArena *newest = h_arena_init();
    h_arena_destroy(inner);
    assert(newest->outer == outer && outer->newer == newest);
    assert(*byte == 42 && *aligned == 2.5);
    h_arena_destroy(outer);
    assert(newest->outer == NULL && h_arenas == newest);
    h_arena_destroy(newest);
    assert(h_arenas == NULL);
}
PROGRAM
status_is 0 "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$suite/arena-runtime.c" -o "$suite/arena-runtime" -lm
status_is 0 "$suite/arena-runtime"
[ ! -s "$suite/stdout" ] && [ ! -s "$suite/stderr" ] || fail "C arena runtime produced output"
pass arena-runtime-reset

runtime_failure() {
    label=$1
    source=$2
    location=$3
    message=$4
    underline=$5
    printf '%s\n' "$source" > "$suite/trap.hlo"
    printf 'trap.hlo:%s: error: %s\n%s\n%s\n' "$location" "$message" "$source" "$underline" > "$suite/expected"
    status_is 1 "$compiler" run "$suite/trap.hlo"
    [ ! -s "$suite/stdout" ] && cmp -s "$suite/expected" "$suite/stderr" ||
        fail "$label diagnostic differs from oracle"
    if [ -n "$artifacts" ]; then
        sed '1s|^.*trap\.hlo:|trap.hlo:|' "$suite/stderr" > "$artifacts/$label.raw"
    fi
    pass "$label"
}

positive local-collections "$examples/memory/local-collections.hlo" 'answer
42
'
[ "$(grep -c 'h_arena_init()' "$suite/emitted.c")" -eq 1 ] &&
    [ "$(grep -c 'h_arena_destroy(h_function_text);' "$suite/emitted.c")" -eq 1 ] &&
    grep -q 'h_buffer_string_in(h_function_text,' "$suite/emitted.c" ||
    fail 'local text and collections must share one function arena'

cat > "$suite/automatic.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
struct Row { cells: [int; 2] }
@uses console
func mark(n: int) -> int { io.println(n); n; }
func read(v: view[Row]) -> int { v[0].cells[0]; }
@uses console
func main() {
    arena destination {
        var empty = array.alloc(mark(0), mark(9));
        array.push(empty, 7);
        io.println(empty[0]);
        var rows = array.alloc(1, Row { cells: [2, 3] });
        val old = array.slice(rows, 0, 1);
        rows[0].cells[0] = 5;
        array.push(rows, Row { cells: [8, 9] });
        rows[0].cells[0] = 6;
        val moved = rows;
        io.println(read(old));
        io.println(moved[0].cells[0]);
        val b = buffer.with_capacity(mark(0));
        buffer.append(b, "hello");
        val other = buffer.new();
        buffer.append(other, buffer.string(b));
        io.println(buffer.string(other));
    }
}
PROGRAM
sed 's/alloc(/alloc(destination, /g;s/buffer_new()/buffer_new(destination)/g;s/buffer_with_capacity(/buffer_with_capacity(destination, /g' \
    "$suite/automatic.hlo" > "$suite/explicit.hlo"
for mode in explicit automatic; do
    positive "$mode-growth" "$suite/$mode.hlo" '0
9
7
5
6
0
hello
'
done
for helper in arena_fill buffer_new buffer_with_capacity; do
    grep -q "h_${helper}(h_function_text" "$suite/emitted.c" ||
        fail "automatic $helper used the enclosing lexical arena"
done

cat > "$suite/automatic-scope.hlo" <<'PROGRAM'
import array;
import buffer;
import io;
@uses console
func main() {
    var data = array.alloc(0, 0);
    var text = buffer.new();
    arena scratch {
        data = array.alloc(2, 7);
        text = buffer.with_capacity(0);
        buffer.append(text, "ok");
    }
    io.println(data[1]);
    io.println(buffer.string(text));
}
PROGRAM
positive automatic-scope "$suite/automatic-scope.hlo" '7
ok
'
runtime_failure 'automatic-negative-count' 'import array; func main() { array.alloc(-1, 0); }' '1:35' 'invalid arena allocation count' '                                  ^^^^^'
for capacity in '-1' 'm, -1'; do
    echo "import buffer; func main() { arena m { buffer.with_capacity($capacity); } }" > "$suite/capacity.hlo"
    status_is 1 "$compiler" run "$suite/capacity.hlo"
    printf '%s\n' 'invalid buffer capacity' > "$suite/expected"
    cmp -s "$suite/expected" "$suite/stderr" || fail 'negative buffer capacity trap'
done
pass negative-buffer-capacity
source='import array;
func main() { array.alloc(false, 0); }'
negative automatic-count 'import array;
func main() { array.alloc(false, 0); }' 2:27 'type mismatch: expected int, got bool' 'func main() { array.alloc(false, 0); }' '                          ^^^^^'
source='import buffer;
func main() { buffer.with_capacity("8"); }'
negative automatic-capacity 'import buffer;
func main() { buffer.with_capacity("8"); }' 2:36 'type mismatch: expected int, got string' 'func main() { buffer.with_capacity("8"); }' '                                   ^^^'
source='import array;
func main() { arena m { array.alloc(m, 3); } }'
negative incomplete-alloc 'import array;
func main() { arena m { array.alloc(m, 3); } }' 2:31 'expected three positional arguments' 'func main() { arena m { array.alloc(m, 3); } }' '                              ^^^^^'
source='import buffer;
func main() { arena m { buffer.with_capacity(m); } }'
negative incomplete-buffer 'import buffer;
func main() { arena m { buffer.with_capacity(m); } }' 2:32 'wrong argument count' 'func main() { arena m { buffer.with_capacity(m); } }' '                               ^^^^^^^^^^^^^'
source='import array;
import buffer;
func main() { array.alloc(1, buffer.new()); }'
negative automatic-handle-element 'import array;
import buffer;
func main() { array.alloc(1, buffer.new()); }' 3:37 'buffer element must be a value type' 'func main() { array.alloc(1, buffer.new()); }' '                                    ^^^'
source='import buffer;
func main() { val b = buffer.new(); val c = b; buffer.len(b); }'
negative automatic-moved 'import buffer;
func main() { val b = buffer.new(); val c = b; buffer.len(b); }' 2:59 'use of moved owned handle '"'"'b'"'"'' 'func main() { val b = buffer.new(); val c = b; buffer.len(b); }' '                                                          ^'
source='import array;
func bad(m: arena) -> owned[int] in m { array.alloc(1, 0); } func main() {}'
negative automatic-contract 'import array;
func bad(m: arena) -> owned[int] in m { array.alloc(1, 0); } func main() {}' 2:47 'returned value is not valid for the declared arena '"'"'m'"'"'' 'func bad(m: arena) -> owned[int] in m { array.alloc(1, 0); } func main() {}' '                                              ^^^^^'
source='import array;
func main() { array.alloc(count: 3, initial: 0); }'
negative automatic-named 'import array;
func main() { array.alloc(count: 3, initial: 0); }' 2:21 'expected three positional arguments' 'func main() { array.alloc(count: 3, initial: 0); }' '                    ^^^^^'

positive growable-arrays "$examples/memory/growable_arrays.hlo" 'size 3, capacity 4
30
12
2
'
cat > "$suite/array-growth.hlo" <<'PROGRAM'
import arena;
import array;
import io;
struct Row { cells: [int; 2] }
@uses console
func rows(a: arena) -> owned[Row] in a {
    var data = array.alloc(a, 0, Row { cells: [0, 0] });
    io.println(array.capacity(data));
    for i in 0..4097 { array.push(data, Row { cells: [i, i + 1] }); }
    data;
}
@uses console
func main() {
    arena outer {
        var data = rows(outer);
        io.println(data[4000].cells[1]);
        val last = array.pop(data);
        io.println(last.cells[0]);
        io.println(array.capacity(data));
        arena inner {
            var x = array.alloc(inner, 1, 5);
            val old = array.slice(x, 0, 1);
            arena.relocate(inner, outer);
            array.push(x, x[0] + 1);
            x[0] = 9;
            io.println(old[0]);
            val both = array.slice(x, 0, 2);
            io.println(array.pop(x));
            array.push(x, 8);
            io.println(both[1]);
            val moved = x;
            io.println(array.capacity(moved));
        }
        var words = array.alloc(outer, 0, "");
        array.push(words, "hello");
        io.println(array.pop(words));
    }
}
PROGRAM
positive array-growth "$suite/array-growth.hlo" '0
4001
4096
8192
5
6
8
2
hello
'
source='import array;
func main() { arena a { var x = array.alloc(a, 0, 0); array.push(x, true); } }'
negative array-element-type 'import array;
func main() { arena a { var x = array.alloc(a, 0, 0); array.push(x, true); } }' 2:69 'type mismatch: expected int, got bool' 'func main() { arena a { var x = array.alloc(a, 0, 0); array.push(x, true); } }' '                                                                    ^^^^'
source='import array;
func main() { arena a { val x = array.alloc(a, 0, 0); array.pop(x); } }'
negative array-immutable 'import array;
func main() { arena a { val x = array.alloc(a, 0, 0); array.pop(x); } }' 2:65 'array mutation requires a var binding' 'func main() { arena a { val x = array.alloc(a, 0, 0); array.pop(x); } }' '                                                                ^'
source='import array;
import buffer;
func main() { arena a { var x = buffer.new(a); array.pop(x); } }'
negative array-opaque-buffer 'import array;
import buffer;
func main() { arena a { var x = buffer.new(a); array.pop(x); } }' 3:58 'expected an owned typed array' 'func main() { arena a { var x = buffer.new(a); array.pop(x); } }' '                                                         ^'
source='import array;
func main() { arena a { var x = array.alloc(a, 0, 0); val y = x; array.pop(x); } }'
negative array-moved 'import array;
func main() { arena a { var x = array.alloc(a, 0, 0); val y = x; array.pop(x); } }' 2:76 'use of moved owned handle '"'"'x'"'"'' 'func main() { arena a { var x = array.alloc(a, 0, 0); val y = x; array.pop(x); } }' '                                                                           ^'
source='import array;
func main() { arena a { var x = array.alloc(a, 0, ""); array.push(x, "a" + "b"); } }'
negative array-temporary 'import array;
func main() { arena a { var x = array.alloc(a, 0, ""); array.push(x, "a" + "b"); } }' 2:74 'scoped value would escape its arena' 'func main() { arena a { var x = array.alloc(a, 0, ""); array.push(x, "a" + "b"); } }' '                                                                         ^'
runtime_failure 'array-empty' 'import array; func main() { arena a { var x = array.alloc(a, 0, 0); array.pop(x); } }' '1:75' 'cannot pop an empty array' '                                                                          ^^^'
runtime_failure 'array-after-pop' 'import array; import io; @uses console func main() { arena a { var x = array.alloc(a, 1, 0); array.pop(x); io.println(x[0]); } }' '1:120' 'view index out of bounds' '                                                                                                                       ^'
runtime_failure 'upper-bound' 'import io; @uses console func main() { io.println([1][1]); }' '1:54' 'array index out of bounds' '                                                     ^'
runtime_failure 'lower-bound' 'import io; @uses console func main() { io.println([1][-1]); }' '1:54' 'array index out of bounds' '                                                     ^'
runtime_failure 'overflow' 'import io; @uses console func main() { io.println(9223372036854775807 + 1); }' '1:71' 'integer overflow' '                                                                      ^'
runtime_failure 'divide-zero' 'import io; @uses console func main() { io.println(1 / 0); }' '1:53' 'integer division by zero or overflow' '                                                    ^'

runtime_failure 'nested-bound' 'import io; @uses console func mark() -> int { io.println(99); 0; } @uses console func main() { var a = [[1]]; a[1][mark()] = 3; }' '1:112' 'array index out of bounds' '                                                                                                               ^'
runtime_failure 'omitted-default-trap' 'import io; func f(x: int = 1 / 0) -> int { x; } @uses console func main() { io.println(f()); }' '1:30' 'integer division by zero or overflow' '                             ^'

runtime_failure 'owned-write-upper-bound' 'import array; import io; @uses console func main() { arena a { var x = array.alloc(a, 1, 0); x[1] = if true { io.println(99); 1; } else { 0; }; } }' '1:95' 'owned index out of bounds' '                                                                                              ^'
runtime_failure 'view-upper-bound' 'import array; import io; @uses console func main() { arena a { val v = array.slice(array.alloc(a, 2, 0), 0, 1); io.println(v[1]); } }' '1:125' 'view index out of bounds' '                                                                                                                            ^'
runtime_failure 'view-lower-bound' 'import array; import io; @uses console func main() { arena a { val v = array.slice(array.alloc(a, 2, 0), 0, 1); io.println(v[-1]); } }' '1:125' 'view index out of bounds' '                                                                                                                            ^'
runtime_failure 'view-empty-index' 'import array; import io; @uses console func main() { arena a { val v = array.slice(array.alloc(a, 0, 0), 0, 0); io.println(v[0]); } }' '1:125' 'view index out of bounds' '                                                                                                                            ^'
runtime_failure 'view-reversed-slice' 'import array; func main() { arena a { array.slice(array.alloc(a, 2, 0), 2, 1); } }' '1:45' 'view slice out of bounds' '                                            ^^^^^'
runtime_failure 'view-slice-upper-bound' 'import array; func main() { arena a { array.slice(array.alloc(a, 2, 0), 0, 3); } }' '1:45' 'view slice out of bounds' '                                            ^^^^^'
runtime_failure 'arena-negative-size' 'import array; func main() { arena a { array.alloc(a, -1, 0); } }' '1:45' 'invalid arena allocation count' '                                            ^^^^^'
runtime_failure 'arena-size-overflow' 'import array; func main() { arena a { array.alloc(a, 9223372036854775807, 0); } }' '1:45' 'invalid arena allocation count' '                                            ^^^^^'

cat > "$suite/sh2-semantic-helpers.hlo" <<'PROGRAM'
import array;
import io;
struct Box[T] { value: T }
struct Pair[A, B] { first: A, second: B }
enum Mode { read, write }
func identity[T](value: T) -> T { value; }
func head(values: [int]) -> int { values[0]; }
func bump(values: [int]) -> int { var copy = values; copy[1] = copy[0] + 1; copy[1]; }
func branch_move(flag: bool) -> int {
    val box = Box[int] { value: 7 };
    return if flag { val taken = box; taken.value; } else { val other = box; other.value; };
}
@uses console
func main() {
    val a = Box[int] { value: 3 };
    val b = identity[Box[int]](a);
    io.println(b.value);
    val pair = Pair[int, string] { first: 4, second: "ok" };
    io.println(pair.second);
    io.println(head([5, 6]));
    var values = [1, 2];
    io.println(bump(values));
    io.println(values[1]);
    io.println(branch_move(true));
    io.println(branch_move(false));
    val mode = Mode.write;
    match mode { Mode.read { io.println("read"); } Mode.write { io.println("write"); } }
    val maybe: option[Box[int]] = some(Box[int] { value: 9 });
    match maybe { some(inner) { io.println(inner.value); } none { io.println(0); } }
}
PROGRAM
positive sh2-semantic-helpers "$suite/sh2-semantic-helpers.hlo" '3
ok
5
2
2
7
7
write
9
'
source='import array;
func both(v: view[int], x: owned[int]) {}
func main() { arena a { val xs = array.alloc(a, 2, 1); both(array.slice(xs), xs); } }'
negative sh2-borrow-snapshot 'import array;
func both(v: view[int], x: owned[int]) {}
func main() { arena a { val xs = array.alloc(a, 2, 1); both(array.slice(xs), xs); } }' 3:78 'cannot move an owned handle while it is borrowed' 'func main() { arena a { val xs = array.alloc(a, 2, 1); both(array.slice(xs), xs); } }' '                                                                             ^^'

cat > "$suite/sh3-c99-emission.hlo" <<'PROGRAM'
import array;
import io;
enum Mode { off, on }
struct Pair { left: int, right: string }
func split(n: int, label: string = "p") -> (int, string) {
    return (n + 1, "$label:$n");
}
func choose(flag: bool) -> option[int] {
    if flag { some(7); } else { none(); };
}
@uses console
func main() {
    val (count, text) = split(4);
    io.println("$count $text");
    val pair = Pair { left: 2, right: "ok" };
    io.println("${pair.left} ${pair.right}");
    match Mode.on { Mode.off { io.println("off"); } Mode.on { io.println("on"); } }
    match choose(true) { some(value) { io.println(value); } none { io.println(0); } }
    val escaped = "line\nquote\"slash\\mark?";
    io.println(escaped.len);
    val fixed = [1, 2, 3];
    var total = 0;
    for value in fixed { total += value; }
    io.println(total);
    for i in 0..2 {
        val label = "row $i";
        io.println(label);
    }
    val scaled = 1.5e2;
    io.println(scaled);
    arena scratch {
        var values = array.alloc(scratch, 2, 0);
        values[1] = 9;
        io.println(values[1]);
    }
}
PROGRAM
positive sh3-c99-emission "$suite/sh3-c99-emission.hlo" '5 p:4
2 ok
on
7
22
6
row 0
row 1
150
9
'
grep -q 'typedef enum {' "$suite/emitted.c" &&
    grep -q 'H_ENUM_.*_on = 1' "$suite/emitted.c" &&
    grep -q 'H_TAG_FIRST, H_TAG_SECOND' "$suite/emitted.c" &&
    grep -q 'h_return_g2_i_s_e' "$suite/emitted.c" &&
    grep -Fq '\012quote\"slash\\mark\077' "$suite/emitted.c" &&
    grep -q 'h_arena_destroy(h_v_scratch_' "$suite/emitted.c" &&
    grep -q 'h_arena_destroy(h_iteration_' "$suite/emitted.c" &&
    grep -q '0x1.2cp+7' "$suite/emitted.c" &&
    grep -q 'int main(int argc, char \*\*argv)' "$suite/emitted.c" ||
    fail "SH3 C99 emission shape differs"

status_is 0 "$compiler" build "$examples/basics/hello_world.hlo" -o "$suite/run-output"
status_is 1 env CC="$suite/missing-cc" "$compiler" build "$examples/basics/hello_world.hlo" -o "$suite/run-output"
case $(cat "$suite/stderr") in
    *'error: C compiler failed (exit 127)'*) ;;
    *) fail "missing native compiler diagnostic" ;;
esac
cat > "$suite/partial-cc" <<'PROGRAM'
#!/bin/sh
while [ "$1" != "-o" ]; do shift; done
printf 'broken native output\n' > "$2"
exit 4
PROGRAM
chmod +x "$suite/partial-cc"
status_is 1 env CC="$suite/partial-cc" "$compiler" build "$examples/basics/hello_world.hlo" -o "$suite/run-output"
[ -z "$(find "$suite" -name 'helio.*' -print)" ] || fail "failed build leaked generated files"
status_is 0 "$suite/run-output"
[ "$(cat "$suite/stdout")" = 'Hello, Helio!' ] || fail "failed build replaced an existing output"
pass native-compiler-failure

newline_dir="$suite/output
directory"
mkdir "$newline_dir"
newline_output="$newline_dir/program"
status_is 0 "$compiler" build "$examples/basics/hello_world.hlo" -o "$newline_output"
status_is 0 "$newline_output"
[ "$(cat "$suite/stdout")" = 'Hello, Helio!' ] || fail "newline output directory build output"
pass newline-output-directory

mkdir "$suite/private-tmp"
status_is 0 env TMPDIR="$suite/private-tmp" "$compiler" run "$examples/basics/hello_world.hlo"
[ -z "$(find "$suite/private-tmp" -name "helio.*" -print)" ] || fail "temporary directory leaked after run"
status_is 1 env TMPDIR="$suite/private-tmp" CC="$suite/missing-cc" \
    "$compiler" run "$examples/basics/hello_world.hlo"
[ -z "$(find "$suite/private-tmp" -name "helio.*" -print)" ] || fail "temporary directory leaked after cc failure"
pass temp-cleanup

version=$(sed -n 's/^#define HELIO_VERSION "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
codename=$(sed -n 's/^#define HELIO_CODENAME "\([^"]*\)"$/\1/p' "$root/stage0/version.h")
printf '%s\n' "$version" | grep -Eq '^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-dev)?$' ||
    fail "expected a major.minor.patch version with optional -dev in stage0/version.h"
case "$version" in
    0.*) [ "$codename" = Luna ] || fail "0.x releases must use the Luna codename" ;;
    1.*) [ "$codename" = Terra ] || fail "1.x releases must use the Terra codename" ;;
    *) [ -n "$codename" ] || fail "missing release codename" ;;
esac
printf 'Helio %s (%s)\n' "$version" "$codename" > "$suite/expected"
status_is 0 env CC="$suite/missing-cc" "$compiler" --version
cmp -s "$suite/expected" "$suite/stdout" && [ ! -s "$suite/stderr" ] ||
    fail "compiler version output differs from the release version"
status_is 2 "$compiler" --version extra
[ ! -s "$suite/stdout" ] && grep -q 'helio --version' "$suite/stderr" ||
    fail "expected usage for extra arguments to --version"
pass version

sh "$root/tests/check.sh" "$compiler" "$artifacts"
pass editor-checking
sh "$root/tests/check-lifetime.sh" "$compiler"
pass check-lifetime
sh "$root/tests/lsp.sh" "$compiler"
pass language-server
sh "$root/tests/nested-match.sh" "$compiler" "$artifacts"
pass nested-match-patterns
sh "$root/tests/io.sh" "$compiler" "$artifacts"
pass io-library
sh "$root/tests/filesystem.sh" "$compiler" "$artifacts"
pass filesystem-library
sh "$root/tests/metadata.sh" "$compiler" "$artifacts"
pass file-metadata-library
sh "$root/tests/streams.sh" "$compiler" "$artifacts"
pass scoped-streams
sh "$root/tests/process.sh" "$compiler" "$artifacts"
pass process-library
sh "$root/tests/process-run.sh" "$compiler" "$artifacts"
pass process-run
sh "$root/tests/process-env.sh" "$compiler" "$artifacts"
pass process-env
sh "$root/tests/hash-keys.sh" "$compiler" "$artifacts"
pass hash-key-contract
sh "$root/tests/maps.sh" "$compiler" "$artifacts"
pass typed-maps
sh "$root/tests/sets.sh" "$compiler" "$artifacts"
pass typed-set-contract
sh "$root/tests/libraries.sh" "$compiler" "$artifacts"
pass qualified-standard-libraries
sh "$root/tests/module-collisions.sh" "$compiler"
pass standard-local-module-collisions

positive effect-contracts-example "$examples/io/effect_contracts.hlo" 'value: 3
item
text
'

cat > "$suite/effect-transitive.hlo" <<'PROGRAM'
import io;
func greeting(name: string) -> string { "Hello, $name!"; }
@uses console
func say(name: string) { io.println(greeting(name)); }
@uses console
func main() { say("Helio"); }
PROGRAM
positive effect-transitive "$suite/effect-transitive.hlo" 'Hello, Helio!
'

cat > "$suite/effect-generic-defaults.hlo" <<'PROGRAM'
import io;
@uses console
func announce[T](value: T, prefix: string = "value") -> T {
    io.println("$prefix");
    value;
}
@uses console
func main() {
    io.println(announce(7));
    io.println(announce("x", prefix: "text"));
}
PROGRAM
positive effect-generic-defaults "$suite/effect-generic-defaults.hlo" 'value
7
text
x
'

cat > "$suite/effect-recursion.hlo" <<'PROGRAM'
import io;
@uses console
func count(n: int) {
    if n > 0 { io.println(n); count(n - 1); }
}
@uses console
func main() { count(3); }
PROGRAM
positive effect-recursion "$suite/effect-recursion.hlo" '3
2
1
'

cat > "$suite/effect-unused-pure-imports.hlo" <<'PROGRAM'
import io;
import math;
import path;
import process;
import text;
func pure(value: string) -> string { path.join("a", value); }
@uses console, filesystem, process, clock
func declared() -> int { pure("b").len; }
@uses console, filesystem, process, clock
func main() -> int { declared(); 0; }
PROGRAM
positive effect-unused-pure-imports "$suite/effect-unused-pure-imports.hlo" ''

mkdir -p "$suite/effect-module"
cat > "$suite/effect-module/helper.hlo" <<'PROGRAM'
import io;
@uses console
pub func say(value: string) { io.println(value); }
PROGRAM
cat > "$suite/effect-module/main.hlo" <<'PROGRAM'
import io;
import "./helper.hlo";
@uses console
func show(value: string) { helper.say(value); }
@uses console
func wrapper(value: string) { show(value); }
@uses console
func main() { wrapper("wrapped"); }
PROGRAM
positive effect-imported-wrapper "$suite/effect-module/main.hlo" 'wrapped
'

cat > "$suite/effect-stream.hlo" <<'PROGRAM'
import io;
@uses filesystem
func probe(path: string) -> result[int, io.IoError] {
    stream read path as input {
    }?;
    ok(1);
}
@uses console, filesystem
func main() -> int {
    match probe("doc/examples/basics/hello_world.hlo") {
        ok(n) { io.println(n); }
        err(e) { io.println("err ${e.operation}"); }
    }
    0;
}
PROGRAM
positive effect-implicit-stream "$suite/effect-stream.hlo" '1
'

negative effect-unknown '@uses network
func main() { }' 1:7 "unknown effect 'network'" '@uses network' '      ^^^^^^^'
negative effect-duplicate '@uses console, console
func main() { }' 1:16 "duplicate effect 'console'" '@uses console, console' '               ^^^^^^^'
negative effect-duplicate-annotation '@uses console
@uses console
func main() { }' 2:2 'duplicate @uses annotation' '@uses console' ' ^^^^'
negative effect-struct-annotation '@uses console
struct S { x: int }
func main() { }' 1:1 'effect annotations are only allowed on functions' '@uses console' '^'
negative effect-provides-user '@provides console
func main() { }' 1:2 'effect providers are restricted to bundled standard library sources' '@provides console' ' ^^^^^^^^'
negative effect-missing-console 'import io;
func main() { io.println(1); }' 2:18 "call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'main'" 'func main() { io.println(1); }' '                 ^^^^^^^'
negative effect-transitive-missing 'import io;
@uses console
func say() { io.println(1); }
func main() { say(); }' 4:15 "call to 'say' uses undeclared effect 'console'; add '@uses console' to 'main'" 'func main() { say(); }' '              ^^^'
negative effect-multiple-missing 'import io;
@uses console, filesystem
func helper() { io.println("x"); }
@uses console
func main() { helper(); }' 5:15 "call to 'helper' uses undeclared effect 'filesystem'; change '@uses console' on 'main' to '@uses console, filesystem'" 'func main() { helper(); }' '              ^^^^^^'
negative effect-multiple-plural 'import io;
@uses console, filesystem
func helper() { io.println("x"); }
func main() { helper(); }' 4:15 "call to 'helper' uses undeclared effects 'console, filesystem'; add '@uses console, filesystem' to 'main'" 'func main() { helper(); }' '              ^^^^^^'

negative effect-generic-missing 'import io;
func announce[T](value: T) -> T {
    io.println("item");
    value;
}
func main() { announce(1); }' 3:8 "call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'announce'" '    io.println("item");' '       ^^^^^^^'
negative effect-recursive-missing 'import io;
func count(n: int) {
    if n > 0 { io.println(n); count(n - 1); }
}
func main() { }' 3:19 "call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'count'" '    if n > 0 { io.println(n); count(n - 1); }' '                  ^^^^^^^'
negative effect-stream-missing 'import io;
func copy(input_path: string) -> result[int, io.IoError] {
    stream read input_path as input {
    }?;
    ok(1);
}
func main() -> int { 0; }' 3:31 "stream scope uses undeclared effect 'filesystem'; add '@uses filesystem' to 'copy'" '    stream read input_path as input {' '                              ^^^^^'

# User modules cannot introduce trusted providers even when imported.
mkdir -p "$suite/effect-import"
printf '@provides console\npub func hidden() {}\n' > "$suite/effect-import/bad.hlo"
printf 'import "./bad.hlo";\nfunc main() {}\n' > "$suite/effect-import/main.hlo"
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/effect-import/main.hlo" -o "$suite/effect-import/out"
[ ! -e "$suite/effect-import/out" ] && [ ! -e "$suite/cc-invoked" ] || fail "user provides reached compilation"
grep -F "$suite/effect-import/bad.hlo:1:2: error: effect providers are restricted to bundled standard library sources" "$suite/stderr" > /dev/null ||
    fail "imported user provides diagnostic"
pass effect-imported-provides-rejected

# A local stdlib-looking path cannot claim trusted provider identity.
mkdir -p "$suite/effect-spoof/stdlib"
printf '@provides console\npub native func println(value: any);\n' > "$suite/effect-spoof/stdlib/io.hlo"
printf 'import "./stdlib/io.hlo";\nfunc main() {}\n' > "$suite/effect-spoof/main.hlo"
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/effect-spoof/main.hlo" -o "$suite/effect-spoof/out"
[ ! -e "$suite/effect-spoof/out" ] || fail "spoofed stdlib path published output"
grep -F "$suite/effect-spoof/stdlib/io.hlo:1:2: error: effect providers are restricted to bundled standard library sources" "$suite/stderr" > /dev/null ||
    fail "spoofed stdlib path was trusted"
pass effect-spoofed-path-rejected

ln -s "$root/stdlib/io.hlo" "$suite/effect-spoof/linked.hlo"
printf 'import "./linked.hlo";\nfunc main() {}\n' > "$suite/effect-spoof/linked-main.hlo"
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/effect-spoof/linked-main.hlo" -o "$suite/effect-spoof/linked-out"
[ ! -e "$suite/effect-spoof/linked-out" ] || fail "relative bundled path published output"
grep -F "bundled libraries must be imported by name" "$suite/stderr" > /dev/null ||
    fail "relative bundled path was not rejected"
pass effect-relative-bundled-rejected

mkdir -p "$suite/effect-module-error"
cat > "$suite/effect-module-error/helper.hlo" <<'PROGRAM'
import io;
pub func say() { io.println("x"); }
PROGRAM
cat > "$suite/effect-module-error/main.hlo" <<'PROGRAM'
import io;
import "./helper.hlo";
@uses console
func main() { helper.say(); }
PROGRAM
status_is 1 env CC="$suite/forbidden-cc" "$compiler" build "$suite/effect-module-error/main.hlo" -o "$suite/effect-module-error/out"
[ ! -e "$suite/effect-module-error/out" ] || fail "module effect error reached compilation"
grep -F "$suite/effect-module-error/helper.hlo:2:21: error: call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'say'" "$suite/stderr" > /dev/null ||
    fail "module effect diagnostic missing"
cp "$suite/stderr" "$suite/effect-module-error/build.err"
status_is 1 "$compiler" check "$suite/effect-module-error/main.hlo"
cmp -s "$suite/effect-module-error/build.err" "$suite/stderr" ||
    fail "check module effect diagnostic differs from build"
pass effect-module-check-parity


# CG1: reachability, stable names, deterministic output, path stripping,
# emission hygiene, and checked arithmetic boundaries.
cat > "$suite/cg1-reachability.hlo" <<'PROGRAM'
import io;
import math;
struct Unused { values: [int; 3] }
func unused(n: int) -> int { n + 1; }
func even(n: int) -> bool { if n == 0 { return true; } return odd(n - 1); }
func odd(n: int) -> bool { if n == 0 { return false; } return even(n - 1); }
func helper(x: int) -> int { x + 2; }
@uses console
func main() {
    io.println(helper(math.gcd(42, 18)));
    io.println(even(6));
}
PROGRAM
positive cg1-reachability "$suite/cg1-reachability.hlo" '8
true
'
grep -q 'h_f_helper' "$suite/emitted.c" &&
    grep -q 'h_f_even' "$suite/emitted.c" &&
    grep -q 'h_f_odd' "$suite/emitted.c" &&
    grep -q 'h_m_math_f_gcd' "$suite/emitted.c" &&
    ! grep -q 'h_f_unused' "$suite/emitted.c" &&
    ! grep -q 'h_t_Unused' "$suite/emitted.c" &&
    ! grep -q 'h_m_math_f_lcm' "$suite/emitted.c" &&
    ! grep -q 'h_tm_io_x_FileMetadata' "$suite/emitted.c" ||
    fail "CG1 reachability did not filter unused functions/types"
pass cg1-reachability-filter

mkdir "$suite/cg1-collision"
cat > "$suite/cg1-collision/a.hlo" <<'PROGRAM'
pub func b_f_c() -> int { 10; }
PROGRAM
cat > "$suite/cg1-collision/a_f_b.hlo" <<'PROGRAM'
pub func c() -> int { 20; }
PROGRAM
cat > "$suite/cg1-collision/main.hlo" <<'PROGRAM'
import io;
import "./a.hlo";
import "./a_f_b.hlo";
struct A_B { x: int }
struct Box[T] { value: T }
enum Mode_A { on }
enum Mode { a_on }
@uses console
func main() {
    io.println(a.b_f_c() + a_f_b.c());
    val p = Box[int] { value: 1 };
    val q = Box[A_B] { value: A_B { x: 2 } };
    io.println(p.value + q.value.x);
    io.println(Mode_A.on == Mode_A.on);
    io.println(Mode.a_on == Mode.a_on);
}
PROGRAM
positive cg1-collision-names "$suite/cg1-collision/main.hlo" '30
3
true
true
'
grep -q 'h_m_a_0f_0b_f_c' "$suite/emitted.c" &&
    grep -q 'h_m_a_f_b_0f_0c' "$suite/emitted.c" &&
    grep -q 'h_t_A_B' "$suite/emitted.c" &&
    grep -q 'h_tg_Box_g_' "$suite/emitted.c" &&
    grep -q 'H_ENUM_Mode_0A_x_on' "$suite/emitted.c" &&
    grep -q 'H_ENUM_Mode_x_a_0on' "$suite/emitted.c" ||
    fail "CG1 stable collision-free identifiers missing"

mkdir "$suite/cg1-det-a" "$suite/cg1-det-b"
cat > "$suite/cg1-det-a/main.hlo" <<'PROGRAM'
import io;
func helper(x: int) -> int { x + 1; }
@uses console
func main() { io.println(helper(41)); }
PROGRAM
cat > "$suite/cg1-det-b/main.hlo" <<'PROGRAM'
import io;
func helper(x: int) -> int { x + 1; }
@uses console
func main() { io.println(helper(41)); }
struct Unused { z: [int; 3] }
func unrelated(x: int) -> int { x * 9; }
PROGRAM
status_is 0 "$compiler" emit-c "$suite/cg1-det-a/main.hlo"
cp "$suite/stdout" "$suite/cg1-det-a.c"
status_is 0 "$compiler" emit-c "$suite/cg1-det-b/main.hlo"
cp "$suite/stdout" "$suite/cg1-det-b.c"
cmp -s "$suite/cg1-det-a.c" "$suite/cg1-det-b.c" ||
    fail "CG1 output changed after unrelated unreachable edit"
status_is 0 "$compiler" emit-c "$suite/cg1-det-a/main.hlo"
cmp -s "$suite/cg1-det-a.c" "$suite/stdout" ||
    fail "CG1 output changed across repeated runs"
pass cg1-deterministic-output

cat > "$suite/cg1-temp.hlo" <<'PROGRAM'
func add(a: int, b: int) -> int { a + b; }
func sub(a: int, b: int) -> int { a - b; }
func main() { add(1, 2); sub(4, 1); }
PROGRAM
positive cg1-temp-reset "$suite/cg1-temp.hlo" ''
[ "$(grep -o 'h_tmp_1\b' "$suite/emitted.c" | wc -l)" -ge 3 ] ||
    fail "CG1 temporary numbering did not reset per function"

cat > "$suite/cg1-hygiene.hlo" <<'PROGRAM'
import io;
struct Pair { a: int, b: int }
func side() -> int { 7; }
func choose(flag: bool, n: int) -> int {
    val x = if flag { n + 1; } else { n - 1; };
    var y = 0;
    y = x + 2;
    val o: option[int] = tag option[int].some(x);
    match o {
        some(v) { y = v; }
        none { y = 7; }
    }
    y;
}
@uses console
func main() {
    val p = Pair { a: 1, b: 2 };
    val xs = [1, 2, 3];
    side();
    io.println(choose(true, 4));
    io.println(p.a + p.b + xs[2]);
}
PROGRAM
positive cg1-emission-hygiene "$suite/cg1-hygiene.hlo" '5
6
'
! grep -q '(void)(\*h_tmp' "$suite/emitted.c" ||
    fail "CG1 read discarded assignment result"
grep -q '(void)(h_tmp_' "$suite/emitted.c" ||
    fail "CG1 dropped necessary discarded call suppression"
! grep -q 'h_tmp_1 = {0}' "$suite/emitted.c" ||
    fail "CG1 retained zero initialization for fully assigned branch"
! grep -q 'h_tmp_2 = {0}' "$suite/emitted.c" ||
    fail "CG1 retained zero initialization for aggregate literal"
pass cg1-emission-hygiene-check

mkdir -p "$suite/cg1-paths/lib"
cat > "$suite/cg1-paths/lib/helper.hlo" <<'PROGRAM'
pub func boom(n: int) -> int { n / 0; }
PROGRAM
cat > "$suite/cg1-paths/main.hlo" <<'PROGRAM'
import io;
import math;
import "./lib/helper.hlo";
@uses console
func main() {
    io.println(helper.boom(4) + 1);
    io.println(math.sqrt(1.0));
}
PROGRAM
status_is 0 "$compiler" emit-c "$suite/cg1-paths/main.hlo"
cp "$suite/stdout" "$suite/cg1-paths.c"
grep -q 'main.hlo:6:' "$suite/cg1-paths.c" &&
    grep -q 'lib/helper.hlo:1:' "$suite/cg1-paths.c" &&
    ! grep -Fq "$suite/" "$suite/cg1-paths.c" &&
    ! grep -Fq "$root/" "$suite/cg1-paths.c" ||
    fail "CG1 generated diagnostic strings leaked host paths"
status_is 1 "$compiler" run "$suite/cg1-paths/main.hlo"
grep -Fq 'lib/helper.hlo:1:' "$suite/stderr" &&
    ! grep -Fq "$suite/" "$suite/stderr" ||
    fail "CG1 runtime trap did not use logical path"
cat > "$suite/cg1-paths/lib/badmod.hlo" <<'PROGRAM'
pub func wrong() -> int { false; }
PROGRAM
cat > "$suite/cg1-paths/bad.hlo" <<'PROGRAM'
import "./lib/badmod.hlo";
func main() { badmod.wrong(); }
PROGRAM
status_is 1 "$compiler" check "$suite/cg1-paths/bad.hlo" --strip-paths
grep -Fq 'lib/badmod.hlo:1:' "$suite/stderr" &&
    ! grep -Fq "$suite/" "$suite/stderr" ||
    fail "CG1 --strip-paths did not render logical frontend diagnostic"
status_is 1 "$compiler" emit-c "$suite/cg1-paths/bad.hlo" --strip-paths
grep -Fq 'lib/badmod.hlo:1:' "$suite/stderr" ||
    fail "CG1 emit-c --strip-paths failed"
pass cg1-path-stripping

cat > "$suite/cg1-arithmetic.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() {
    io.println(9223372036854775807 + 1);
}
PROGRAM
status_is 1 "$compiler" run "$suite/cg1-arithmetic.hlo"
grep -Fq 'integer overflow' "$suite/stderr" || fail "CG1 addition overflow did not trap"
cat > "$suite/cg1-math-arithmetic.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() { io.println(math.abs_int(int.min_value)); }
PROGRAM
status_is 1 "$compiler" run "$suite/cg1-math-arithmetic.hlo"
grep -Fq 'integer overflow' "$suite/stderr" || fail "CG1 abs_int overflow did not trap"
cat > "$suite/cg1-div-arithmetic.hlo" <<'PROGRAM'
import io;
@uses console
func main() { val x = int.min_value; val y = -1; io.println(x / y); }
PROGRAM
status_is 1 "$compiler" run "$suite/cg1-div-arithmetic.hlo"
grep -Fq 'integer division by zero or overflow' "$suite/stderr" ||
    fail "CG1 division overflow did not trap"
cat > "$suite/cg1-rem-arithmetic.hlo" <<'PROGRAM'
import io;
@uses console
func main() { val x = int.min_value; val y = -1; io.println(x % y); }
PROGRAM
status_is 1 "$compiler" run "$suite/cg1-rem-arithmetic.hlo"
grep -Fq 'integer division by zero or overflow' "$suite/stderr" ||
    fail "CG1 remainder overflow did not trap"
cat > "$suite/cg1-lcm-arithmetic.hlo" <<'PROGRAM'
import io;
import math;
@uses console
func main() { io.println(math.lcm(9223372036854775807, 2)); }
PROGRAM
status_is 1 "$compiler" run "$suite/cg1-lcm-arithmetic.hlo"
grep -Fq 'integer overflow' "$suite/stderr" || fail "CG1 lcm overflow did not trap"
pass cg1-checked-arithmetic-boundaries

printf 'PASS: %d cases\n' "$count"
