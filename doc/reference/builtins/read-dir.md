# `io.read_dir`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.read_dir(path: string, memory: arena) -> result[owned[string], io.IoError]`

Lists the entries directly inside the directory named by `path`. On success it
returns `ok(entries)` where `entries` is a move-only `owned[string]` array
containing raw entry names sorted in ascending unsigned byte order. The names
are not joined to `path`. The special entries `.` and `..` are omitted;
symbolic links are listed by their names without being followed or recursed.

The array, its backing storage, every copied name, and any error strings are
allocated in `memory`. The result's provenance is tied to that arena, so the
result may be returned from a function only through an explicit
`in memory` result lifetime. Moving the `owned[string]` handle follows the
ordinary move rules; rebinding it to a `var` allows `array.push` and other
owned-array operations in the same arena. Text read from the array follows
ordinary element-copy rules. Allocation failure traps; expected failures
return `err(io.IoError)` with operation `"path"` (`invalid_path`), `"open"`
(for example `not_found`, `not_directory`, `permission_denied`), `"read_dir"`,
or `"close"`.

Unlike streaming file calls, `read_dir` returns one snapshot array rather than
a handle that must be closed. A missing path or a path naming a regular file is
an error, not an empty listing. Requires the `filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val root = "/tmp/helio-reference-read-dir";
    match io.remove_file(root + "/a.txt") { ok(_) {} err(_) {} }
    match io.remove_file(root + "/b.txt") { ok(_) {} err(_) {} }
    match io.create_dir_all(root) { ok(_) {} err(_) {} }
    io.write_file(root + "/b.txt", "b");
    io.write_file(root + "/a.txt", "a");
    arena listing {
        match io.read_dir(root, listing) {
            ok(entries) {
                io.println("entries: ${entries.len}");
                for name in entries { io.println(name); }
            }
            err(error) { io.println("${error.operation}/${error.kind}"); }
        }
    }
    io.remove_file(root + "/a.txt");
    io.remove_file(root + "/b.txt");
    io.remove_dir(root);
}
```
