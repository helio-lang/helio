# `io.rename`

Use `import io;` and the qualified call. See the
[I/O library](../concepts/io-library.md), [`io.IoError`](../types/io-error.md),
and the [filesystem operations](../../examples/io/filesystem_operations.hlo).

`io.rename(from: string, to: string) -> result[bool, io.IoError]`

Renames or moves the filesystem entry at `from` to `to` and returns
`ok(true)`. Both paths must be on the same filesystem. Host rename semantics
apply: an existing file destination is replaced where the operating system
permits it, directories move without recursion, and replacing a nonempty
directory can fail with `not_empty`. Missing sources report operation
`"rename"` with `kind: "not_found"`; non-directory intermediate components
report `not_directory`; NUL in either path reports operation `"path"` with
`invalid_path`. A move across filesystems reports `cross_device`. Other
failures use the documented [`io.IoError` kinds](../types/io-error.md), with
`io` for unmapped errors and `code` carrying the host error number when
available.

The operation does not copy entries and does not clean up a partially failed
move. Requires the `filesystem` effect.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val from = "/tmp/helio-reference-rename-from";
    val to = "/tmp/helio-reference-rename-to";
    match io.remove_file(from) { ok(_) {} err(_) {} }
    io.write_file(from, "content");
    match io.rename(from, to) {
        ok(moved) { io.println("renamed: $moved"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.read_file_result(to) {
        ok(text) { io.println("content: $text"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.remove_file(to);
}
```
