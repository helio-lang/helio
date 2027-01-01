# `process.run`

Use `import process;` and the qualified call. See the
[process library](../concepts/process-library.md),
[`process.ProcessStatus`](../types/process-status.md), and
[`process.ProcessError`](../types/process-error.md).

`process.run(program: string, arguments: view[string]) -> result[process.ProcessStatus, process.ProcessError]`

Launches `program` synchronously with the exact strings in `arguments`, waits
for the direct child to terminate, and returns its status or a recoverable
launch failure. It requires the `process` effect.

## Inputs and streams

`program` must be non-empty and must not contain a NUL byte. If it contains
`/`, it is executed directly. Otherwise the runtime searches the inherited
`PATH` value in order (`:` separates entries, an empty entry means the current
directory, and an unset `PATH` searches `/bin:/usr/bin`). The search invokes
the program directly and never falls back to a shell for an unrecognized
executable format. No shell parses the command line: there is no quoting, word
splitting, variable expansion, globbing, alias, or shell-builtin handling.

Each element of `arguments` is one argument byte string and must not contain a
NUL byte. Empty strings and strings containing spaces are preserved. The child
receives `argv[0]` equal to `program`. Pass a `view[string]` created from an
owned array with `array.slice`; the array and view remain usable after the
call. Invalid argument counts or types are compile-time errors.

The child inherits the caller's standard input, standard output, standard
error, environment, and working directory unchanged. The runtime flushes the
parent's C standard streams before launching so buffered output keeps its
order. PR1 provides no stdin injection, output capture, redirection,
environment override, working-directory option, timeout, signal forwarding, or
cancellation.

## Result and cleanup

On success, the result is `ok(status)` with:

- `status.exit_code`: the normal exit status (`0..255`), or `128 + signal` when
  the child was terminated by a signal.
- `status.signal`: `0` for a normal exit, otherwise the terminating signal
  number.

`run` blocks until the direct child terminates, retries `waitpid` on
interruption, and reaps it before returning. If `fork` succeeds but the child
cannot execute the program, the child reports its host error to the parent
through a close-on-exec pipe and exits with `_exit(127)` without running Helio
cleanup; the parent still waits for and reaps that child before returning
`err(error)`. Input validation and `fork` failures create no child. The call
exposes no child handle, does not wait for grandchildren, and has no
background mode. A child that runs for a long time blocks the caller.

Failures return `err(process.ProcessError)` with `operation`, `kind`, `message`,
and `code`. `message` is human-readable diagnostic text, not a stable format;
`code` is the numeric host error (`errno` on POSIX) or `0` for input
validation. Allocation failure remains a runtime trap. Error strings follow the
same automatic result-text storage rules as other fallible native results.

| Operation | Cause |
| --- | --- |
| `"program"` | Empty `program` or an embedded NUL in `program`. |
| `"arguments"` | Embedded NUL or an unencodable argument count. |
| `"spawn"` | Pipe/fork setup failure or failure to read the child's launch-status channel. |
| `"exec"` | The child could not execute the resolved program. A launched child that exits with status `127` is still `ok`. |
| `"wait"` | The parent could not reap or classify the child status. |

Stable `kind` values are `invalid_input`, `not_found`, `permission_denied`,
`not_executable`, `is_directory`, `busy`, `too_many_open_files`,
`resource_limit`, and `io`. Use `kind` for program logic; the exact category
for some host errno values can vary by platform, so combine values only when
the platform difference matters.

## Example

Build or run this program, which invokes `/bin/sh` explicitly with a small
script and exact arguments. The child prints `child: <two words>` and exits
`7`.

```helio
import array;
import io;
import process;

@uses console, process
func main() {
    var arguments = array.alloc(4, "");
    arguments[0] = "-c";
    arguments[1] = "printf 'child: <%s>|<>\\n' \"\$1\"; exit 7";
    arguments[2] = "sh";
    arguments[3] = "two words";
    match process.run("/bin/sh", array.slice(arguments)) {
        ok(status) { io.println("status: ${status.exit_code}"); }
        err(error) { io.println("failed: ${error.operation}/${error.kind}"); }
    }
}
```

Requires the `process` effect in the calling function; declare it with
[`@uses`](../keywords/uses.md). See
[function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/process_run.hlo)
