# `io.is_directory`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.is_directory(path: string) -> result[bool, io.IoError]`

Reports whether `path` names a directory after following symbolic links. A
missing path, a broken symbolic link, or a path whose parent is not a directory
returns `ok(false)`. Other host query failures return `err(io.IoError)` with
operation `"stat"`; a NUL path returns `operation: "path"`,
`kind: "invalid_path"`.

Use [`io.exists`](exists.md) to test any entry,
[`io.is_file`](is-file.md) to test regular files, and
[`io.metadata`](metadata.md) for size, permissions, and timestamps. Requires
the `filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    match io.is_directory("/tmp") {
        ok(found) { io.println("tmp is directory: $found"); }
        err(error) { io.println(error.kind); }
    }
    match io.is_directory("/dev/null") {
        ok(found) { io.println("devnull is directory: $found"); }
        err(error) { io.println(error.kind); }
    }
    match io.is_directory("/definitely/missing/helio.txt") {
        ok(found) { io.println("missing is directory: $found"); }
        err(error) { io.println(error.kind); }
    }
}
```
