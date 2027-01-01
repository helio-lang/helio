# `io.exists`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.exists(path: string) -> result[bool, io.IoError]`

Reports whether `path` names an existing filesystem entry, following symbolic
links. A missing path, a broken symbolic link, or a path whose parent is not a
directory returns `ok(false)`. Other host query failures return
`err(io.IoError)` with operation `"stat"`; a NUL path returns
`operation: "path"`, `kind: "invalid_path"`.

`ok(true)` includes files, directories, and other filesystem entries; use
[`io.is_file`](is-file.md), [`io.is_directory`](is-directory.md), or
[`io.metadata`](metadata.md) to distinguish them. The query is a check at one moment and does not reserve the
path against later changes. Requires the `filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    match io.exists("/dev/null") {
        ok(found) { io.println("devnull: $found"); }
        err(error) { io.println(error.kind); }
    }
    match io.exists("/definitely/missing/helio.txt") {
        ok(found) { io.println("missing: $found"); }
        err(error) { io.println(error.kind); }
    }
    match io.exists("bad\0path") {
        ok(found) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```
