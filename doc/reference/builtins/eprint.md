# `io.eprint`

Use `import io;` and the qualified call. The global `eprint` remains a
temporary compatibility alias without warnings; prefer `io.eprint` in new code.
See the [I/O library](../concepts/io-library.md).

`io.eprint(value: int | float | bool | string) -> void`

Writes one primitive to stderr without a newline. Its formatting and type
rules match [`print`](print.md); stdout is untouched.

## Example

Both calls write to stderr. Together they produce one line, `warning: missing input`, leaving stdout free for program data.

```helio
import io;

func main() {
    io.eprint("warning: ");
    io.eprintln("missing input");
}
```

[Complete example](../../examples/io/standard_streams.hlo)
