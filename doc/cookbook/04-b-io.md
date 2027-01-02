# 04B · I/O and text parsing

Use the tagged outcomes from [Chapter 04A](04-a-recoverable-errors.md) to
read input and handle expected failures.

Helio programs start in `func main()` or `func main() -> int`. A normal void
main returns process status 0. An integer main result, or `process.exit_code(n)`, is
reduced modulo 256.

## Import the I/O library

Write `import io;` before your declarations, then call `io.println`,
`io.read_file`, or another function through the `io.` prefix. The library
works from any source directory. Console input, output, and file operations
share this namespace; path manipulation stays in `path`. Process functions
`process.arg_count`, `process.arg_at`, `process.exit_code`, `process.env`, and
`process.run` belong to a separate `process` library; add `import process;`
when using them.

Unqualified I/O calls are rejected. Import the library and use the `io.` prefix.
These operations have compile-time effects, so callers declare `@uses console`
for printing and `@uses filesystem` for files; [Chapter 04C](04-c-effect-contracts.md)
explains the annotations.
The original file and stream calls trap on I/O failures; the additive
`io.read_file_result` and `io.write_file_result` calls return tagged results
with an `io.IoError` payload. See the
[I/O library reference](../reference/concepts/io-library.md).

## Print and receive command-line arguments

`io.print(value)` writes no newline; `io.println(value)` adds one. `io.eprint` and
`io.eprintln` provide the same formatting on stderr. All four accept an `int`,
`float`, `bool`, or `string`. `io.read_line()` returns `some(line)` for each stdin
line and `none` at the end of input (EOF). `process.arg_count()` excludes the executable name and
`process.arg_at(i)` returns a zero-based argument; invalid indices trap.
`helio run` supplies no program arguments, so build an executable when you
need them. The [printing](../examples/io/printing_to_stdout.hlo) and
[arguments](../examples/io/command_line_arguments.hlo) examples demonstrate
both forms.

### Standard output and standard error

Think of a terminal program as having three streams: input (`stdin`), ordinary
output (`stdout`), and diagnostics (`stderr`). The last two may appear in the
same terminal, but they are independent: a shell can redirect them to different
files. Use `io.print` when you want to keep writing on the same line and `io.println`
when you want to finish it.

```helio
import io;

@uses console
func main() {
    io.print("Count: ");
    io.println(3);
    io.println("Done");
}
```

```text
Count: 3
Done
```

### Read input one line at a time

The result of `io.read_line()` is an `option[string]`. Use `match` to distinguish
an actual line (including an empty one) from the end of input. This example
echoes each line to stdout and sends a message separately to stderr. Save the
following complete program as `echo.hlo` or use the equivalent
[standard streams example](../examples/io/standard_streams.hlo).

```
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
```

You can type into it interactively, ending input with Ctrl-D on a POSIX
terminal, or supply a known input from the shell. The pipe below sends two
lines to the program; stdout and stderr are displayed separately using
temporary files.

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    printf 'hello\nworld\n' | ./helio run doc/examples/io/standard_streams.hlo \
        > "$work/stdout" 2> "$work/stderr"
    cat "$work/stdout"
    cat "$work/stderr"
)
```

```text
hello
world
stderr: hello
stderr: world
```

The shell uses `>` for stdout and `2>` for stderr. `io.read_line` removes the line
ending newline, so `io.println` adds it back. An empty input line is still
`some("")`; `none` means clean end of input. Read failure is a runtime trap,
not clean EOF.

### Pass arguments and return process status

Add `import process;` before your declarations. `process.arg_count()` returns
the number of arguments after the executable name; `process.arg_at(i)` reads
one by its zero-based index. `process.exit_code(n)` terminates immediately
with the status reduced modulo 256. These functions describe the running
program, while `io` handles its input and output.

Unqualified process calls are rejected; use the `process.` prefix after importing the library.
See the [process library reference](../reference/concepts/process-library.md).

Command-line arguments arrive as strings, even if they look like numbers.
The following source is the core of the [arguments example](../examples/io/command_line_arguments.hlo).

```helio
import process;

import io;

@uses console, process
func main() {
    val count = process.arg_count();
    io.println("arguments: $count");
    for i in 0..count {
        io.println("$i: [${process.arg_at(i)}]");
    }
}
```

```text
arguments: 0
```

The recipe runs without arguments. Now build the executable and pass two
arguments, one containing a space and one empty. Quotes are interpreted by the
shell; the quotes themselves are not passed to Helio.

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ./helio build doc/examples/io/command_line_arguments.hlo -o "$work/args"
    "$work/args" "Helio world" ""
)
```

```text
arguments: 2
0: [Helio world]
1: []
```

An exit status is a small number reported to the calling shell, separate from
stdout. Conventionally `0` means success; nonzero values mean some other
outcome. Try the [process exit status example](../examples/io/process_exit_status.hlo):

```sh
./helio run doc/examples/io/process_exit_status.hlo; printf 'status: %s\n' "$?"
```

```text
Returning status 3 from main.
status: 3
```

Returning an integer from `main` finishes normally; `process.exit_code(n)` exits
immediately. Validate argument counts before indexing; for example, a program
requiring exactly one argument can print usage to stderr and return a nonzero
status if `process.arg_count() != 1`.

### Run a child process

Sometimes a program should run another executable instead of reimplementing
its work. `process.run(program, arguments)` launches one child synchronously,
passes an exact list of argument strings, waits for the child to finish,
reaps it, and reports either a status or a recoverable launch failure. It
requires `import process;` and the `process` effect.

Arguments are a read-only `view[string]`, not an owned array. Make an owned
string array with `array.alloc`, fill it with `var` bindings, and pass
`array.slice(arguments)`. The view borrows the array, so the owner and view
remain usable after the call; the child receives one argv entry per element,
preserving spaces and empty strings. `program` is either a path containing `/`
or a name searched in `PATH`. `process.run` never invokes a shell: quotes,
`$variables`, wildcards, and `;` are ordinary characters unless you explicitly
launch a shell such as `/bin/sh`.

The child inherits your standard input, standard output, standard error,
environment, and working directory. Use `process.env(name)` when the parent
needs to read an environment value itself. There is no output capture, stdin piping,
redirection, timeout, cancellation, or background mode yet. The call blocks
until the child exits or is terminated by a signal. A normal exit fills
`status.exit_code` with `0..255` and `status.signal` with `0`; a signal
termination fills `status.signal` with the signal number and `status.exit_code`
with `128 + signal`. If the program cannot be launched, the result is
`err(error)` with `error.operation` (`"program"`, `"arguments"`, `"spawn"`,
`"exec"`, or `"wait"`), a stable `error.kind` such as `"not_found"`,
`"permission_denied"`, `"not_executable"`, or `"invalid_input"`, a readable
`error.message`, and the host error number in `error.code` (or `0` when Helio
rejected the input). The two process structs are `process.ProcessStatus` and
`process.ProcessError`; match them like any other `result`.

The next program explicitly runs `/bin/sh` to run a tiny script with one
space-containing argument, prints the child status, and then reports a missing
executable without ending the parent. The shell is used here only because a
small POSIX script avoids needing a second compiled program.

```helio
import array;
import io;
import process;

@uses console, process
func main() {
    var arguments = array.alloc(4, "");
    arguments[0] = "-c";
    arguments[1] = "printf 'child: <%s>\\n' \"\$1\"; exit 7";
    arguments[2] = "sh";
    arguments[3] = "two words";
    match process.run("/bin/sh", array.slice(arguments)) {
        ok(status) {
            io.println("status: ${status.exit_code} ${status.signal}");
        }
        err(error) {
            io.println("failed: ${error.operation}/${error.kind}");
        }
    }
    val empty = array.alloc(0, "");
    match process.run("/definitely/missing/helio-program", array.slice(empty)) {
        ok(status) { io.println("unexpected"); }
        err(error) { io.println("missing: ${error.operation}/${error.kind}"); }
    }
    io.println("parent continues");
}
```

```text
child: <two words>
status: 7 0
missing: exec/not_found
parent continues
```

The shell script receives `"two words"` as one argument because array elements
are passed directly. The missing executable returns `err` instead of trapping,
and the parent continues to its final print. If the child could not start at
all, for example because of a bad path, `process.run` still waits for and reaps
that child before returning the error. The complete
[process execution example](../examples/io/process_run.hlo) covers both
outcomes.

Practice: change the script to exit with status `0`, then replace `exit 7` with
`kill -TERM $$` and predict `exit_code` and `signal`. Try passing an empty
argument and a second argument containing `$HOME; echo changed` and check that
the child sees the literal text rather than a shell expansion.

## Read environment variables

Operating systems pass small pieces of configuration to programs in the
environment: named string values inherited from the shell. `process.env(name)`
returns an `option[string]`. It returns `some(value)` when the variable exists,
including `some("")` when it is explicitly set to an empty value. It returns
`none` when the variable is unset or the name is invalid. A valid environment
name is non-empty and cannot contain `=` or an embedded NUL byte. Invalid names
return `none` instead of trapping, so check the result with `match` just as you
do for `io.read_line()` and `text.parse_int()`.

Environment lookup requires `import process;`, the `process` effect, and the
`process.` prefix. The returned string is an independent runtime-managed copy,
not a view into the host environment. It follows the same automatic storage
rules as other native text results: a local use can live in function or loop
storage, a retained value can use process storage, and returning it can copy
into the caller's result storage. There is no environment mutation or complete
environment listing yet.

```helio
import io;
import process;

@uses console, process
func main() {
    match process.env("HELIO_BOOK_ENV_DEMO") {
        some(value) { io.println("value: $value"); }
        none { io.println("value: none"); }
    }
    match process.env("") {
        some(_) { io.println("empty name: unexpected"); }
        none { io.println("empty name: none"); }
    }
}
```

```text
value: none
empty name: none
```

The shell controls the environment before a program starts. Build the
[environment example](../examples/io/process_env.hlo), then run it once with a
space-containing value and once with an explicitly empty value. The unset form
is the output above; the example also demonstrates the invalid `=` name.

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ./helio build doc/examples/io/process_env.hlo -o "$work/process-env"
    HELIO_EXAMPLE_GREETING='hello world' "$work/process-env"
    HELIO_EXAMPLE_GREETING='' "$work/process-env"
)
```

```text
greeting=<hello world> len=11
empty-name=none
equals-name=none
greeting=<> len=0
empty-name=none
equals-name=none
```

Notice that both `some` cases print a greeting line while `none` never does:
an empty environment value is present and has length `0`. The standalone
recipe uses a distinct variable name from the example so its output stays
deterministic when unset. See the
[`process.env` reference](../reference/builtins/process-env.md) for the exact
name rules and storage contract.

Practice: change the variable name in the example to one set in your shell,
predict whether `process.env` returns `some` or `none`, then test an unset
name, an empty value, and a name containing `=`. Remember that the `process`
effect is required even though the lookup looks harmless.

## Read and write an entire file

### Assemble a path before opening a file

The bundled path module helps combine a directory and a filename without
manually deciding whether to insert `/`. It also lets a program display the
last part of a path. These functions inspect text only; they do not create a
directory or check whether a file exists.

```helio
import io;

import path;

@uses console
func main() {
    val report = path.join("reports/2026", "summary.txt");
    io.println(report);
    io.println(path.parent(report));
    io.println(path.filename(report));
    io.println(path.stem(report));
    io.println(path.extension(report));
    io.println(path.is_absolute(report));
}
```

```text
reports/2026/summary.txt
reports/2026
summary.txt
summary
.txt
false
```

Run the [complete path example](../examples/io/path_parts.hlo) from the
repository root with `./helio run doc/examples/io/path_parts.hlo`.
`import path;` works from any source directory. `join` combines the directory and child;
an absolute child becomes the result instead. `parent` gives the directory,
`filename` gives the last component, `stem` removes its final extension, and
`extension` returns that final suffix including the dot. `is_absolute`
checks whether the path starts with `/`; the report above is relative. A
leading dot in `.profile` is part of the name, not an extension. See the
[path library reference](../reference/concepts/path-library.md)
for roots, empty paths, and trailing separators.

Practice: change the child to `"/tmp/report.csv"` and predict the result.
Then print its parent and stem. The [edge example](../examples/io/path_edges.hlo)
checks these cases without touching the filesystem.

`io.read_file(path)` returns a byte string. `io.write_file(path, text)` creates or
truncates the target and writes every byte, including embedded NUL bytes.
Path errors, allocation failures, and I/O failures trap and exit with status
1. Relative paths use the native process working directory.

Run [copy_whole_file.hlo](../examples/io/copy_whole_file.hlo) from a temporary
directory; it shows argument validation and binary-safe copying.

An entire-file read is simple when the contents are small enough to keep in
memory. The following program shows the three steps: validate two paths,
read the input bytes, and write them to the destination.

```
import process;

import io;

@uses console, filesystem, process
func main() {
    if process.arg_count() != 2 {
        io.println("Usage: copy-whole-file INPUT OUTPUT");
        return;
    }
    val contents = io.read_file(process.arg_at(0));
    io.write_file(process.arg_at(1), contents);
    io.println("File copied.");
}
```

Run this exact example safely on disposable files. `cmp` confirms that even
the embedded zero byte is preserved.

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    printf 'hello\000Helio\n' > "$work/input"
    ./helio build doc/examples/io/copy_whole_file.hlo -o "$work/copy"
    "$work/copy" "$work/input" "$work/output"
    cmp "$work/input" "$work/output"
    printf 'Bytes are identical.\n'
)
```

```text
File copied.
Bytes are identical.
```

`io.write_file` replaces the destination contents, so do not experiment with a
path containing data you wish to keep. Missing files and other I/O failures
trap in the two calls above. The next section shows how to recover from them;
the section after that adds queries and directory operations.

### Handle file errors without trapping

When a missing or unusable file is an expected possibility, call
`io.read_file_result(path)` or `io.write_file_result(path, text)` instead. Both
return a `result` whose error payload is the public `io.IoError` struct:
`operation` names the failing stage, `kind` is a stable category for program
logic, `message` is human-readable text that may vary by platform, and `code`
is the numeric host system error (`errno` on POSIX) when a host call failed or
`0` when no host code applies (for example a NUL path). Keep using `kind` for
portable decisions; `code` is extra diagnostic detail. Reading returns
`ok(contents)` with the file bytes; writing returns `ok(count)` with the number
of bytes written.

Whole-file operations report a NUL or overlong path, open, seek, size, read,
write, flush, and close failures as errors. A write that reports a positive
short count uses `kind == "partial_write"` and may leave a prefix in the
destination; a failed write does not remove that partial file. Allocation
failure still traps. The original `io.read_file` and `io.write_file` keep
trapping, and streaming handles still require explicit close and trap on errors.

`io.IoError` is a value struct, so it can be matched, bound, and passed to a
helper. Because both are text-containing results, their bytes follow the same
[automatic text storage](../reference/concepts/string-interpolation.md#automatic-text-storage)
rules as other returned strings, including when you propagate them with `?`
from a function returning `result[string, io.IoError]`.

The next program needs no scratch file: on POSIX systems `/dev/null` accepts
writes and reads as empty. It shows both successes, a missing path, and an
invalid NUL path. The platform-dependent system message is omitted so the
output stays predictable.

```helio
import io;

@uses console, filesystem
func main() {
    match io.read_file_result("/dev/null") {
        ok(contents) { io.println("empty: ${contents.len}"); }
        err(error) { io.println("read error: ${error.kind}"); }
    }
    match io.write_file_result("/dev/null", "discard") {
        ok(count) { io.println("wrote: $count"); }
        err(error) { io.println("write error: ${error.kind}"); }
    }
    match io.read_file_result("/definitely/missing/helio.txt") {
        ok(contents) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.write_file_result("bad\0path", "x") {
        ok(count) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

```text
empty: 0
wrote: 7
open/not_found
path/invalid_path
```

Try calling `io.read_file_result` on a directory and check that it returns an
error instead of ending the process. The complete
[recoverable whole-file example](../examples/io/recoverable_whole_file.hlo)
combines the two result calls into a copy program and reports missing inputs
with exit status 1.

### Inspect paths and manage directories

The `path` library works on text only. When a program needs to ask the host
about a real path or change a directory, use the `io` functions below. Each
one requires the `filesystem` effect, because checking or changing the
filesystem is an external effect just like reading a file.

- `io.exists(path)` returns `result[bool, io.IoError]`: `ok(true)` for any
  existing entry, `ok(false)` for a missing path, and `err(error)` when the
  host cannot answer (for example a NUL path).
- `io.is_file(path)` and `io.is_directory(path)` distinguish a regular file
  and a directory. Missing paths also return `ok(false)`, not an error.
- `io.create_dir(path)` creates one directory and fails with
  `already_exists` if `path` is present. `io.create_dir_all(path)` creates
  missing parents and succeeds when the directory already exists; it fails
  with `not_directory` if an existing component is a file.
- `io.rename(from, to)` moves or renames one entry. `io.remove_file(path)`
  deletes a file, and `io.remove_dir(path)` deletes one empty directory.
  A nonempty directory returns the stable kind `not_empty`, so remove its
  entries first. These functions return `result[bool, io.IoError]` with
  `ok(true)` on success.
- `io.read_dir(path, memory)` returns `result[owned[string], io.IoError]`.
  The array contains raw entry names (not joined to `path`), excludes `.` and
  `..`, and is sorted by byte value for predictable output. The array and its
  copied strings live in the explicit `memory` arena, so the result follows
  the same move and lifetime rules as other `owned[string]` values. A regular
  file path produces an error with kind `not_directory`.

Errors use the same `io.IoError` fields you already saw: `operation` names the
failed stage (`"stat"`, `"open"`, `"create_dir"`, `"remove_file"`,
`"remove_dir"`, `"rename"`, or `"path"`), `kind` is a stable category such as
`"not_found"`, `"already_exists"`, `"not_empty"`, `"not_directory"`,
`"symlink_loop"`, or `"cross_device"`, `message` is for people, and `code`
holds the host error number when one is available. `io.IoError` documents the
full list. Always clean up temporary paths, and avoid experimenting with paths
whose contents you want to keep.

This recipe creates a directory under `/tmp`, writes two files, lists the
entries in sorted order, renames one file, and removes everything it made:

```helio
import io;

@uses console, filesystem
func main() {
    val root = "/tmp/helio-book-filesystem";
    match io.remove_file(root + "/a.txt") { ok(_) {} err(_) {} }
    match io.remove_file(root + "/b.txt") { ok(_) {} err(_) {} }
    match io.remove_file(root + "/c.txt") { ok(_) {} err(_) {} }
    match io.remove_dir(root) { ok(_) {} err(_) {} }

    match io.create_dir_all(root) {
        ok(created) { io.println("created: $created"); }
        err(error) { io.println("create failed: ${error.operation}/${error.kind}"); }
    }
    match io.write_file_result(root + "/a.txt", "alpha") {
        ok(_) {}
        err(error) { io.println("write failed: ${error.operation}/${error.kind}"); }
    }
    match io.write_file_result(root + "/b.txt", "beta") {
        ok(_) {}
        err(error) { io.println("write failed: ${error.operation}/${error.kind}"); }
    }
    arena listing {
        match io.read_dir(root, listing) {
            ok(entries) {
                io.println("entries: ${entries.len}");
                for name in entries { io.println(name); }
            }
            err(error) { io.println("list failed: ${error.operation}/${error.kind}"); }
        }
    }
    match io.rename(root + "/a.txt", root + "/c.txt") {
        ok(renamed) { io.println("renamed: $renamed"); }
        err(error) { io.println("rename failed: ${error.operation}/${error.kind}"); }
    }
    match io.remove_file(root + "/c.txt") { ok(_) {} err(_) {} }
    match io.remove_file(root + "/b.txt") { ok(_) {} err(_) {} }
    match io.remove_dir(root) {
        ok(cleaned) { io.println("cleaned: $cleaned"); }
        err(error) { io.println("cleanup failed: ${error.operation}/${error.kind}"); }
    }
}
```

```text
created: true
entries: 2
a.txt
b.txt
renamed: true
cleaned: true
```

The `arena listing` block supplies storage for the returned names. Because the
match succeeds inside that block, all printed names remain valid until the
block ends. If you need to return a listing from your own helper, give the
helper an `in memory` result lifetime and return the `io.read_dir` result
directly or after `?`; values from an inner arena cannot escape it.

Common mistakes are forgetting `io.create_dir_all` before writing a file in a
new directory, trying `io.remove_dir` while files remain (handle the
`not_empty` kind or remove entries first), and using `io.read_file` on a
directory instead of checking with `io.is_directory`. The complete
[filesystem operations example](../examples/io/filesystem_operations.hlo)
demonstrates all of these operations and their error kinds.

### Inspect file metadata and richer errors

`io.metadata(path)` answers questions about one existing entry in a single
call. It returns `result[io.FileMetadata, io.IoError]` and follows symbolic
links, so a link reports its target. The `FileMetadata` value has `size` in
bytes, `permissions` as low POSIX mode bits (`07777`), boolean `is_file` and
`is_directory` flags (both false for devices, pipes, and other entry types),
and `modified_time_ms`, `accessed_time_ms`, and `changed_time_ms` timestamps
in milliseconds since the Unix epoch. These are raw snapshot values; checking
them again later can give different results because the filesystem may change.

Unlike `io.exists`, a missing path is an error here: `io.metadata` returns
`err(io.IoError)` with operation `"stat"` and kind `"not_found"`, and a NUL
path returns `"path"`/`"invalid_path"`. The error also carries `code`, the
host error number when a system call failed and `0` for a path-validation
failure. Use `code` only as diagnostic detail; `kind` remains the portable
category. The same fields are available on whole-file, directory, and stream
errors.

This recipe writes a small file, inspects it and its directory, reports a
missing path and an invalid NUL path, and cleans up. Save and run it as a
standalone program; it uses a fixed `/tmp` path and removes it before and
afterward:

```helio
import io;

@uses console, filesystem
func main() {
    val root = "/tmp/helio-book-metadata";
    match io.remove_file(root + "/note.txt") { ok(_) {} err(_) {} }
    match io.remove_dir(root) { ok(_) {} err(_) {} }
    match io.create_dir_all(root) {
        ok(_) {}
        err(error) { io.println("create: ${error.operation}/${error.kind}"); }
    }
    match io.write_file_result(root + "/note.txt", "hello") {
        ok(_) {}
        err(error) { io.println("write: ${error.operation}/${error.kind}"); }
    }
    match io.metadata(root + "/note.txt") {
        ok(info) {
            io.println("size: ${info.size}");
            io.println("file: ${info.is_file} directory: ${info.is_directory}");
            io.println("permissions known: ${info.permissions >= 0}");
            io.println("modified known: ${info.modified_time_ms > 0}");
        }
        err(error) { io.println("metadata: ${error.operation}/${error.kind}"); }
    }
    match io.metadata(root + "/missing.txt") {
        ok(_) { io.println("unexpected"); }
        err(error) {
            io.println("missing: ${error.operation}/${error.kind}");
            io.println("missing has code: ${error.code != 0}");
        }
    }
    match io.metadata("bad\0path") {
        ok(_) { io.println("unexpected"); }
        err(error) {
            io.println("invalid: ${error.operation}/${error.kind}");
            io.println("invalid code is zero: ${error.code == 0}");
        }
    }
    match io.remove_file(root + "/note.txt") { ok(_) {} err(_) {} }
    match io.remove_dir(root) {
        ok(cleaned) { io.println("cleaned: $cleaned"); }
        err(error) { io.println("cleanup: ${error.operation}/${error.kind}"); }
    }
}
```

```text
size: 5
file: true directory: false
permissions known: true
modified known: true
missing: stat/not_found
missing has code: true
invalid: path/invalid_path
invalid code is zero: true
cleaned: true
```

The `permissions` value depends on the host and umask, so the recipe checks
that it is nonnegative instead of printing a platform-specific number. The
`code` field is nonzero for an operating-system failure such as `ENOENT`, but
a NUL path is rejected before the host call, so its `code` is `0`. The
complete [file metadata example](../examples/io/file_metadata.hlo) also prints
the exact mode bits on POSIX and checks the `symlink_loop` kind.

## Stream a file incrementally

`io.file_open_read(path)` returns a reader identifier. `io.file_open_write(path)`
creates or truncates an output file, and `io.file_open_append(path)` appends to an
existing file or creates it. Call `io.file_read_line(reader)` until it returns
`none`, use `io.file_write(writer, text)` for byte strings, and finish each handle
with `io.file_close(handle)`. Lines remove `\n` only; embedded NUL bytes and a
final unterminated line are preserved. A handle used after close, opened in the
wrong direction, or encountering an I/O failure traps.

Run [streaming_files.hlo](../examples/io/streaming_files.hlo) from a temporary
directory to copy a text-like stream without reading the full file into memory.

### Process lines and append output

A stream identifier represents an open file. Keep track of it until you close
it; it is not the file's contents. Open once, read a line, process it, repeat
until end-of-file, and close. The existing streaming recipe does exactly that:

```
import process;

import io;

@uses console, filesystem, process
func main() {
    if process.arg_count() != 2 {
        io.eprintln("Usage: streaming-files INPUT OUTPUT");
        process.exit_code(2);
    }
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
}
```

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    printf 'first\nsecond' > "$work/input"
    ./helio build doc/examples/io/streaming_files.hlo -o "$work/copy"
    "$work/copy" "$work/input" "$work/output"
    cat "$work/output"
)
```

```text
first
second
```

The final input line did not have a newline; the copy adds one because the
program explicitly writes `"\n"` after every line. Unlike the whole-file
example, this is not necessarily an exact binary copy. Streaming avoids
reading the entire file at once. Here each line is used only during its
iteration, so Helio releases the line storage before reading the next
line. A single very long line can still require a large allocation.

To append instead of replacing a file, open it with `io.file_open_append`, write
the new bytes, and close it. Save this independent program as `append.hlo`
and build it to pass a destination argument:

```
import process;

import io;

@uses filesystem, process
func main() {
    if process.arg_count() != 1 { process.exit_code(2); }
    val file = io.file_open_append(process.arg_at(0));
    io.file_write(file, "new entry\n");
    io.file_close(file);
}
```

For example, if the file initially holds `old entry` followed by a newline,
it will hold both lines afterward. The stream routines do not automatically
append newline characters; they write exactly the bytes you give them. For
all modes and failures, consult the [file builtins](../reference/builtins/README.md).

### Validate a stream of records

Suppose a file contains one nonnegative whole number per line. A record is
one line of input. The [record reader](../examples/io/record_reader.hlo)
reads one line at a time, parses it, and counts valid records. It reports
each bad line with its line number and returns status 1 if any record was
invalid. Status 2 means the input path was missing.

Inside the loop, `some(line)` means a line was read, even if it is empty.
`text.parse_int` returns `none` for malformed or out-of-range text. A negative
number parses successfully, so the program checks that rule separately.
At end of file, the loop stops and the program closes the stream before
returning. A file that cannot be opened, read, or closed causes a runtime
trap. This API does not return a recoverable I/O result.

Run the following from the repository root. The temporary directory keeps
the sample files separate from your own data. The shell captures the failing
status so that the demonstration can continue.

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ./helio build doc/examples/io/record_reader.hlo -o "$work/reader"
    printf '12\n0\n' > "$work/good"
    "$work/reader" "$work/good"
    printf '12\noops\n-2\n' > "$work/bad"
    status=0
    "$work/reader" "$work/bad" || status=$?
    printf 'status: %s\n' "$status"
)
```

The first run prints `valid records: 2` to stdout. The second prints
`line 2: invalid integer` and `line 3: negative number` to stderr.
The shell prints `status: 1` afterward. Try adding an empty line to the
input and predict its diagnostic before running again.

### Use scoped streams with guaranteed cleanup

The older `io.file_*` calls use integer identifiers and trap on failures. New
programs can use a `stream` scope instead. It opens a file in `read`, `write`,
or `append` mode, binds an immutable typed `io.Stream` handle for the block,
and performs exactly one close attempt when the block finishes or exits early.
The handle cannot be copied, moved, returned, stored in collections or tagged
results, or closed by hand.

The scope itself is a `result[bool, io.IoError]` expression. An open failure
skips the body, path and open failures are reported as errors, and a normal
finish closes the file once and returns `ok(true)`. Inside the block,
`io.stream_read_line(input)` returns `result[option[string], io.IoError]` and
`io.stream_write(output, text)` returns `result[int, io.IoError]`. Using `?`
on those results returns an error from the enclosing function, so that
function must return a compatible `result[..., io.IoError]`; the compiler still
closes every active scope exactly once before returning.

Close failures never disappear. If closing fails after a successful body, the
scope returns the close error. If the body is already returning an error, the
close error wins but keeps the body failure summary in `message`. The result
must be bound, matched, or propagated with `?`; writing the scope as a bare
statement is rejected at compile time, even if the body always returns early,
because a failed open skips the body and still returns an error. Loops inside
the block may use `break` and `continue` normally, but jumping out of the
stream block itself is rejected at compile time. Arenas release memory only
and never close files.

The next recipe counts lines in `/dev/null` to keep the output deterministic.
It shows the typical loop, `?` propagation, and the scope's trailing `?`.

```helio
import io;

@uses filesystem
func count_lines(path: string) -> result[int, io.IoError] {
    var count = 0;
    stream read path as input {
        for true {
            match io.stream_read_line(input)? {
                some(line) { count += 1; }
                none { break; }
            }
        }
    }?;
    ok(count);
}

@uses console, filesystem
func main() {
    match count_lines("/dev/null") {
        ok(count) { io.println("lines: $count"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

```text
lines: 0
```

When a read error should be handled inside the loop, one nested `match` covers
all three outcomes of `result[option[string], io.IoError]` without nesting a
second match inside the `ok` arm:

```helio
import io;

@uses filesystem
func count_lines(path: string) -> result[int, io.IoError] {
    var count = 0;
    stream read path as input {
        for true {
            match io.stream_read_line(input) {
                ok(some(line)) { count += 1; }
                ok(none) { break; }
                err(error) { return err(error); }
            }
        }
    }?;
    ok(count);
}

@uses console, filesystem
func main() {
    match count_lines("/dev/null") {
        ok(count) { io.println("lines: $count"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

```text
lines: 0
```

Returning a read error still closes the stream scope before the function
returns, with the existing close-error precedence. No new `defer` statement is
involved. When every read error should just propagate unchanged, the previous
recipe's `match io.stream_read_line(input)?` with `some` and `none` arms is
shorter. See [nested match patterns](../reference/keywords/match.md#evaluation-and-coverage)
for the complete pattern coverage rules.

This recipe returns early from inside the scope and also shows a missing input:
the early `return` still closes the handle, while the failed open returns the
scope's error and skips the body.

```helio
import io;

@uses filesystem
func first_line(path: string) -> result[string, io.IoError] {
    stream read path as input {
        match io.stream_read_line(input)? {
            some(line) { return ok(line); }
            none { return ok(""); }
        }
    }?;
    ok("");
}

@uses console, filesystem
func main() {
    match first_line("/dev/null") {
        ok(line) { io.println("empty ${line.len}"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match first_line("/definitely/missing/helio-input.txt") {
        ok(line) { io.println("unexpected"); }
        err(error) { io.println("missing ${error.operation}/${error.kind}"); }
    }
}
```

```text
empty 0
missing open/not_found
```

For advanced control you can open and close an explicit `io.Stream` yourself.
The open helpers trap on failure, the read and write helpers return results
that borrow the handle, and `io.stream_close` consumes it. Closing the handle
moves it, so using it again or closing it twice is a compile-time error.

```helio
import io;

@uses console, filesystem
func main() {
    val output = io.open_write("/dev/null");
    match io.stream_write(output, "discard") {
        ok(count) { io.println("wrote $count"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.stream_close(output) {
        ok(closed) { io.println("closed $closed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

```text
wrote 7
closed true
```

The complete streaming copy is in
[scoped_streams.hlo](../examples/io/scoped_streams.hlo). It combines the scoped
read and write blocks, reports errors with `io.IoError`, and closes both files
on every exit. The legacy integer stream functions remain available in the
[file builtins](../reference/builtins/README.md), but the typed API avoids raw
identifiers and guarantees cleanup. For exact rules see the
[`stream` keyword](../reference/keywords/stream.md),
[`io.Stream`](../reference/types/io-stream.md), and the
[I/O library](../reference/concepts/io-library.md).

## Inspect and parse text

### Parse whole numbers

**Predict the result.** `text.parse_int("12")` produces `some(12)`.
`text.parse_int("12x")` produces `none` because the whole string must be a
number. A minus sign is allowed, so `text.parse_int("-2")` produces `some(-2)`.
An application can then reject negative values if its rules require it.

Use [`text.parse_int`](../reference/builtins/parse-int.md) when you have text
such as a ticket count. It reads the entire string as a decimal integer.
A leading `+` or `-` is allowed. Spaces, fractions, trailing units and values
outside the signed 64-bit range produce `none`.

The result has type `option[int]`. Match it first. Inside `some(count)`
you can use `count` in arithmetic. Then check the rules of your application.
A negative number parses successfully even if you cannot sell negative tickets.
For a string binding named `text`, `text.parse_int` and `text.parse_int()`
are receiver calls and need no library import. The library form
`text.parse_int(value)` takes an argument and requires `import text;`.
Both forms return the same `option[int]`.

```helio
import text;
import io;

@uses console
func tickets(text: string) {
    match text.parse_int() {
        some(count) {
            if count < 0 { io.println("negative count"); }
            else { io.println("tickets: $count"); }
        }
        none { io.println("enter a whole number"); }
    }
}

@uses console
func main() {
    tickets("+03");
    tickets("0");
    tickets("-1");
    tickets("3px");
}
```

```text
tickets: 3
tickets: 0
negative count
enter a whole number
```

Zero is a valid count. Using it as a fallback for every failure would hide
a typing mistake. Try `" 3"` and `"3.0"` to see why the whole string matters.

### Parse measurements

Use [`text.parse_float`](../reference/builtins/parse-float.md) for fractional
values or scientific notation. A length of `"1.25e2"` metres is 125 metres
because the exponent scales 1.25 by 100. Keep the unit out of the input.
`text.parse_float` and `text.parse_float()` are equivalent to
`text.parse_float(text)`. In every form, match the result before using the number.

```helio
import text;
import io;

@uses console
func centimetres(text: string) {
    match text.parse_float {
        some(metres) { io.println(metres * 100.0); }
        none { io.println("invalid length"); }
    }
}

@uses console
func main() {
    centimetres("2.5");
    centimetres("1.25e2");
    centimetres("2.5m");
}
```

```text
250
12500
invalid length
```

The multiplier is `100.0` because both operands must be floats.
Whitespace, overflow, underflow and non-finite inputs also yield `none`.
Use [numeric conversion](01-basics-and-ergonomics.md#convert-between-integers-and-floats)
when you already have a number.

### Read a count from the terminal

Save this program as `tickets.hlo`. The outer match checks whether a line
arrived. The inner match in `tickets` checks what that line means. An empty
line reaches the parser, while the end of input stops the loop.

```
import text;
import io;

@uses console
func tickets(text: string) {
    match text.parse_int(text) {
        some(n) {
            if n < 0 { io.println("negative count"); }
            else { io.println("tickets: $n"); }
        }
        none { io.println("enter a whole number"); }
    }
}

@uses console
func main() {
    for true {
        match io.read_line() {
            some(line) { tickets(line); }
            none { break; }
        }
    }
}
```

```sh
printf '2\n\n-1\n0\n' | ./helio run tickets.hlo
```

```text
tickets: 2
enter a whole number
negative count
tickets: 0
```

### Inspect bytes and slice text

For byte-level text inspection, `text.byte(text, index)` returns `option[int]`
and `text.slice(text, start, end)` returns `option[string]`. Unlike array
indexing, these operations return `none` when their bounds are invalid.
See [text inspection and parsing](../examples/basics/text_inspection_and_parsing.hlo)
and the [tagged types reference](../reference/types/tagged-types.md).

Look up one byte and extract
a half-open substring. A byte lookup returns
its numeric byte value, not a one-character string. The slice includes its
start and excludes its end.

```helio
import text;
import io;

@uses console
func main() {
    val word = "Helio";
    io.println(word.len);
    match text.byte(word, 0) {
        some(byte) { io.println(byte); }
        none { io.println("no byte"); }
    }
    match text.slice(word, 1, 4) {
        some(part) { io.println(part); }
        none { io.println("invalid slice"); }
    }
    match text.slice(word, 1, 9) {
        some(part) { io.println(part); }
        none { io.println("invalid slice"); }
    }
}
```

```text
5
72
eli
invalid slice
```

Helio strings hold bytes, including embedded NUL bytes. `text.len` counts
bytes, not necessarily human-visible characters. A slice can split a Unicode
encoding; there is no higher-level Unicode character operation here.

#### Call text receivers with explicit arguments

The same read-only operations have receiver forms with explicit arguments:
`value.byte(index)` and `value.slice(start, end)`. The expression before the
dot is the source string, so `word.byte(i)` means `text.byte(word, i)`.
These receiver calls need explicit parentheses and do not require
`import text;`. They return the same `option` values as the qualified library
calls.

The receiver expression is evaluated once, before its explicit arguments are
evaluated left to right. In the next program, `label()` prints
`evaluating receiver` once for the `slice` call, not once for each bound. A
`val` string can be a receiver because these operations only read it.

```helio
import io;

@uses console
func label() -> string {
    io.println("evaluating receiver");
    "Helio";
}

@uses console
func main() {
    val text = "A\0BC";
    io.println(text.len);
    match text.byte(1) {
        some(byte) { io.println(byte); }
        none { io.println("no byte"); }
    }
    match text.byte(4) {
        some(byte) { io.println(byte); }
        none { io.println("no byte"); }
    }
    match text.slice(2, 4) {
        some(part) { io.println(part); }
        none { io.println("invalid slice"); }
    }
    match text.slice(4, 2) {
        some(part) { io.println(part); }
        none { io.println("invalid slice"); }
    }
    match label().slice(0, 1) {
        some(part) { io.println(part); }
        none { io.println("invalid slice"); }
    }
}
```

```text
4
0
no byte
BC
invalid slice
evaluating receiver
H
```

A local binding named `text` is still an ordinary string receiver, as shown
above; one explicit argument to `text.byte(...)` or two to `text.slice(...)`
selects the receiver form, while the two-argument `text.byte(value, index)` and
three-argument `text.slice(value, start, end)` forms still select the library
functions. A local binding named `array` works similarly for string slicing:
`array.slice(0, 2)` slices that string; without such a binding,
`array.slice(source)` and `array.slice(source, start, end)` are array-library
calls. The slice borrows its source, so normal text-storage rules keep the
source alive when a slice is retained or returned. Invalid bounds are runtime
`none` values, while a wrong argument count, wrong argument type, or
non-string receiver is a compile error reported before C compilation. Writing
`value.byte` or `value.slice` without parentheses is ordinary field access,
not a call; for a string it is rejected as an unknown field. Qualified
`text.byte` and `text.slice` remain available after `import text;`.
Explicit-argument collection receiver forms such as `values.push(item)` and
user-defined extensions are not implemented yet.

See [byte access](../reference/builtins/text-byte.md),
[slicing](../reference/builtins/text-slice.md), and the
[receiver rules](../reference/concepts/functions-and-calls.md#receiver-calls).

#### Call zero-argument receivers

When a built-in operation takes only its receiver, parentheses are optional.
`value.parse_int` and `value.parse_int()` do the same thing, as do
`items.capacity` and `items.capacity()`, or `bytes.len` and `bytes.len()`.
The receiver expression is evaluated once. Omitting parentheses does not
create a function value; it invokes the operation immediately.

The built-in forms cover string parsing, array capacity and pop, buffer length,
capacity, string snapshot, clear and pop, and the single-argument conversions
and math operations such as `.to_int`, `.to_float`, `.abs`, `.isqrt`, and
`.sqrt`. These receiver operations do not need `import math;` or `import text;`.
The qualified functions remain available and require their module imports.
String and array `.len` stays the length field; on a byte buffer `.len` invokes
the `buffer.len` operation. Ordinary struct fields take precedence when
parentheses are omitted: a field named `capacity` is read as a field by
`record.capacity`.

The receiver `.pop` mutates its array, so it requires a `var` binding just like
`array.pop`. Buffer operations borrow the handle, so a `val` buffer can
still change its bytes. This program combines parsing, arrays, buffers, and
math without importing `math`:

```helio
import array;
import buffer;
import io;

@uses console
func main() {
    match "42".parse_int {
        some(count) { io.println(count); }
        none { io.println(-1); }
    }
    var items = array.alloc(1, 8);
    io.println(items.capacity);
    io.println(items.pop);
    val bytes = buffer.new();
    buffer.append(bytes, "Hi");
    io.println(bytes.len);
    io.println(bytes.string);
    io.println(7.to_float / 2.0);
    io.println((-9).abs);
    io.println(9.isqrt);
    io.println(2.3.ceil);
}
```

```text
42
1
8
2
Hi
3.5
9
3
3
```

`items.capacity` is `1` because `array.alloc(1, 8)` reserved one slot, and
`.pop` removes the `8`. `items.len` is now `0`, while the allocated capacity
stays `1`. The buffer starts empty,
grows when `"Hi"` is appended, and reports two bytes; `.string` copies them so
the result remains valid after later buffer changes. Integer conversions and
math select their checked behavior from the receiver type, so `7.to_float` is a
float conversion and `(-9).abs` uses integer absolute value. Passing an
explicit argument to a zero-argument receiver, or using one on the wrong
receiver type, is a compile-time diagnostic before C compilation. User-defined
extensions, explicit-argument collection receivers, chaining, and consuming
receivers remain planned; use the qualified library functions for those today.

See the [receiver rules](../reference/concepts/functions-and-calls.md#receiver-calls)
and the [zero-argument receiver example](../examples/basics/zero_argument_receivers.hlo).

## Practice

- Read measurements until the end of input. Print centimetres for valid lines and count invalid lines separately.
- Build the arguments program and try zero, one, and several arguments.
- Adapt the streaming program to count lines, then close the file before
  printing the count.
- Rewrite the record reader with a `stream` scope and typed stream calls so a
  missing file returns `err(io.IoError)` instead of trapping. Try returning
  early inside the scope and confirm that the file still closes.
- Use receiver calls to print each byte value in `"Helio"` and extract its first
  and last bytes with `slice`.
- Write a helper returning `result[string, io.IoError]` that reads a path with
  `io.read_file_result`, propagate it with `?`, and print the operation and
  kind when the path is missing or names a directory.
- Write a helper that takes an arena and returns `result[owned[string], io.IoError]`
  using `io.read_dir` and `?`, then print its sorted entries from `main`.
- Create nested directories with `io.create_dir_all`, write a file in the
  deepest one, move it with `io.rename`, and remove everything again. Print a
  stable error kind when `io.remove_dir` is called before the directory is
  empty.
