#!/bin/sh
# Exercise the check-only compiler path and its structured diagnostic boundary.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-check.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
touch "$(dirname "$0")/cc-invoked"
exit 90
SHIM
chmod +x "$work/forbidden-cc"
export CC="$work/forbidden-cc"

run_check() {
    status=0
    "$compiler" check "$1" > "$work/out" 2> "$work/err" || status=$?
}

run_emit() {
    status=0
    "$compiler" emit-c "$1" > "$work/emit-out" 2> "$work/emit-err" || status=$?
}

record() {
    if [ -n "$artifacts" ]; then
        sed "s|$work|<fixture>|g" "$work/err" > "$artifacts/check-$1.raw"
    fi
}

run_check "$root/doc/examples/basics/hello_world.hlo"
[ "$status" -eq 0 ] && [ ! -s "$work/out" ] && [ ! -s "$work/err" ] && [ ! -e "$work/cc-invoked" ] || {
    echo 'valid check failed or emitted output' >&2
    exit 1
}

printf 'import io;\nfunc main() { if 3 { } }\n' > "$work/bad.hlo"
run_check "$work/bad.hlo"
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/cc-invoked" ] || {
    echo 'invalid check status/output mismatch' >&2
    exit 1
}
run_emit "$work/bad.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'check diagnostic differs from emit-c' >&2
    exit 1
}
record bad

mkdir "$work/lib"
printf 'pub func twice(n: int) -> int { n * 2; }\n' > "$work/lib/mod.hlo"
printf 'import io;\nimport "./mod.hlo";\n@uses console\nfunc main() { io.println(mod.twice(4)); }\n' > "$work/lib/main.hlo"
run_check "$work/lib/main.hlo"
[ "$status" -eq 0 ] && [ ! -s "$work/out" ] && [ ! -s "$work/err" ] && [ ! -e "$work/cc-invoked" ] || {
    echo 'valid imported check failed' >&2
    exit 1
}
printf 'pub func twice(n: int) -> int { false; }\n' > "$work/lib/mod.hlo"
run_check "$work/lib/main.hlo"
[ "$status" -eq 1 ] || { echo 'imported error check status' >&2; exit 1; }
run_emit "$work/lib/main.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'imported check diagnostic differs from emit-c' >&2
    exit 1
}
grep -F "$work/lib/mod.hlo:" "$work/err" > /dev/null || {
    echo 'imported diagnostic did not identify imported source' >&2
    exit 1
}
record import-error

printf 'pub func value() -> int { 7; }\n' > "$work/no-main.hlo"
run_check "$work/no-main.hlo"
[ "$status" -eq 1 ] && grep -F 'missing main function' "$work/err" > /dev/null || {
    echo 'check must still require an entry point' >&2
    exit 1
}
record no-main

printf 'import "./missing.hlo";\nfunc main() {}\n' > "$work/missing-root.hlo"
run_check "$work/missing-root.hlo"
[ "$status" -eq 1 ] || { echo 'missing import status' >&2; exit 1; }
run_emit "$work/missing-root.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'missing import diagnostic differs' >&2
    exit 1
}
record missing-import

printf 'import "./mod.hlo";\nimport "./mod.hlo";\nfunc main() {}\n' > "$work/lib/duplicate.hlo"
run_check "$work/lib/duplicate.hlo"
[ "$status" -eq 1 ] || { echo 'duplicate import status' >&2; exit 1; }
run_emit "$work/lib/duplicate.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'duplicate import diagnostic differs' >&2
    exit 1
}
record duplicate-import

printf 'import "./b.hlo";\nfunc main() { b.value(); }\n' > "$work/lib/a.hlo"
printf 'import "./a.hlo";\npub func value() -> int { 1; }\n' > "$work/lib/b.hlo"
run_check "$work/lib/a.hlo"
[ "$status" -eq 1 ] || { echo 'cycle status' >&2; exit 1; }
run_emit "$work/lib/a.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'cycle diagnostic differs' >&2
    exit 1
}
grep -F 'import cycle detected' "$work/err" > /dev/null || {
    echo 'cycle diagnostic missing' >&2
    exit 1
}
record cycle

printf 'func main() {\000}\n' > "$work/nul.hlo"
run_check "$work/nul.hlo"
[ "$status" -eq 1 ] || { echo 'NUL source should be a source error' >&2; exit 1; }
run_emit "$work/nul.hlo"
[ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
    echo 'NUL diagnostic differs' >&2
    exit 1
}
record nul

printf 'func main() {\n  val s = "😀"; if 3 { }\n}\n' > "$work/utf.hlo"
printf 'func main() {\r\n  if 3 { }\r\n}\r\n' > "$work/crlf.hlo"
printf 'func main() {\n\tif 3 { }\n}\n' > "$work/tab.hlo"
printf 'func main() {\n' > "$work/eof.hlo"
for name in utf crlf tab eof; do
    run_check "$work/$name.hlo"
    [ "$status" -eq 1 ] && [ ! -s "$work/out" ] || { echo "$name check status" >&2; exit 1; }
    run_emit "$work/$name.hlo"
    [ "$status" -eq 1 ] && cmp -s "$work/err" "$work/emit-err" || {
        echo "$name diagnostic differs from emit-c" >&2
        exit 1
    }
    record "$name"
done

run_check "$work/absent.hlo"
[ "$status" -eq 2 ] && [ ! -s "$work/out" ] || { echo 'missing root host failure status' >&2; exit 1; }
grep -F 'cannot open source file' "$work/err" > /dev/null || {
    echo 'missing root host failure message' >&2
    exit 1
}
[ ! -e "$work/cc-invoked" ] || { echo 'check invoked C compiler' >&2; exit 1; }

printf 'PASS: check-only CLI, imports, structured spans, and host failures\n'
