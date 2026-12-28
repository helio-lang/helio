# `io.print`

Use `import io;` and the qualified call. The global `print` remains a
temporary compatibility alias without warnings; prefer `io.print` in new code.
See the [I/O library](../concepts/io-library.md).

`io.print(value: int | float | bool | string) -> void`

Writes one primitive to stdout without a newline. Integers use signed decimal,
floats use C `%.17g`, booleans are `true`/`false`, and strings write their
exact bytes, including NUL bytes. Aggregate, scoped, and void values are
rejected.

```helio
import io;

func main() {
    io.print("Helio");
    io.println("!");
}
```

Both calls share a line, producing `Helio!`.

[Complete example](../../examples/io/printing_to_stdout.hlo)
