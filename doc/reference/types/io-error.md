# `io.IoError`

`io.IoError` is the public error struct returned by
[`io.read_file_result`](../builtins/read-file-result.md),
[`io.write_file_result`](../builtins/write-file-result.md), the typed stream
operations [`io.stream_read_line`](../builtins/stream-read-line.md),
[`io.stream_write`](../builtins/stream-write.md),
[`io.stream_close`](../builtins/stream-close.md), and the
[`stream`](../keywords/stream.md) scope. Import `io` to name the type in
signatures and bindings.

```helio
pub struct IoError {
    operation: string;
    kind: string;
    message: string;
}
```

The error describes a failed whole-file or streaming operation. It is an
ordinary copyable value struct, so it can be matched, stored, passed, and
returned inside `result`. The fields are:

| Field | Meaning |
| --- | --- |
| `operation` | The stage that failed: `"path"`, `"open"`, `"seek"`, `"size"`, `"read"`, `"write"`, or `"close"`. Scoped stream open failures use `"path"` or `"open"`; stream reads, writes, and closes use `"read"`, `"write"`, and `"close"`. |
| `kind` | A stable category for program logic. |
| `message` | A human-readable explanation, including the system message when available. Do not parse it for logic. |

`kind` takes one of these documented values:

| Kind | Typical cause |
| --- | --- |
| `"invalid_path"` | The path contains a NUL byte or is too long for the host. |
| `"not_found"` | Opening a missing path or a path below a missing directory. |
| `"permission_denied"` | The process may not access the path. |
| `"is_directory"` | The path names a directory, whether read as a whole file (`"read"`) or opened for writing (`"open"`). |
| `"read_only"` | Writing to a read-only filesystem. |
| `"no_space"` | Writing or flushing ran out of storage. |
| `"partial_write"` | The write reported a positive short count; the destination may contain a prefix. |
| `"io"` | Another seek, size, read, write, flush, or close failure, or an unexpected short read. |

Mapping from operating-system errors is conservative: recognized errors use
the categories above and every other error uses `"io"`. The `message` text can
vary by platform and locale.

## Lifetimes and traps

The result's success bytes and error strings use the same automatic text,
iteration, caller, or process storage as other copyable text results. They
remain valid as long as the `result` value is used according to those rules.
A result containing `io.IoError` can propagate with `?` when the enclosing
function returns a compatible `result`.

Whole-file operations report path, open, seek, size, read, write, flush, and
close failures as `err(io.IoError)`. When an earlier stage fails, the runtime
still tries to close the file but reports the first failure. Typed stream
operations report read, write, and close failures in the same struct; wrong
direction, invalid handles, allocation failure, and internal runtime invariant
violations still trap.

A scoped [`stream`](../keywords/stream.md) closes exactly once. If close fails,
its error takes precedence whether the body completed normally or exited with
an error: on an early `return` or `?`, the close error replaces the returned
result, and when the body was already returning `err(io.IoError)`, the close
error's `operation` and `kind` are kept and the body failure summary is appended
to `message` as `; body: operation/kind: message`. Nested close failures keep
the first close error and append later ones to `message`. The checker rejects
discarding a scoped stream result before C generation, so a close error cannot
be lost by ignoring the scope expression. The older
[`io.read_file`](../builtins/read-file.md) and
[`io.write_file`](../builtins/write-file.md) operations and legacy integer
`io.file_*` streams keep their trapping contracts.

## Example

This prints `missing: open/not_found` and `bad path: path/invalid_path`. The
missing-path message is intentionally not printed because it depends on the
host.

```helio
import io;

func describe(error: io.IoError) -> string {
    "${error.operation}/${error.kind}";
}

@uses console, filesystem
func main() {
    match io.read_file_result("/definitely/missing/helio.txt") {
        ok(contents) { io.println("unexpected"); }
        err(error) { io.println("missing: ${describe(error)}"); }
    }
    match io.read_file_result("bad\0path") {
        ok(contents) { io.println("unexpected"); }
        err(error) { io.println("bad path: ${describe(error)}"); }
    }
}
```
