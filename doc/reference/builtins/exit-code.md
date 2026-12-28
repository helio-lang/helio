# `process.exit_code`

Use `import process;` and the qualified call. The global `exit_code` remains a
temporary compatibility alias without warnings; prefer `process.exit_code` in new code.
See the [process library](../concepts/process-library.md).

`process.exit_code(code: int) -> void`

Terminates immediately with `code` reduced modulo 256. Later statements do
not run. It is `void`, so a call does not satisfy a non-void return path.

## Example

Running without arguments writes `missing path` to stderr and exits with status 2 before the index access.

```helio
import process;

import io;

func main() {
    if process.arg_count() == 0 {
        io.eprintln("missing path");
        process.exit_code(2);
    }
    io.println(process.arg_at(0));
}
```

[Complete example](../../examples/io/process_exit_status.hlo)
