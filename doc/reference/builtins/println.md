# `io.println`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.println(value: int | float | bool | string) -> void`

Writes one primitive to stdout followed by a newline, with the same formatting
and type rules as [`print`](print.md). It requires exactly one argument.

```helio
import io;

@uses console
func main() {
    io.println(true);
}
```

This prints `true` on its own line.

Requires the `console` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/printing_to_stdout.hlo)
