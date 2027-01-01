#!/bin/sh
# Exercise qualified intrinsic contracts and reject removed global calls.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cat > "$work/io.hlo" <<'HLO'
import process;
import io;
@uses filesystem
func contents(path: string) -> string { io.read_file(path); }
@uses console, filesystem, process
func main() {
    io.print("Count: "); io.println(3);
    io.println(1.5); io.println(true);
    io.eprint("error: "); io.eprintln(false);
    val path = process.arg_at(0);
    io.write_file(path, "a\0b\nlast");
    val bytes = contents(path);
    io.println(bytes.len);
    io.write_file(process.arg_at(1), bytes);
    val reader = io.file_open_read(path);
    match io.file_read_line(reader) {
        some(line) { io.println(line.len); }
        none { process.exit_code(10); }
    }
    match io.file_read_line(reader) {
        some(line) { io.println(line); }
        none { process.exit_code(11); }
    }
    match io.file_read_line(reader) {
        some(line) { process.exit_code(12); }
        none { io.println("EOF"); }
    }
    io.file_close(reader);
    val writer = io.file_open_write(path);
    io.file_write(writer, "one"); io.file_close(writer);
    val append = io.file_open_append(path);
    io.file_write(append, "two"); io.file_close(append);
    io.println(io.read_file(path));
    for true {
        match io.read_line() {
            some(line) { io.println(line); }
            none { break; }
        }
    }
    io.print("legacy "); io.println(io.read_file(path));
}
HLO
"$compiler" emit-c "$work/io.hlo" > "$work/io.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/io.c" -o "$work/io" -lm
printf 'input\n\nlast' | "$work/io" "$work/file" "$work/copy" > "$work/out" 2> "$work/err"
printf 'Count: 3\n1.5\ntrue\n8\n3\nlast\nEOF\nonetwo\ninput\n\nlast\nlegacy onetwo\n' > "$work/expected"
cmp "$work/expected" "$work/out"
printf 'error: false\n' > "$work/expected"
cmp "$work/expected" "$work/err"
printf 'a\000b\nlast' > "$work/expected"
cmp "$work/expected" "$work/copy"
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/io.c" > "$artifacts/io-library.raw"
fi
cat > "$work/results.hlo" <<'HLO'
import process;
import io;
@uses filesystem
func load(path: string) -> result[string, io.IoError] {
    val bytes = io.read_file_result(path)?;
    ok(bytes);
}
func summary(error: io.IoError) -> string {
    "${error.operation} ${error.kind} ${error.message.len > 0}";
}
@uses console, filesystem, process
func main() {
    val path = process.arg_at(0);
    match io.write_file_result(path, "a\0b\nlast") {
        ok(count) { io.println("wrote $count"); }
        err(error) { io.println("write ${summary(error)}"); }
    }
    match load(path) {
        ok(bytes) {
            io.println("read ${bytes.len}");
            io.println(bytes == "a\0b\nlast");
            io.println(io.read_file(path) == bytes);
        }
        err(error) { io.println("read ${summary(error)}"); }
    }
    match load(process.arg_at(1)) {
        ok(bytes) { io.println("unexpected"); }
        err(error) { io.println("missing ${summary(error)}"); }
    }
    match io.read_file_result("bad\0path") {
        ok(bytes) { io.println("unexpected"); }
        err(error) { io.println("read-path ${error.operation} ${error.kind} ${error.message.len > 0}"); }
    }
    match io.write_file_result("bad\0path", "x") {
        ok(count) { io.println("unexpected"); }
        err(error) { io.println("write-path ${error.operation} ${error.kind} ${error.message.len > 0}"); }
    }
    match io.write_file_result(process.arg_at(2), "x") {
        ok(count) { io.println("unexpected"); }
        err(error) { io.println("directory-write ${summary(error)}"); }
    }
    match io.read_file_result(process.arg_at(2)) {
        ok(bytes) { io.println("unexpected"); }
        err(error) { io.println("directory-read ${error.operation} ${error.kind} ${error.message.len > 0}"); }
    }
}
HLO
mkdir "$work/directory"
"$compiler" emit-c "$work/results.hlo" > "$work/results.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/results.c" -o "$work/results" -lm
"$work/results" "$work/result-file" "$work/missing" "$work/directory" > "$work/out" 2> "$work/err"
printf 'wrote 8\nread 8\ntrue\ntrue\nmissing open not_found true\nread-path path invalid_path true\nwrite-path path invalid_path true\ndirectory-write open is_directory true\ndirectory-read read is_directory true\n' > "$work/expected"
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
cat > "$work/read-directory.hlo" <<'HLO'
import io;
import process;
@uses filesystem, process
func main() {
    io.read_file(process.arg_at(0));
}
HLO
"$compiler" build "$work/read-directory.hlo" -o "$work/read-directory"
status=0
"$work/read-directory" "$work/directory" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && grep -F 'path is a directory' "$work/err" > /dev/null
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/results.c" > "$artifacts/io-results.raw"
fi
if [ -e /dev/full ]; then
    cat > "$work/full.hlo" <<'HLO'
import io;
@uses console, filesystem
func main() {
    match io.write_file_result("/dev/full", "hello") {
        ok(count) { io.println("unexpected"); }
        err(error) {
            if error.operation == "write" && (error.kind == "no_space" || error.kind == "partial_write" || error.kind == "io") {
                io.println("full write true");
            } else { io.println("unexpected ${error.operation} ${error.kind}"); }
        }
    }
}
HLO
    "$compiler" run "$work/full.hlo" > "$work/out" 2> "$work/err"
    printf 'full write true\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    [ ! -s "$work/err" ]
fi
cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"
rejections=0
reject() {
    rejections=$((rejections + 1))
    printf '%s\n' "$1" > "$work/bad.hlo"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$work/bad.hlo" -o "$work/bad" > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/bad" ]
    grep -F "$2" "$work/err" > /dev/null
    grep '\^' "$work/err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/io-rejection-$rejections.raw"
    fi
}
reject 'func main() { io.println(1); }' "unknown module 'io'"
reject 'func main() { println(1); }' "undefined function 'println'"
reject 'import io; func main() { println(1); }' "undefined function 'println'"
reject 'import io; import io; func main() {}' 'duplicate import'
reject 'import io; func main() { io.arg_count(); }' "unknown export 'arg_count'"
reject 'import io; func main() { io.missing(); }' "unknown export 'missing'"
reject 'import io; func main() { io.println(); }' 'wrong argument count'
reject 'import io; func main() { io.read_file(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.read_file_result(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.read_file_result(); }' 'wrong argument count'
reject 'import io; func main() { io.write_file_result("x"); }' 'wrong argument count'
reject 'import io; func main() { io.write_file_result("x", 1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.read_file_result("x").missing; }' "unknown field 'missing'"
reject 'import io; func main() { io.println([1, 2]); }' 'print expects a primitive value'
reject 'import io; func main() { io.println(value: 1); }' "unknown parameter 'value'"
reject 'pub native func println(value: any); func main() {}' 'native declarations are restricted to bundled libraries'
reject 'native func println(value: any); func main() {}' 'native declaration must be public'
mkdir "$work/local"
printf 'pub func value() -> int { 7; }\n' > "$work/local/io.hlo"
reject 'import "./local/io.hlo"; func main() { io.println(1); }' "unknown export 'println'"
reject 'import io; import "./local/io.hlo"; func main() {}' "ambiguous module name 'io'"
reject 'import "./local/io.hlo"; import io; func main() {}' "ambiguous module name 'io'"
printf 'PASS: qualified io, removed aliases, binary and streaming I/O, diagnostics\n'
