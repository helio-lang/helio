# `io.IoError`

`io.IoError` is the public error struct returned by
[`io.read_file_result`](../builtins/read-file-result.md),
[`io.write_file_result`](../builtins/write-file-result.md),
[`io.exists`](../builtins/exists.md), [`io.is_file`](../builtins/is-file.md),
[`io.is_directory`](../builtins/is-directory.md),
[`io.metadata`](../builtins/metadata.md),
[`io.read_dir`](../builtins/read-dir.md),
[`io.create_dir`](../builtins/create-dir.md),
[`io.create_dir_all`](../builtins/create-dir-all.md),
[`io.remove_file`](../builtins/remove-file.md),
[`io.remove_dir`](../builtins/remove-dir.md), [`io.rename`](../builtins/rename.md),
the typed stream operations [`io.stream_read_line`](../builtins/stream-read-line.md),
[`io.stream_write`](../builtins/stream-write.md),
[`io.stream_close`](../builtins/stream-close.md), and the
[`stream`](../keywords/stream.md) scope. Import `io` to name the type in
signatures and bindings.

```helio
pub struct IoError {
    operation: string;
    kind: string;
    message: string;
    code: int;
}
```

The error describes a failed whole-file, metadata, directory, or streaming
operation. It is an ordinary copyable value struct, so it can be matched,
stored, passed, and returned inside `result`. The fields are:

| Field | Meaning |
| --- | --- |
| `operation` | The stage that failed: `"path"`, `"open"`, `"seek"`, `"size"`, `"read"`, `"write"`, `"close"`, `"stat"`, `"read_dir"`, `"create_dir"`, `"remove_file"`, `"remove_dir"`, or `"rename"`. Scoped stream open failures use `"path"` or `"open"`; stream reads, writes, and closes use `"read"`, `"write"`, and `"close"`. Queries and metadata use `"stat"`; directory listing failures use `"open"`, `"read_dir"`, or `"close"`. |
| `kind` | A stable category for program logic. |
| `message` | A human-readable explanation, including the system message when available. Do not parse it for logic. |
| `code` | The numeric host system error code (`errno` on POSIX) when a host operation failed, or `0` when no host error code applies (for example a NUL path, a runtime-detected type mismatch, or a short write with no error number). Use `kind` for portable logic; `code` is host-specific diagnostic detail. |

`kind` takes one of these documented values:

| Kind | Typical cause |
| --- | --- |
| `"invalid_path"` | The path contains a NUL byte or is too long for the host. |
| `"not_found"` | Opening, querying, or changing a missing path or a path below a missing directory. |
| `"permission_denied"` | The process may not access the path. |
| `"is_directory"` | The path names a directory, whether read as a whole file (`"read"`), opened for writing (`"open"`), or removed with `remove_file` where the host exposes that error. |
| `"not_directory"` | A path or directory component names a regular file or other non-directory where a directory is required. |
| `"already_exists"` | `create_dir` found an existing entry at the target path. |
| `"not_empty"` | `remove_dir` found entries inside the directory, or `rename` could not replace a nonempty directory. |
| `"read_only"` | Writing to a read-only filesystem. |
| `"no_space"` | Writing or flushing ran out of storage. |
| `"cross_device"` | `rename` could not move an entry across filesystems or devices. |
| `"symlink_loop"` | Resolving a path encountered a symbolic-link loop. |
| `"invalid_input"` | The host rejected a malformed request or path argument with an invalid-input error. |
| `"busy"` | A file or directory was busy, locked, or in use by another operation. |
| `"too_many_open_files"` | The process or host reached its open-file limit. |
| `"file_too_large"` | The file would exceed the host's maximum size. |
| `"partial_write"` | The write reported a positive short count; the destination may contain a prefix. |
| `"io"` | Another seek, size, read, write, flush, close, query, metadata, directory, or rename failure, or an unexpected short read. |

Mapping from operating-system errors is conservative: recognized errors use
the categories above and every other error uses `"io"`. The `message` text can
vary by platform and locale.

`IoError` does not carry the failing path itself; retain the path alongside
the error when reporting it. For `rename`, `operation` is always `"rename"`
and `code` is the host code for the failed rename call rather than a separate
source or destination errno.

Query results use `ok(false)` rather than an error for missing paths and
non-directory intermediate components. `io.metadata` instead returns
`err(io.IoError)` with `operation: "stat"` for a missing path or unresolved
link target; successful metadata queries carry no text fields. Directory
mutation results return `ok(true)` on success, with the failure reported in
`err(io.IoError)`. `io.read_dir` stores its result and error strings in the
supplied explicit arena.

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
error's `operation`, `kind`, and `code` are kept and the body failure summary is
appended to `message` as `; body: operation/kind: message`. Nested close
failures keep the first close error and append later ones to `message`. The checker rejects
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
