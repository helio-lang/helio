# Programs and `main`

Every program defines `func main()` with no parameters. It may return `void`
or `int`: normal `void` completion returns status 0, while an integer result
becomes the native process exit status modulo 256. Import the [process library](process-library.md) and use `process.arg_count` and
`process.arg_at` for executable arguments. The entry point obeys the same
[effect contract](effect-contracts.md) rules as other functions: declare a
covering `@uses` annotation for every effect it exercises or reaches through
calls.

## Example

The greeting goes to stdout. The final integer sets the exit status to zero without printing another line.

```helio
import io;

@uses console
func main() -> int {
    io.println("Hello, Helio!");
    0;
}
```

[Complete example](../../examples/basics/hello_world.hlo)
