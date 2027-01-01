# `process.ProcessStatus`

`process.ProcessStatus` is the public value struct returned in the success
payload of [`process.run`](../builtins/process-run.md). Import `process` to
name the type in signatures and bindings.

```helio
pub struct ProcessStatus {
    exit_code: int;
    signal: int;
}
```

It is an ordinary copyable value struct describing one completed direct child.
The fields are:

| Field | Meaning |
| --- | --- |
| `exit_code` | Normal exit status (`0..255`) when the child exited normally, or `128 + signal` when the child was terminated by a signal. |
| `signal` | `0` when the child exited normally, otherwise the terminating signal number. |

`process.run` waits for the child before producing the value. The struct does
not represent a running process and cannot be polled, killed, or waited on
again. The `128 + signal` convention matches the status a POSIX shell reports
and is distinct from a normal exit using the same number because `signal` is
nonzero only for signal termination.

## Example

```helio
import array;
import io;
import process;

@uses console, process
func main() {
    var arguments = array.alloc(2, "");
    arguments[0] = "-c";
    arguments[1] = "exit 7";
    match process.run("/bin/sh", array.slice(arguments)) {
        ok(status) {
            io.println("${status.exit_code} ${status.signal}");
        }
        err(error) {
            io.println("${error.operation}/${error.kind}");
        }
    }
}
```

This prints `7 0`. See [`process.run`](../builtins/process-run.md) and the
[process library](../concepts/process-library.md).
