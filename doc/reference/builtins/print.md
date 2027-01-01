# `io.print`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.print(value: int | float | bool | string) -> void`

Writes one primitive to stdout without a newline. Integers use signed decimal,
floats use C `%.17g`, booleans are `true`/`false`, and strings write their
exact bytes, including NUL bytes. Aggregate, scoped, and void values are
rejected.

```helio
import io;

@uses console
func main() {
    io.print("Helio");
    io.println("!");
}
```

Both calls share a line, producing `Helio!`.

Requires the `console` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/printing_to_stdout.hlo)
