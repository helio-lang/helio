# `io.create_dir`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.create_dir(path: string) -> result[bool, io.IoError]`

Creates one directory at `path` and returns `ok(true)` on success. The parent
directory must already exist. An existing path, including an existing
directory, returns `err(io.IoError)` with operation `"create_dir"` and
`kind: "already_exists"`. A missing parent returns `not_found`; a non-directory
parent component returns `not_directory`; a NUL path returns operation `"path"`
with `invalid_path`. Other host failures use the documented
[`io.IoError` kinds](../types/io-error.md).

Permissions follow the host process umask. Use
[`io.create_dir_all`](create-dir-all.md) to create missing parents, and
[`io.remove_dir`](remove-dir.md) to remove an empty directory. Requires the
`filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val path = "/tmp/helio-reference-create-dir";
    match io.remove_dir(path) { ok(_) {} err(_) {} }
    match io.create_dir(path) {
        ok(created) { io.println("created: $created"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.remove_dir(path) {
        ok(removed) { io.println("removed: $removed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```
