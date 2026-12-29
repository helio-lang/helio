# `io.println`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.println(value: int | float | bool | string) -> void`

Writes one primitive to stdout followed by a newline, with the same formatting
and type rules as [`print`](print.md). It requires exactly one argument.

```helio
import io;

func main() {
    io.println(true);
}
```

This prints `true` on its own line.

[Complete example](../../examples/io/printing_to_stdout.hlo)
