# `process.env`

Use `import process;` and the qualified call. Unqualified calls are rejected.
See the [process library](../concepts/process-library.md).

`process.env(name: string) -> option[string]`

Reads one inherited environment variable by name. It requires the `process`
effect.

## Names and results

- `some(value)` means `name` is a valid environment-variable name and the
  inherited environment contains it. An explicitly empty value is
  `some("")`, not `none`.
- `none` means the variable is unset or the name is invalid. A valid name is
  non-empty and contains neither an embedded NUL byte nor `=`. Invalid names
  do not trap and never consult the host environment with a malformed key.

`name` is checked at run time for those byte rules; a wrong argument count,
non-`string` argument, named argument, missing import, or missing `process`
effect is rejected before C generation. The lookup does not mutate the
environment and does not change a child process contract: [`process.run`](process-run.md)
still inherits the caller's environment unchanged.

## Ownership and storage

The returned value is an independent, runtime-managed copy of the host
environment bytes, never a borrowed pointer into the host environment. It
follows the [automatic text storage rules](../concepts/string-interpolation.md#automatic-text-storage)
used by other native string results such as [`io.read_line`](read-line.md):
local uses can use function, iteration, or caller result storage, while a
retained or uncertain lifetime uses process storage. `some("")` uses the
empty string representation and needs no value copy. Allocation failure
remains a runtime trap.

The compiler-internal `host_getenv` binding remains a private compiler host
service for hosted compiler builds; public programs lower `process.env`
through the runtime `h_process_env`/`h_process_env_in` helpers instead.

## Example

This prints `greeting: none` when `HELIO_DEMO_GREETING` is unset. Running the
same executable with `HELIO_DEMO_GREETING=hello` prints `greeting: hello`;
setting it to an empty value prints `greeting: <>`.

```helio
import io;
import process;

@uses console, process
func main() {
    match process.env("HELIO_DEMO_GREETING") {
        some(value) { io.println("greeting: <$value>"); }
        none { io.println("greeting: none"); }
    }
    match process.env("") {
        some(_) { io.println("empty name: unexpected"); }
        none { io.println("empty name: none"); }
    }
}
```

Requires the `process` effect in the calling function; declare it with
[`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/process_env.hlo)
