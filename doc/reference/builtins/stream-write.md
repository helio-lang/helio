# `io.stream_write`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and [scoped streams](../keywords/stream.md).

`io.stream_write(handle: io.Stream, text: string) -> result[int, io.IoError]`

Borrows a write or append stream without moving it and writes exactly the
supplied bytes, including NULs. Success returns `ok(count)` with the byte
count. A write failure returns `err(io.IoError)` with operation `"write"` and
kind `"partial_write"` for a short positive write; flush and close failures are
reported by [`io.stream_close`](stream-close.md). Wrong-direction or closed
handles are runtime traps.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val output = io.open_write("/dev/null");
    match io.stream_write(output, "discard") {
        ok(count) { io.println(count); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.stream_close(output);
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/scoped_streams.hlo)
