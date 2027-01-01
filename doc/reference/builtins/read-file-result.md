# `io.read_file_result`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and the
[`io.IoError`](../types/io-error.md) contract.

`io.read_file_result(path: string) -> result[string, io.IoError]`

Reads a whole binary file and returns its bytes as `ok(contents)` or a typed
I/O failure as `err(error)`. Success preserves embedded NUL bytes. Relative
paths use the process working directory.

This is the recoverable counterpart to [`io.read_file`](read-file.md), which
continues to trap on the same failures. The result reports a NUL path as
`operation: "path"`, `kind: "invalid_path"`; missing paths as `"open"` /
`"not_found"`; directories as `"read"` / `"is_directory"` on every host
filesystem; and seek, size, read, and close failures with their own operation
and documented kind. Allocation failure remains a runtime trap.

The success bytes and error strings use the same automatic text storage as
[`io.read_file`](read-file.md): local reads can use function or iteration
storage, returned results use caller storage when possible, and retained
values use process storage. See
[automatic text storage](../concepts/string-interpolation.md#automatic-text-storage).

## Example

This demonstrates both outcomes without touching a project file. On POSIX,
`/dev/null` reads as empty; a second read reports a missing path. The missing
path prints `open/not_found` because the platform-specific message is omitted.

```helio
import io;

@uses console, filesystem
func main() {
    match io.read_file_result("/dev/null") {
        ok(contents) { io.println("length: ${contents.len}"); }
        err(error) { io.println("error: ${error.kind}"); }
    }
    match io.read_file_result("/definitely/missing/helio.txt") {
        ok(contents) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/recoverable_whole_file.hlo)
