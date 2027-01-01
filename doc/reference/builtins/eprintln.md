# `io.eprintln`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.eprintln(value: int | float | bool | string) -> void`

Writes one primitive to stderr followed by a newline. Its formatting and type
rules match [`println`](println.md); stdout is untouched.

## Example

Both calls write to stderr. Together they produce one line, `warning: missing input`, leaving stdout free for program data.

```helio
import io;

@uses console
func main() {
    io.eprint("warning: ");
    io.eprintln("missing input");
}
```

Requires the `console` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/standard_streams.hlo)
