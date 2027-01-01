# `io.create_dir_all`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.create_dir_all(path: string) -> result[bool, io.IoError]`

Creates `path` and every missing parent directory, returning `ok(true)`. An
existing directory at `path` is success. Existing directory components are
reused; if an existing component or `path` itself is not a directory, the
result is `err(io.IoError)` with operation `"create_dir"` and
`kind: "not_directory"`. Other failures report `not_found` for an empty path,
`permission_denied`, `read_only`, `no_space`, `invalid_path` for NUL or
overlong paths, and `io` for other host errors as described by
[`io.IoError`](../types/io-error.md).

Trailing `/` separators are accepted. This operation creates directories only;
it never creates or trims files inside them. Requires the `filesystem`
effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val root = "/tmp/helio-reference-create-dir-all";
    match io.remove_dir(root + "/nested/leaf") { ok(_) {} err(_) {} }
    match io.remove_dir(root + "/nested") { ok(_) {} err(_) {} }
    match io.remove_dir(root) { ok(_) {} err(_) {} }
    match io.create_dir_all(root + "/nested/leaf") {
        ok(created) { io.println("created: $created"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.remove_dir(root + "/nested/leaf") { ok(_) {} err(_) {} }
    match io.remove_dir(root + "/nested") { ok(_) {} err(_) {} }
    match io.remove_dir(root) {
        ok(removed) { io.println("removed: $removed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```
