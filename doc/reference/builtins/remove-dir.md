# `io.remove_dir`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.remove_dir(path: string) -> result[bool, io.IoError]`

Removes one empty directory at `path` and returns `ok(true)`. A directory that
still contains entries, including the entries reported by
[`io.read_dir`](read-dir.md), returns `err(io.IoError)` with operation
`"remove_dir"` and `kind: "not_empty"`; remove its entries first. A missing
path reports `not_found`, a non-directory target reports `not_directory`, and
a NUL path reports operation `"path"` with `invalid_path`. Other host failures
use the documented [`io.IoError` kinds](../types/io-error.md).

This operation is not recursive. It removes only the final directory and does
not follow symbolic links as directories. Requires the `filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val root = "/tmp/helio-reference-remove-dir";
    match io.create_dir_all(root) { ok(_) {} err(_) {} }
    io.write_file(root + "/entry.txt", "x");
    match io.remove_dir(root) {
        ok(removed) { io.println("unexpected"); }
        err(error) { io.println("nonempty: ${error.operation}/${error.kind}"); }
    }
    io.remove_file(root + "/entry.txt");
    match io.remove_dir(root) {
        ok(removed) { io.println("removed: $removed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```
