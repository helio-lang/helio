# Process library

`import process;` exposes the running program's arguments and exit status
through the `process` namespace from any source directory. Imports precede
declarations.
Its signatures and public exports are declared in
[`stdlib/process.hlo`](../../../stdlib/process.hlo) and bind to compiler intrinsics.

```helio
import io;
import process;

func main() {
    io.println(process.arg_count());
    for i in 0..process.arg_count() {
        io.println(process.arg_at(i));
    }
}
```

With no arguments this prints `0`. Build the program and invoke its executable
with `red blue` to print `2`, `red`, and `blue` on separate lines. `helio run`
supplies no program arguments.
[Complete example](../../examples/io/command_line_arguments.hlo).

## Exports

| Call | Contract |
| --- | --- |
| [`process.arg_count() -> int`](../builtins/arg-count.md) | Number of arguments, excluding the executable name. |
| [`process.arg_at(index: int) -> string`](../builtins/arg-at.md) | Zero-based argument; preserves empty strings and spaces. Invalid indices trap. |
| [`process.exit_code(code: int) -> void`](../builtins/exit-code.md) | Immediately terminates the process with the status reduced modulo 256. |

Calls accept positional arguments only. Incorrect argument counts or types
are compile-time errors. `exit_code` remains `void`: it does not satisfy a
non-void function's return requirement. Returning an integer from `main` is
also available and completes the function normally.

## Compatibility and scope

The globals `arg_count`, `arg_at`, and `exit_code` remain temporary compatibility
aliases. They work without an import, behave identically, and emit no deprecation
warnings yet. Prefer qualified calls in new code. Removing the globals requires
a separate deprecation decision. Existing builtin reference URLs remain valid.

The library exports only these three functions. Console and file operations
belong to [`io`](io-library.md); spawning child processes and reading environment
variables are not provided. A missing `process` import, an unknown export,
a duplicate import, or a module-name conflict produces a compile-time error
under the existing [module rules](modules.md).
