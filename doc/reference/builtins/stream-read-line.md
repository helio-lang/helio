# `io.stream_read_line`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and [scoped streams](../keywords/stream.md).

`io.stream_read_line(handle: io.Stream) -> result[option[string], io.IoError]`

Borrows a read stream without moving it and reads one line. Success returns
`ok(some(line))` for a line, stripping only `\n`, or `ok(none())` at
end-of-file. Embedded NUL bytes and an unterminated final line are preserved.
A read failure returns `err(io.IoError)` with operation `"read"`;
wrong-direction or closed handles are runtime traps. The line text follows the
same automatic text storage rules as other input strings.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val input = io.open_read("/dev/null");
    match io.stream_read_line(input) {
        ok(line) {
            match line {
                some(text) { io.println(text.len); }
                none { io.println("eof"); }
            }
        }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.stream_close(input);
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/scoped_streams.hlo)
