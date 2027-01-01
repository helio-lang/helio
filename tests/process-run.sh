#!/bin/sh
# Public process execution: arguments, status, inherited streams, cleanup,
# recoverable launch failures, effects, and diagnostics.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/child.sh" <<'CHILD'
#!/bin/sh
code=$1
shift
printf 'argc=%s\n' "$#"
for arg in "$@"; do printf '<%s>\n' "$arg"; done
if [ "$(pwd)" = "${EXPECT_CWD:-}" ]; then printf 'cwd=ok\n'; else printf 'cwd=bad\n'; fi
printf 'env=%s\n' "${HELIO_PROCESS_TEST:-unset}"
printf 'child-stderr\n' >&2
exit "$code"
CHILD
cat > "$work/noargs.sh" <<'CHILD'
#!/bin/sh
printf 'noargs\n'
exit 3
CHILD
cat > "$work/read.sh" <<'CHILD'
#!/bin/sh
line=
IFS= read -r line || true
printf 'stdin=<%s>\n' "$line"
exit 0
CHILD
cat > "$work/signal.sh" <<'CHILD'
#!/bin/sh
kill -TERM $$
exit 0
CHILD
printf 'not a valid executable format\n' > "$work/badformat"
printf '#!/bin/sh\nexit 0\n' > "$work/noexec"
chmod +x "$work/child.sh" "$work/noargs.sh" "$work/read.sh" "$work/signal.sh" "$work/badformat"
mkdir "$work/dir"
mkdir "$work/bin"
cp "$work/badformat" "$work/bin/badcmd"
chmod +x "$work/bin/badcmd"

cat > "$work/process-run.hlo" <<'HLO'
import array;
import io;
import process;

@uses process
func launch_code(program: string, args: view[string]) -> result[int, process.ProcessError] {
    val status = process.run(program, args)?;
    ok(status.exit_code);
}

@uses console, process
func main() {
    val child = process.arg_at(0);
    val noargs = process.arg_at(1);
    val reader = process.arg_at(2);
    val signaler = process.arg_at(3);
    val badformat = process.arg_at(4);
    val noexec = process.arg_at(5);
    val directory = process.arg_at(6);
    val missing = process.arg_at(7);

    var args = array.alloc(4, "");
    args[0] = "7";
    args[1] = "two words";
    args[2] = "";
    args[3] = "\$HOME; echo injected";
    val shared = array.slice(args);

    io.print("parent-before:");
    match launch_code(child, shared) {
        ok(code) { io.println(" code=$code"); }
        err(error) { io.println(" unexpected ${error.operation}/${error.kind}"); }
    }
    match process.run(child, shared) {
        ok(status) { io.println("reuse ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("reuse-err ${error.operation}/${error.kind}"); }
    }
    io.println("arg0 ${args[0]}");

    val empty = array.alloc(0, "");
    val no_arguments = array.slice(empty);
    match process.run(noargs, no_arguments) {
        ok(status) { io.println("noargs ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("noargs-err ${error.operation}/${error.kind}"); }
    }
    match process.run(signaler, no_arguments) {
        ok(status) { io.println("signal ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("signal-err ${error.operation}/${error.kind}"); }
    }
    match process.run("", no_arguments) {
        ok(_) { io.println("empty-program unexpected"); }
        err(error) { io.println("empty-program ${error.operation}/${error.kind}/${error.code}/${error.message.len > 0}"); }
    }
    match process.run("bad\0name", no_arguments) {
        ok(_) { io.println("nul-program unexpected"); }
        err(error) { io.println("nul-program ${error.operation}/${error.kind}/${error.code}"); }
    }
    var nularg = array.alloc(1, "");
    nularg[0] = "bad\0arg";
    match process.run(child, array.slice(nularg)) {
        ok(_) { io.println("nul-arg unexpected"); }
        err(error) { io.println("nul-arg ${error.operation}/${error.kind}/${error.code}"); }
    }
    match process.run(missing, no_arguments) {
        ok(_) { io.println("missing unexpected"); }
        err(error) { io.println("missing ${error.operation}/${error.kind}/${error.code != 0}/${error.message.len > 0}"); }
    }
    match launch_code(missing, no_arguments) {
        ok(_) { io.println("propagated unexpected"); }
        err(error) { io.println("propagated ${error.operation}/${error.kind}/${error.message.len > 0}"); }
    }
    match process.run(badformat, no_arguments) {
        ok(status) { io.println("badformat ok ${status.exit_code}"); }
        err(error) { io.println("badformat ${error.operation}/${error.kind}/${error.code != 0}/${error.message.len > 0}"); }
    }
    match process.run(directory, no_arguments) {
        ok(status) { io.println("directory ok ${status.exit_code}"); }
        err(error) {
            if error.operation == "exec" && (error.kind == "permission_denied" || error.kind == "is_directory") && error.code != 0 && error.message.len > 0 {
                io.println("directory denied");
            } else {
                io.println("directory ${error.operation}/${error.kind}/${error.code != 0}");
            }
        }
    }
    match process.run(noexec, no_arguments) {
        ok(status) { io.println("noexec ok ${status.exit_code}"); }
        err(error) {
            if error.operation == "exec" && (error.kind == "permission_denied" || error.kind == "not_executable") && error.code != 0 && error.message.len > 0 {
                io.println("noexec denied");
            } else {
                io.println("noexec ${error.operation}/${error.kind}/${error.code != 0}");
            }
        }
    }

    var pathargs = array.alloc(2, "");
    pathargs[0] = "-c";
    pathargs[1] = "printf 'path-ok\\n'";
    match process.run("sh", array.slice(pathargs)) {
        ok(status) { io.println("path ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("path-err ${error.operation}/${error.kind}"); }
    }
    match process.run("badcmd", no_arguments) {
        ok(status) { io.println("path-badformat ok ${status.exit_code}"); }
        err(error) { io.println("path-badformat ${error.operation}/${error.kind}/${error.code != 0}"); }
    }

    match process.run(reader, no_arguments) {
        ok(status) { io.println("reader ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("reader-err ${error.operation}/${error.kind}"); }
    }
}
HLO

"$compiler" emit-c "$work/process-run.hlo" > "$work/process-run.c"
grep -F 'h_process_run_result' "$work/process-run.c" > /dev/null
if grep -F 'h_host_process_run' "$work/process-run.c" > /dev/null; then
    printf 'public process API lowered through the compiler-internal bridge\n' >&2
    exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/process-run.c" -o "$work/process-run" -lm
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/process-run.c" > "$artifacts/process-run.raw"
fi

printf 'from-parent\n' | \
    EXPECT_CWD="$root" HELIO_PROCESS_TEST="literal value" PATH="$work/bin:$PATH" \
    "$work/process-run" \
        "$work/child.sh" "$work/noargs.sh" "$work/read.sh" "$work/signal.sh" \
        "$work/badformat" "$work/noexec" "$work/dir" "$work/missing" \
    > "$work/out" 2> "$work/err"

cat > "$work/expected" <<'EXPECTED'
parent-before:argc=3
<two words>
<>
<$HOME; echo injected>
cwd=ok
env=literal value
 code=7
argc=3
<two words>
<>
<$HOME; echo injected>
cwd=ok
env=literal value
reuse 7 0
arg0 7
noargs
noargs 3 0
signal 143 15
empty-program program/invalid_input/0/true
nul-program program/invalid_input/0
nul-arg arguments/invalid_input/0
missing exec/not_found/true/true
propagated exec/not_found/true
badformat exec/not_executable/true/true
directory denied
noexec denied
path-ok
path 0 0
path-badformat exec/not_executable/true
stdin=<from-parent>
reader 0 0
EXPECTED
cmp "$work/expected" "$work/out"
printf 'child-stderr\nchild-stderr\n' > "$work/expected-err"
cmp "$work/expected-err" "$work/err"

cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"
rejections=0
reject() {
    rejections=$((rejections + 1))
    file="$work/bad-$rejections.hlo"
    printf '%s\n' "$1" > "$file"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$file" -o "$work/bad" > "$work/bad.out" 2> "$work/bad.err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/bad.out" ] && [ ! -e "$work/bad" ]
    grep -F "$2" "$work/bad.err" > /dev/null
    grep '\^' "$work/bad.err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/bad.err" > "$artifacts/process-run-rejection-$rejections.raw"
    fi
}
reject 'import array; import process; func main() { val empty = array.alloc(0, ""); process.run("true", array.slice(empty)); }' "call to 'process.run' uses undeclared effect 'process'; add '@uses process' to 'main'"
reject 'import process; func main() { process.run("true"); }' 'wrong argument count'
reject 'import process; func main() { process.run("true", "args"); }' 'type mismatch: expected view[string], got string'
reject 'import array; import process; @uses process func main() { val args = array.alloc(0, ""); process.run("true", args); }' 'type mismatch: expected view[string], got owned[string]; use array.slice(...) to create a read-only view'
reject 'import process; func inspect(error: process.ProcessError) -> int { error.missing; } func main() {}' "unknown field 'missing'"
reject 'import process; func inspect(status: process.ProcessStatus) -> int { status.missing; } func main() {}' "unknown field 'missing'"

printf 'PASS: public process execution, statuses, cleanup, errors, effects, diagnostics\n'
