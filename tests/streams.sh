#!/bin/sh
# Recoverable scoped streams, typed handles, cleanup paths, and diagnostics.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/directory"

cat > "$work/streams.hlo" <<'HLO'
import array;
import io;
import process;

@uses filesystem
func failed() -> result[int, io.IoError] {
    match io.write_file_result("bad\0path", "x") {
        ok(count) { return ok(count); }
        err(error) { return err(error); }
    }
}

@uses filesystem
func copy(input_path: string, output_path: string) -> result[int, io.IoError] {
    var count = 0;
    var scratch = array.alloc(2, 7);
    stream read input_path as input {
        stream write output_path as output {
            var moved = scratch;
            for true {
                match io.stream_read_line(input)? {
                    some(line) {
                        if line == "skip" { continue; }
                        if line == "stop" { break; }
                        val written = io.stream_write(output, line)?;
                        val newline = io.stream_write(output, "\n")?;
                        count += 1;
                    }
                    none { break; }
                }
            }
            val movedAgain = moved;
            count += movedAgain[0] - 7;
        }?;
    }?;
    ok(count);
}

@uses filesystem
func early_ok(path: string, text: string) -> result[int, io.IoError] {
    stream write path as output {
        val written = io.stream_write(output, text)?;
        return ok(41);
    }?;
    ok(0);
}

@uses filesystem
func early_fail(path: string, text: string) -> result[int, io.IoError] {
    stream write path as output {
        val written = io.stream_write(output, text)?;
        return failed();
    }?;
    ok(0);
}

@uses filesystem
func prop_fail(path: string, text: string) -> result[int, io.IoError] {
    stream write path as output {
        val written = io.stream_write(output, text)?;
        val n = failed()?;
        return ok(n);
    }?;
    ok(0);
}

@uses filesystem
func loop_early(path: string, text: string) -> result[int, io.IoError] {
    stream write path as output {
        for i in 0..2 {
            if i == 1 {
                val written = io.stream_write(output, text)?;
                return ok(5);
            }
        }
    }?;
    ok(0);
}

@uses console, filesystem
func read_directory(path: string) -> result[bool, io.IoError] {
    val outcome = stream read path as input {
        match io.stream_read_line(input) {
            ok(line) { io.println("directory read unexpectedly succeeded"); }
            err(error) { io.println("directory ${error.operation}/${error.kind}"); }
        }
    };
    match outcome {
        ok(flag) { return ok(true); }
        err(error) {
            io.println("directory-scope ${error.operation}/${error.kind}");
            return err(error);
        }
    }
}

@uses console, filesystem, process
func main() -> int {
    val input = process.arg_at(0);
    val copied = process.arg_at(1);
    val early_path = process.arg_at(2);
    val prop_path = process.arg_at(3);
    val loop_path = process.arg_at(4);
    val explicit_path = process.arg_at(5);
    val directory = process.arg_at(6);

    match copy(input, copied) {
        ok(count) { io.println("copied $count"); }
        err(error) { io.println("copy ${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(copied) {
        ok(contents) { io.println("copy bytes ${contents == "one\ntwo\n"}"); }
        err(error) { io.println("copy read failed"); }
    }

    match early_ok(early_path, "early") {
        ok(value) { io.println("early ok $value"); }
        err(error) { io.println("early err ${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(early_path) {
        ok(contents) { io.println("early bytes ${contents == "early"}"); }
        err(error) { io.println("early read failed"); }
    }

    match early_fail(early_path, "body") {
        ok(value) { io.println("early-fail unexpectedly ok $value"); }
        err(error) { io.println("early-fail ${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(early_path) {
        ok(contents) { io.println("early-fail bytes ${contents == "body"}"); }
        err(error) { io.println("early-fail read failed"); }
    }

    match prop_fail(prop_path, "prop") {
        ok(value) { io.println("prop-fail unexpectedly ok $value"); }
        err(error) { io.println("prop-fail ${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(prop_path) {
        ok(contents) { io.println("prop-fail bytes ${contents == "prop"}"); }
        err(error) { io.println("prop-fail read failed"); }
    }

    match loop_early(loop_path, "loop") {
        ok(value) { io.println("loop-early ok $value"); }
        err(error) { io.println("loop-early err ${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(loop_path) {
        ok(contents) { io.println("loop-early bytes ${contents == "loop"}"); }
        err(error) { io.println("loop-early read failed"); }
    }

    var ran = false;
    val missing = stream read process.arg_at(7) as input {
        ran = true;
    };
    match missing {
        ok(flag) { io.println("missing unexpectedly ok"); }
        err(error) { io.println("missing ${error.operation}/${error.kind} ran=$ran"); }
    }
    match stream read process.arg_at(7) as input { } {
        ok(flag) { io.println("matched missing unexpectedly ok"); }
        err(error) { io.println("matched missing ${error.operation}/${error.kind}"); }
    }

    match read_directory(directory) {
        ok(flag) { io.println("directory scope ok"); }
        err(error) { io.println("directory returned ${error.operation}/${error.kind}"); }
    }

    val writer = io.open_write(explicit_path);
    match io.stream_write(writer, "first\n") {
        ok(count) { io.println("explicit write $count"); }
        err(error) { io.println("explicit write err ${error.operation}/${error.kind}"); }
    }
    match io.stream_close(writer) {
        ok(closed) { io.println("explicit close $closed"); }
        err(error) { io.println("explicit close err ${error.operation}/${error.kind}"); }
    }
    val appender = io.open_append(explicit_path);
    match io.stream_write(appender, "second\n") {
        ok(count) { io.println("explicit append $count"); }
        err(error) { io.println("explicit append err ${error.operation}/${error.kind}"); }
    }
    match io.stream_close(appender) {
        ok(closed) { io.println("explicit append close $closed"); }
        err(error) { io.println("explicit append close err ${error.operation}/${error.kind}"); }
    }
    val explicit_reader = io.open_read(explicit_path);
    for true {
        match io.stream_read_line(explicit_reader) {
            ok(line) {
                match line {
                    some(text) { io.println("explicit line $text"); }
                    none { break; }
                }
            }
            err(error) { io.println("explicit read err ${error.operation}/${error.kind}"); break; }
        }
    }
    match io.stream_close(explicit_reader) {
        ok(closed) { io.println("explicit reader close $closed"); }
        err(error) { io.println("explicit reader close err ${error.operation}/${error.kind}"); }
    }

    val persistent = io.open_read(input);
    arena scratch {
        match io.stream_read_line(persistent) {
            ok(line) {
                match line {
                    some(text) { io.println("arena inside $text"); }
                    none { io.println("arena inside eof"); }
                }
            }
            err(error) { io.println("arena inside err"); }
        }
    }
    match io.stream_read_line(persistent) {
        ok(line) {
            match line {
                some(text) { io.println("arena after $text"); }
                none { io.println("arena after eof"); }
            }
        }
        err(error) { io.println("arena after err"); }
    }
    match io.stream_close(persistent) {
        ok(closed) { io.println("arena stream close $closed"); }
        err(error) { io.println("arena stream close err"); }
    }
    return 0;
}
HLO

printf 'one\nskip\ntwo\nstop\nthree\nfour\n' > "$work/input"
"$compiler" build "$work/streams.hlo" -o "$work/streams"
"$work/streams" "$work/input" "$work/copied" "$work/early" "$work/prop" "$work/loop" "$work/explicit" "$work/directory" "$work/missing" > "$work/out" 2> "$work/err"
[ ! -s "$work/err" ]
cat > "$work/expected" <<'EXPECTED'
copied 2
copy bytes true
early ok 41
early bytes true
early-fail path/invalid_path
early-fail bytes true
prop-fail path/invalid_path
prop-fail bytes true
loop-early ok 5
loop-early bytes true
missing open/not_found ran=false
matched missing open/not_found
directory read/is_directory
directory scope ok
explicit write 6
explicit close true
explicit append 7
explicit append close true
explicit line first
explicit line second
explicit reader close true
arena inside one
arena after skip
arena stream close true
EXPECTED
cmp "$work/expected" "$work/out"
if [ -n "$artifacts" ]; then
    "$compiler" emit-c "$work/streams.hlo" > "$work/streams.c" 2> "$work/err"
    [ ! -s "$work/err" ]
    sed "s|$work/|<fixture>/|g" "$work/streams.c" > "$artifacts/streams.raw"
fi

if [ -e /dev/full ]; then
    cat > "$work/full.hlo" <<'HLO'
import io;

@uses filesystem
func failed() -> result[int, io.IoError] {
    match io.write_file_result("bad\0path", "x") {
        ok(count) { return ok(count); }
        err(error) { return err(error); }
    }
}

@uses filesystem
func normal() -> result[int, io.IoError] {
    stream write "/dev/full" as output {
        val written = io.stream_write(output, "x")?;
    }?;
    ok(1);
}

@uses filesystem
func early() -> result[int, io.IoError] {
    stream write "/dev/full" as output {
        val written = io.stream_write(output, "x")?;
        return ok(2);
    }?;
    ok(0);
}

@uses filesystem
func body_error() -> result[int, io.IoError] {
    stream write "/dev/full" as output {
        val written = io.stream_write(output, "x")?;
        return failed();
    }?;
    ok(0);
}

@uses filesystem
func propagated() -> result[int, io.IoError] {
    stream write "/dev/full" as output {
        val written = io.stream_write(output, "x")?;
        val n = failed()?;
        return ok(n);
    }?;
    ok(0);
}

@uses filesystem
func explicit_close() -> result[bool, io.IoError] {
    val output = io.open_write("/dev/full");
    val written = io.stream_write(output, "x");
    io.stream_close(output);
}

@uses console, filesystem
func write_failure() -> result[bool, io.IoError] {
    var saw_write_error = false;
    val outcome = stream write "/dev/full" as output {
        for i in 0..300 {
            match io.stream_write(output, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") {
                ok(count) { }
                err(error) {
                    saw_write_error = true;
                    break;
                }
            }
        }
    };
    match outcome {
        ok(flag) { io.println("write_error $saw_write_error close_ok true"); }
        err(error) { io.println("write_error $saw_write_error close ${error.operation} ${error.kind != ""}"); }
    }
    ok(saw_write_error);
}

@uses console, filesystem
func main() {
    match normal() {
        ok(value) { io.println("normal unexpectedly ok $value"); }
        err(error) { io.println("normal ${error.operation} ${error.kind != ""}"); }
    }
    match early() {
        ok(value) { io.println("early unexpectedly ok $value"); }
        err(error) { io.println("early ${error.operation} ${error.kind != ""}"); }
    }
    match body_error() {
        ok(value) { io.println("body-error unexpectedly ok $value"); }
        err(error) {
            io.println("body-error ${error.operation} ${error.kind != ""} ${error.message.len > 0}");
            io.println("body-mark ${error.message}");
        }
    }
    match propagated() {
        ok(value) { io.println("propagated unexpectedly ok $value"); }
        err(error) {
            io.println("propagated ${error.operation} ${error.kind != ""} ${error.message.len > 0}");
            io.println("prop-mark ${error.message}");
        }
    }
    match explicit_close() {
        ok(closed) { io.println("explicit unexpectedly ok $closed"); }
        err(error) { io.println("explicit ${error.operation} ${error.kind != ""}"); }
    }
    match write_failure() {
        ok(flag) { io.println("write-failure $flag"); }
        err(error) { io.println("write-failure err"); }
    }
}
HLO
    "$compiler" run "$work/full.hlo" > "$work/out" 2> "$work/err"
    [ ! -s "$work/err" ]
    grep -v '^body-mark ' "$work/out" | grep -v '^prop-mark ' > "$work/filtered"
    cat > "$work/expected" <<'EXPECTED'
normal close true
early close true
body-error close true true
propagated close true true
explicit close true
write_error true close_ok true
write-failure true
EXPECTED
    cmp "$work/expected" "$work/filtered"
    [ "$(grep -c -F 'body: path/invalid_path: path contains a NUL byte' "$work/out")" -eq 2 ]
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
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/stream-rejection-$rejections.raw"
    fi
}
reject 'import io; func main() { val outcome = stream read "/dev/null" as input { io.stream_close(input); }; }' 'scoped stream handle cannot be copied, moved, or closed manually'
reject 'import io; func main() { val outcome = stream read "/dev/null" as input { val alias = input; }; }' 'scoped stream handle cannot be copied, moved, or closed manually'
reject 'import io; func main() { val outcome = stream read "/dev/null" as input { return; }; }' 'early exit from a stream scope requires a result[..., io.IoError] return type'
reject 'import io; func f() -> int { val outcome = stream read "/dev/null" as input { return 1; }; return 0; } func main() {}' 'early exit from a stream scope requires a result[..., io.IoError] return type'
reject 'import io; func main() { for true { val outcome = stream read "/dev/null" as input { break; }; } }' 'break cannot exit a scoped stream block'
reject 'import io; func main() { for true { val outcome = stream read "/dev/null" as input { continue; }; } }' 'continue cannot exit a scoped stream block'
reject 'import io; func main() { val input = io.open_read("/dev/null"); io.stream_close(input); io.stream_close(input); }' "use of moved stream handle 'input'"
reject 'import io; func main() { val input = io.open_read("/dev/null"); io.stream_close(input); io.stream_read_line(input); }' "use of moved stream handle 'input'"
reject 'import io; func main() { val input = io.open_read("/dev/null"); val alias = input; io.stream_read_line(input); }' "use of moved stream handle 'input'"
reject 'import io; func main() { val outcome = stream read "/dev/null" as scoped { val copy = scoped; }; }' 'scoped stream handle cannot be copied, moved, or closed manually'
reject 'import io; func main() { val outcome = stream read "/dev/null" as input { }; val leaked = input; }' "undefined binding 'input'"
reject 'import io; func main() { val wrapped: option[io.Stream] = none(); }' 'stream handle cannot be a tagged payload'
reject 'import io; func wrap() -> result[io.Stream, io.IoError] { ok(io.open_read("/dev/null")); } func main() {}' 'stream handle cannot be a tagged payload'
reject 'import io; struct Holder { file: io.Stream } func main() {}' 'field cannot be a stream handle'
reject 'import io; func main() { val files = [io.open_read("/dev/null")]; }' 'array element cannot be a scoped value'
reject 'import io; func main() { val result = io.stream_read_line(1); }' 'type mismatch: expected Stream, got int'
reject 'import io; func main() { io.stream_close(1); }' 'type mismatch: expected Stream, got int'
reject 'import io; func main() { stream update "/dev/null" as input { }; }' 'expected stream mode read, write, or append'
reject 'import io; func main() { stream read "/dev/null" { }; }' "expected 'as' in stream scope"
reject 'import io; func main() { val outcome = stream read 1 as input { }; }' 'type mismatch: expected string, got int'
reject 'func main() { stream_read_line(); }' "undefined function 'stream_read_line'"
reject 'import io; func main() { io.open_result("/dev/null"); }' "unknown export 'open_result'"
reject 'import io; func main() { stream write "/dev/full" as output { io.stream_write(output, "x"); }; }' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'
reject 'import io; func run() -> result[int, io.IoError] { stream read "/dev/null" as input { return ok(1); }; ok(0); } func main() {}' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'
reject 'import io; func main() { for true { stream read "/dev/null" as input { }; } }' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'
reject 'import io; func main() { match io.read_file_result("/dev/null") { ok(contents) { stream read "/dev/null" as input { }; } err(error) { } } }' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'
reject 'import io; func main() { if true { stream read "/dev/null" as input { }; } }' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'
reject 'import io; func main() { val _ = stream read "/dev/null" as input { }; }' 'scoped stream result cannot be discarded; match it, bind it, or propagate with ?'

cat > "$work/legacy-double.hlo" <<'HLO'
import io;
@uses filesystem
func main() {
    val file = io.file_open_read("/dev/null");
    io.file_close(file);
    io.file_close(file);
}
HLO
"$compiler" build "$work/legacy-double.hlo" -o "$work/legacy-double"
status=0
"$work/legacy-double" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && grep -F 'invalid or closed file stream' "$work/err" > /dev/null
cat > "$work/legacy-use.hlo" <<'HLO'
import io;
@uses filesystem
func main() {
    val file = io.file_open_read("/dev/null");
    io.file_close(file);
    io.file_read_line(file);
}
HLO
"$compiler" build "$work/legacy-use.hlo" -o "$work/legacy-use"
status=0
"$work/legacy-use" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && grep -F 'invalid or closed file stream' "$work/err" > /dev/null

# The documented runnable example uses the same scoped copy path.
"$compiler" build "$root/doc/examples/io/scoped_streams.hlo" -o "$work/example"
printf 'alpha\nbeta\n' > "$work/example-input"
"$work/example" "$work/example-input" "$work/example-output" > "$work/out" 2> "$work/err"
printf 'Copied 2 lines.\n' > "$work/expected"
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
printf 'alpha\nbeta\n' > "$work/expected"
cmp "$work/expected" "$work/example-output"
status=0
"$work/example" "$work/missing-input" "$work/example-output" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ]
grep -F 'copy failed: open (not_found)' "$work/err" > /dev/null
status=0
"$work/example" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 2 ] && [ ! -s "$work/out" ]
grep -F 'Usage: scoped-streams INPUT OUTPUT' "$work/err" > /dev/null

printf 'PASS: scoped streams, typed handles, cleanup exits, failures, diagnostics\n'
