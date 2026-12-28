# `io.read_line`

Use `import io;` and the qualified call. The global `read_line` remains a
temporary compatibility alias without warnings; prefer `io.read_line` in new code.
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

func main() {
    match io.read_line() {
        some(name) { io.println("Hello $name"); }
        none { io.println("end of input"); }
    }
}
```

[Complete example](../../examples/io/standard_streams.hlo)
