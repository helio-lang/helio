# `process.ProcessError`

`process.ProcessError` is the public value struct returned in the failure
payload of [`process.run`](../builtins/process-run.md). Import `process` to
name the type in signatures and bindings.

```helio
pub struct ProcessError {
    operation: string;
    kind: string;
    message: string;
    code: int;
}
```

It is an ordinary copyable value struct matching the diagnostic shape of
`io.IoError`. The fields are:

| Field | Meaning |
| --- | --- |
| `operation` | Failing stage: `"program"`, `"arguments"`, `"spawn"`, `"exec"`, or `"wait"`. |
| `kind` | Stable category for programmable decisions: `invalid_input`, `not_found`, `permission_denied`, `not_executable`, `is_directory`, `busy`, `too_many_open_files`, `resource_limit`, or `io`. |
| `message` | Human-readable explanation, including the host system message when available. Do not parse it for logic. |
| `code` | Numeric host error (`errno` on POSIX) when a host operation failed, or `0` for input validation failures. |

`program` and `arguments` failures come from pre-launch validation. `spawn`
describes pipe/fork setup failures, `exec` describes a child that could not
execute the resolved program, and `wait` describes failure to reap or classify
the child status. A child that executes and exits with status `127` is a
successful launch, not an `exec` failure. Error strings follow automatic
result-text storage rules; allocation failure still traps.

## Example

```helio
import array;
import io;
import process;

@uses console, process
func main() {
    val empty = array.alloc(0, "");
    match process.run("", array.slice(empty)) {
        ok(status) { io.println("unexpected status ${status.exit_code}"); }
        err(error) {
            io.println("${error.operation}/${error.kind}, code ${error.code}");
        }
    }
}
```

This prints `program/invalid_input, code 0`. See
[`process.run`](../builtins/process-run.md) and the
[process library](../concepts/process-library.md).
