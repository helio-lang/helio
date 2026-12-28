# `process.arg_at`

Use `import process;` and the qualified call. The global `arg_at` remains a
temporary compatibility alias without warnings; prefer `process.arg_at` in new code.
See the [process library](../concepts/process-library.md).

`process.arg_at(index: int) -> string`

Returns the zero-based native-program argument excluding the executable name.
Negative and one-past-end indices trap; an explicit empty argument returns an
empty string.

## Example

Build the program with [`helio build`](../cli/build.md) and run `./demo red blue` if you named the executable `demo`. This prints `red` and `blue` on separate lines. With no arguments the loop runs zero times.

```helio
import process;

import io;

func main() {
    for i in 0..process.arg_count() {
        io.println(process.arg_at(i));
    }
}
```

[Complete example](../../examples/io/command_line_arguments.hlo)
