# `process.arg_count`

Use `import process;` and the qualified call. The global `arg_count` remains a
temporary compatibility alias without warnings; prefer `process.arg_count` in new code.
See the [process library](../concepts/process-library.md).

`process.arg_count() -> int`

Returns native-program arguments excluding the executable name. `helio run`
passes none; build an executable to give it arguments.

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
