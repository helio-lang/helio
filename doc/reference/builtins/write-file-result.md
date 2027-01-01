# `io.write_file_result`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and the
[`io.IoError`](../types/io-error.md) contract.

`io.write_file_result(path: string, content: string) -> result[int, io.IoError]`

Creates or truncates a binary file and writes every byte in `content`,
including NULs. On success it returns `ok(written)` with the number of bytes
written. On failure it returns `err(error)` without trapping.

This is the recoverable counterpart to [`io.write_file`](write-file.md), which
continues to trap. A NUL path reports `operation: "path"`,
`kind: "invalid_path"`. Open failures report `operation: "open"` with the
documented kind. A short write reports `operation: "write"`,
`kind: "partial_write"`; the destination may contain a prefix of the content.
Write and flush failures use `operation: "write"` with a mapped kind such as
`"no_space"`, and close failures use `operation: "close"`. Allocation failure
remains a runtime trap. A failed write does not delete a partially written
file.

Error strings use the same automatic text storage as other copyable string
fields inside results.

## Example

This writes to POSIX `/dev/null` so the recipe needs no scratch file, then
tries a missing directory and a NUL path. The second failure prints
`open/not_found` without relying on the platform message text.

```helio
import io;

@uses console, filesystem
func main() {
    match io.write_file_result("/dev/null", "discard") {
        ok(written) { io.println("wrote: $written"); }
        err(error) { io.println("error: ${error.kind}"); }
    }
    match io.write_file_result("/definitely/missing/dir/out", "x") {
        ok(written) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.write_file_result("bad\0path", "x") {
        ok(written) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/recoverable_whole_file.hlo)
