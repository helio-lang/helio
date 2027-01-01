# `io.remove_file`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.remove_file(path: string) -> result[bool, io.IoError]`

Removes the file or symbolic link at `path` and returns `ok(true)`. The path is
not followed if it is a symbolic link. Directories are not removed: a path
naming a directory reports `err(io.IoError)` with operation `"remove_file"` and
`kind: "is_directory"` where the host exposes that distinct error, or another
mapped category such as `permission_denied` if the host rejects unlinking
directories that way. Missing paths report `not_found`; a non-directory parent
component reports `not_directory`; a NUL path reports operation `"path"` with
`invalid_path`.

Use [`io.remove_dir`](remove-dir.md) for empty directories. Open streams
referencing the removed path keep their existing host behavior. Requires the
`filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val path = "/tmp/helio-reference-remove-file";
    io.write_file(path, "temporary");
    match io.remove_file(path) {
        ok(removed) { io.println("removed: $removed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.remove_file(path) {
        ok(removed) { io.println("unexpected"); }
        err(error) { io.println("again: ${error.operation}/${error.kind}"); }
    }
}
```
