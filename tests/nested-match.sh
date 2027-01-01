#!/bin/sh
# Exhaustive nested option/result match patterns across parser, checker, and C99 lowering.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/nested.hlo" <<'HLO'
import array;
import io;

@uses console
func subject(n: int) -> result[option[int], string] {
    io.println("subject $n");
    if n == 0 { ok(none()); }
    else if n == 1 { ok(some(7)); }
    else { err("bad $n"); };
}

func describe(value: result[option[int], string]) -> string {
    match value {
        err(reason) { "err:$reason"; }
        ok(none) { "empty"; }
        ok(some(number)) { "ok:$number"; }
    };
}

func decode(value: option[result[int, string]]) -> string {
    match value {
        some(ok(number)) { "inner-ok:$number"; }
        some(err(message)) { "inner-err:$message"; }
        none { "outer-none"; }
    };
}

func deep(value: result[option[result[option[int], string]], string]) -> string {
    match value {
        ok(some(ok(some(n)))) { "deep:$n"; }
        ok(some(ok(none))) { "deep-empty"; }
        ok(some(err(e))) { "deep-err:$e"; }
        ok(none) { "deep-none"; }
        err(top) { "top-err:$top"; }
    };
}

@uses console, filesystem
func nested_lines(path: string) -> result[int, io.IoError] {
    var count = 0;
    stream read path as input {
        for true {
            match io.stream_read_line(input) {
                ok(some(line)) { count += 1; io.println(line); }
                ok(none) { break; }
                err(error) { return err(error); }
            }
        }
    }?;
    ok(count);
}

func consume(value: result[option[owned[int]], int]) -> int {
    match value {
        ok(some(data)) { data[0]; }
        ok(none) { -1; }
        err(code) { code; }
    };
}

func stopping_branch_move(stop: bool) -> int {
    arena scratch {
        val kept = array.alloc(scratch, 1, 9);
        val choice: result[option[int], string] = if stop { ok(some(1)); } else { err("no"); };
        match choice {
            ok(some(number)) {
                val moved = kept;
                return moved[0] + number;
            }
            ok(none) { 0; }
            err(reason) { 0; }
        };
        return kept[0];
    }
}

func text_result(n: int) -> result[option[string], string] {
    if n == 0 { ok(none()); }
    else if n == 1 { ok(some("a" + "b")); }
    else { err("bad" + "!"); };
}

func none_bindings(value: result[string, int]) -> string {
    match value {
        ok(none) { "ok-bind:$none"; }
        err(code) { "err:$code"; }
    };
}

func err_none_binding(value: result[int, string]) -> string {
    match value {
        ok(code) { "ok:$code"; }
        err(none) { "err-bind:$none"; }
    };
}

func some_none_binding(value: option[string]) -> string {
    match value {
        some(none) { "some-bind:$none"; }
        none { "none"; }
    };
}

func nested_some_none(value: option[option[int]]) -> string {
    match value {
        some(none) { "nested-none"; }
        some(some(n)) { "nested:$n"; }
        none { "outer-none"; }
    };
}

func deep_none_binding(value: result[option[result[string, int]], string]) -> string {
    match value {
        ok(some(ok(none))) { "deep-bind:$none"; }
        ok(some(err(code))) { "deep-err:$code"; }
        ok(none) { "deep-none"; }
        err(reason) { "top-err:$reason"; }
    };
}

@uses console, filesystem
func main() {
    io.println(describe(subject(1)));
    io.println(describe(subject(0)));
    io.println(describe(subject(2)));
    io.println(decode(some(ok(4))));
    io.println(decode(some(err("no"))));
    io.println(decode(none()));
    io.println(deep(ok(some(ok(some(3))))));
    io.println(deep(ok(some(ok(none())))));
    io.println(deep(ok(some(err("inner")))));
    io.println(deep(ok(none())));
    io.println(deep(err("outer")));
    match nested_lines("/dev/null") {
        ok(lines) { io.println("lines:$lines"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match text_result(1) {
        ok(some(text)) { io.println(text); }
        ok(none) { io.println("none"); }
        err(error) { io.println(error); }
    }
    arena scratch {
        val wrapped = tag result[option[owned[int]], int].ok(tag option[owned[int]].some(array.alloc(scratch, 1, 9)));
        io.println(consume(wrapped));
    }
    io.println(stopping_branch_move(true));
    io.println(stopping_branch_move(false));
    val whole: result[option[int], string] = ok(some(5));
    match whole {
        ok(inner) { match inner { some(v) { io.println("whole:$v"); } none {} } }
        err(reason) { io.println(reason); }
    }
    io.println(none_bindings(tag result[string, int].ok("text")));
    io.println(err_none_binding(tag result[int, string].err("failure")));
    io.println(some_none_binding(tag option[string].some("value")));
    io.println(nested_some_none(tag option[option[int]].some(tag option[int].none())));
    io.println(deep_none_binding(tag result[option[result[string, int]], string].ok(
        tag option[result[string, int]].some(tag result[string, int].ok("leaf")))));
}
HLO

cat > "$work/expected" <<'EXPECTED'
subject 1
ok:7
subject 0
empty
subject 2
err:bad 2
inner-ok:4
inner-err:no
outer-none
deep:3
deep-empty
deep-err:inner
deep-none
top-err:outer
lines:0
ab
9
10
9
whole:5
ok-bind:text
err-bind:failure
some-bind:value
nested-none
deep-bind:leaf
EXPECTED

"$compiler" build "$work/nested.hlo" -o "$work/nested"
"$work/nested" > "$work/out" 2> "$work/err"
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
"$compiler" run "$work/nested.hlo" > "$work/out" 2> "$work/err"
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
"$compiler" emit-c "$work/nested.hlo" > "$work/nested.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/nested.c" -o "$work/from-c" -lm
"$work/from-c" > "$work/out"
cmp "$work/expected" "$work/out"
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/nested.c" > "$artifacts/nested-match.raw"
fi

cat > "$work/forbidden-cc" <<'CC'
#!/bin/sh
touch "$(dirname "$0")/cc-invoked"
exit 90
CC
chmod +x "$work/forbidden-cc"
rejections=0
reject() {
    rejections=$((rejections + 1))
    printf '%s\n' "$1" > "$work/bad.hlo"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$work/bad.hlo" -o "$work/bad" > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/bad" ] && [ ! -e "$work/cc-invoked" ]
    grep -F "$2" "$work/err" > /dev/null
    grep -E 'bad\.hlo:[0-9]+:[0-9]+: error:' "$work/err" > /dev/null
    grep '\^' "$work/err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/nested-match-rejection-$rejections.raw"
    fi
}

reject 'func main() { match (tag result[option[int], string].ok(tag option[int].some(1))) { ok(some(x)) {} err(e) {} } }' 'match pattern is not exhaustive: missing ok(none)'
reject 'func main() { match (tag option[result[int, string]].some(tag result[int, string].ok(1))) { some(ok(x)) {} none {} } }' 'match pattern is not exhaustive: missing some(err)'
reject 'func main() { match (tag result[option[int], string].ok(tag option[int].some(1))) { ok(inner) {} ok(none) {} err(e) {} } }' 'overlapping match pattern'
reject 'func main() { match (tag option[option[int]].some(tag option[int].some(1))) { some(inner) {} some(some(x)) {} some(none) {} none {} } }' 'overlapping match pattern'
reject 'func main() { match (tag result[int, string].ok(1)) { ok(some(x)) {} err(e) {} } }' "invalid variant 'some' for int"
reject 'func main() { match (tag option[option[int]].some(tag option[int].none())) { some(none(x)) {} none {} } }' 'pattern does not accept a payload binding'
reject 'func main() { match (tag option[option[int]].some(tag option[int].none())) { some(none()) {} none {} } }' 'expected identifier'
reject 'func main() { match (tag option[option[int]].some(tag option[int].none())) { some(some()) {} some(none) {} none {} } }' 'expected identifier'
reject 'func main() { match (tag option[option[int]].some(tag option[int].some(1))) { some(some(n)) {} some(none) {} } }' 'match requires both some and none cases'
reject 'func main() { match (tag option[option[int]].some(tag option[int].some(1))) { some(some(n)) { n + "x"; } some(none) {} none {} } }' 'type mismatch: expected int, got string'
reject 'func main() { match (tag option[option[int]].some(tag option[int].some(1))) { some(some(n)) {} some(none) { n; } none {} } }' "undefined binding 'n'"
reject 'func main() { match (tag option[option[int]].some(tag option[int].some(1))) { some(some(n)) {} none {} } }' 'match pattern is not exhaustive: missing some(none)'
reject 'func main() { match (tag result[option[int], string].ok(tag option[int].some(1))) { ok(some(x)) {} ok(none) {} ok(some(y)) {} err(e) {} } }' 'overlapping match pattern'
reject 'func main() { match (tag option[int].none()) { none {} none {} } }' 'duplicate match case'
reject 'func main() { match (tag option[int].none()) { some(n) {} } }' 'match requires both some and none cases'
reject 'func main() { match (tag option[int].none()) { err(message) {} none {} } }' "invalid variant 'err' for option[int]"
reject 'func main() { match (tag option[int].none()) { some {} none {} } }' 'pattern requires a payload binding'
reject 'func main() { match (tag option[int].none()) { none(x) {} some(n) {} } }' 'pattern does not accept a payload binding'
reject 'import array;
import io;
func main() { arena a { val data = array.alloc(a, 1, 0); val wrapped = tag result[option[owned[int]], string].ok(tag option[owned[int]].some(data)); match wrapped { ok(some(x)) { val copy = x; io.println(x.len); } ok(none) {} err(e) {} } } }' "use of moved owned handle 'x'"
reject 'func main() { arena a { val wrapped = tag result[option[owned[int]], string].ok(tag option[owned[int]].none()); match wrapped { ok(some(x)) {} ok(none) {} err(e) {} } match wrapped { ok(inner) {} err(e) {} } } }' "use of moved tagged value 'wrapped'"
reject 'import array;
import io;
func main() {
    arena a {
        val handle = array.alloc(a, 1, 9);
        val value: result[option[int], string] = ok(some(1));
        match value {
            ok(some(number)) { val moved = handle; io.println(moved[0]); }
            ok(none) {}
            err(error) {}
        }
        io.println(handle[0]);
    }
}' "use of moved owned handle 'handle'"
reject 'import array;
func main() { arena a { var out = array.slice(array.alloc(a, 1, 0), 0, 1); arena b { val wrapped = tag result[option[view[int]], int].ok(tag option[view[int]].some(array.slice(array.alloc(b, 1, 9), 0, 1))); out = match wrapped { ok(some(part)) { part; } ok(none) { out; } err(code) { out; } }; } } }' 'scoped value would escape its arena'
reject 'func main() { match (tag option[option[int]].some(tag option[int].none())) { some(some(1)) {} some(none) {} none {} } }' 'expected identifier'
reject 'func main() { match (tag option[option[int]].some(tag option[int].none())) { some() {} none {} } }' 'expected identifier'
reject 'func main() { match (tag option[int].none()) { some(some(n)) {} none {} } }' "invalid variant 'some' for int"
