# `io.FileMetadata`

`io.FileMetadata` is the public value struct returned in the success payload
of [`io.metadata`](../builtins/metadata.md). Import `io` to name the type in
signatures and bindings.

```helio
pub struct FileMetadata {
    size: int;
    permissions: int;
    is_file: bool;
    is_directory: bool;
    modified_time_ms: int;
    accessed_time_ms: int;
    changed_time_ms: int;
}
```

It is an ordinary copyable value struct: bindings copy the values and no
field owns memory. All fields are read-only observations of a single metadata
snapshot and do not update as the filesystem changes. The fields are:

| Field | Type | Meaning |
| --- | --- | --- |
| `size` | `int` | Size in bytes as reported by the host. Directory sizes are host-dependent. |
| `permissions` | `int` | Low POSIX permission mode bits (`07777`), including setuid, setgid, and sticky bits where available. |
| `is_file` | `bool` | Whether the followed entry is a regular file. |
| `is_directory` | `bool` | Whether the followed entry is a directory. Both booleans are `false` for other entry types such as devices, pipes, and sockets. |
| `modified_time_ms` | `int` | Last modification time in milliseconds since the Unix epoch. |
| `accessed_time_ms` | `int` | Last access time in milliseconds since the Unix epoch. |
| `changed_time_ms` | `int` | Last metadata-change time in milliseconds since the Unix epoch. |

`io.metadata(path)` follows symbolic links and reports the target's fields.
Timestamps are raw host values rounded to whole milliseconds and may be
negative before 1970; converting them to calendar dates or durations belongs
to future time-library work. Permission interpretation (owner/group/other) and
ownership identifiers are platform-specific and are not decoded here. The
type has no constructor restrictions beyond ordinary struct rules; values
returned by `io.metadata` are the only ones produced by the standard library.
See [`io.IoError`](io-error.md) for failure details and
[`io.metadata`](../builtins/metadata.md) for the query contract.

## Example

```helio
import io;

func describe(info: io.FileMetadata) -> string {
    if info.is_file { return "file"; }
    if info.is_directory { return "directory"; }
    "other";
}

@uses console, filesystem
func main() {
    val path = "/tmp/helio-reference-file-metadata";
    match io.remove_file(path) { ok(_) {} err(_) {} }
    io.write_file(path, "abc");
    match io.metadata(path) {
        ok(info) {
            io.println(describe(info));
            io.println(info.size);
            io.println(info.modified_time_ms > 0);
        }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.remove_file(path);
}
```

This prints `file`, `3`, and `true`. Use ordinary field access for the
complete values, as shown in the
[file metadata example](../../examples/io/file_metadata.hlo).
