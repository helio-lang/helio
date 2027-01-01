# `io.read_line`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.read_line() -> option[string]`

Reads stdin's next line. It returns `some(line)` for data and `none` at clean
EOF. It removes one trailing newline but preserves all other bytes, including
a preceding carriage return and a final unterminated line. Read failure traps.

The returned bytes follow the [automatic text storage rules](../concepts/string-interpolation.md#automatic-text-storage).

## Example

Enter `Ada` and press Enter to print `Hello Ada`. An empty line still reaches `some`. Closing input before any data prints `end of input`.

```helio
import io;

@uses console
func main() {
    match io.read_line() {
        some(name) { io.println("Hello $name"); }
        none { io.println("end of input"); }
    }
}
```

Requires the `console` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/standard_streams.hlo)
