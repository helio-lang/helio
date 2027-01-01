# `io.metadata`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.FileMetadata`](../types/file-metadata.md),
[`io.IoError`](../types/io-error.md), and the
[file metadata example](../../examples/io/file_metadata.hlo).

`io.metadata(path: string) -> result[io.FileMetadata, io.IoError]`

Reports filesystem metadata for `path` as `ok(info)` or a typed failure as
`err(error)`. The query follows symbolic links, so a link reports its target's
type, size, permissions, and timestamps. A missing path, a broken link, or a
non-directory intermediate component returns `err(io.IoError)` with operation
`"stat"` and a mapped kind such as `"not_found"`, `"not_directory"`, or
`"symlink_loop"`; unlike [`io.exists`](exists.md), missing paths are errors
rather than `ok(false)`. A NUL path returns operation `"path"` with
`kind: "invalid_path"` and `code: 0`.

The returned value is an ordinary copyable struct with these fields:

| Field | Meaning |
| --- | --- |
| `size` | Size in bytes as reported by the host. Directory sizes are host-dependent. |
| `permissions` | Low POSIX permission mode bits (`07777`), including setuid, setgid, and sticky bits where the host exposes them. |
| `is_file` | `true` when the entry is a regular file. |
| `is_directory` | `true` when the entry is a directory. Other entry types set both booleans to `false`. |
| `modified_time_ms` | Last modification time in milliseconds since the Unix epoch. |
| `accessed_time_ms` | Last access time in milliseconds since the Unix epoch. |
| `changed_time_ms` | Last metadata-change time in milliseconds since the Unix epoch. |

The query is a snapshot and does not reserve the path against later changes.
Error strings use the same automatic text storage as other copyable text
fields in results. Allocation failure remains a runtime trap. Requires the
`filesystem` effect in the calling function; declare it with
[`@uses`](../keywords/uses.md). See
[function effect contracts](../concepts/effect-contracts.md).

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val path = "/tmp/helio-reference-metadata";
    match io.remove_file(path) { ok(_) {} err(_) {} }
    io.write_file(path, "abc");
    match io.metadata(path) {
        ok(info) {
            io.println("${info.size} ${info.is_file} ${info.is_directory}");
            io.println(info.modified_time_ms > 0);
        }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.metadata(path + "-missing") {
        ok(info) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.remove_file(path);
}
```

This prints `3 true false`, `true`, and `stat/not_found`.

[Complete example](../../examples/io/file_metadata.hlo)
