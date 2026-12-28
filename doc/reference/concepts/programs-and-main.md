# Programs and `main`

Every program defines `func main()` with no parameters. It may return `void`
or `int`: normal `void` completion returns status 0, while an integer result
becomes the native process exit status modulo 256. Import the [process library](process-library.md) and use `process.arg_count` and
`process.arg_at` for executable arguments.

## Example

The greeting goes to stdout. The final integer sets the exit status to zero without printing another line.

```helio
import io;

func main() -> int {
    io.println("Hello, Helio!");
    0;
}
```

[Complete example](../../examples/basics/hello_world.hlo)
