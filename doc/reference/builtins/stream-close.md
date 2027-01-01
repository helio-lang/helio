# `io.stream_close`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and [scoped streams](../keywords/stream.md).

`io.stream_close(handle: io.Stream) -> result[bool, io.IoError]`

Consumes a stream handle, flushes and closes the file once, and returns
`ok(true)` on success or `err(io.IoError)` with operation `"close"` on failure.
The handle is closed even when close fails. Use after close and double close
are compile-time use-after-move errors; a scoped stream handle cannot be closed
manually. The handle is marked closed so runtime misuse traps rather than
closing twice.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val output = io.open_write("/dev/null");
    match io.stream_close(output) {
        ok(closed) { io.println(closed); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/scoped_streams.hlo)
