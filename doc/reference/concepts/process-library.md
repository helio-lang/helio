# Process library

`import process;` exposes the running program's arguments, environment lookup,
and exit status plus checked child-process execution through the `process`
namespace from any source directory. Imports precede declarations.
Its signatures and public exports are declared in
[`stdlib/process.hlo`](../../../stdlib/process.hlo) and bind to compiler
intrinsics.

```helio
import io;
import process;

@uses console, process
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
| [`process.env(name: string) -> option[string]`](../builtins/process-env.md) | Reads one inherited environment variable as an independent managed copy; returns `none` for unset or invalid names. |
| [`process.run(program: string, arguments: view[string]) -> result[process.ProcessStatus, process.ProcessError]`](../builtins/process-run.md) | Launches a child with exact arguments, inherits standard streams, waits for and reaps the direct child, and reports recoverable launch failures. |

`process.ProcessStatus` ([reference](../types/process-status.md)) carries
`exit_code` (`0..255` for a normal exit or `128 + signal` when signaled) and
`signal` (`0` for a normal exit or the terminating signal number).
`process.ProcessError` ([reference](../types/process-error.md)) carries
`operation`, `kind`, `message`, and host `code` for validation, spawn, exec,
and wait failures.

## Environment lookup

`process.env(name)` requires a non-empty name without an embedded NUL byte or
`=`. Valid names that are present return `some(value)`, including an explicit
empty value `some("")`; unset variables and invalid names return `none` without
trapping. The returned bytes are an independent runtime-managed copy, never a
borrowed pointer into the host environment. They follow the same automatic
text storage rules as `io.read_line` and other native text results: local uses
can share function, iteration, or caller result storage, and retained or
uncertain lifetimes use process storage. `process.env` does not mutate the
environment and does not provide a full environment listing yet. Listing all
environment entries as a typed map is planned as PC3 after typed maps exist;
import and effect rules match the rest of the library. See the
[environment example](../../examples/io/process_env.hlo) and the
[`process.env` reference](../builtins/process-env.md).

## Input, streams, and cleanup

`process.run` requires a non-empty `program` without an embedded NUL and a
`view[string]` argument list without embedded NULs. A program containing `/`
runs directly; otherwise it is located by searching the inherited `PATH`
without any shell fallback. Each argument is one exact byte string, including
empty and spaced arguments, and `argv[0]` is `program`. There is no shell
parsing or expansion.

The child inherits the caller's standard input, standard output, standard
error, environment, and working directory. The call is synchronous: it flushes
the parent's buffered standard streams, waits for the direct child to
terminate, reaps it before returning, and exposes no handle, background mode,
output capture, stdin injection, redirection, environment/working-directory
override, timeout, signal forwarding, or cancellation. On `exec` failure the
child reports the host error through a close-on-exec pipe and exits without
running Helio cleanup; the parent still waits for and reaps it. Allocation
failure remains a runtime trap.

## Effects

All five operations access process state or launch a child process and require
the `process` effect. A caller must declare `@uses process` (and
`@uses console` as well when it also prints), so the example above declares
`@uses console, process`. See
[function effect contracts](effect-contracts.md).

Calls accept positional arguments only. Incorrect argument counts or types
are compile-time errors. `exit_code` remains `void`: it does not satisfy a
non-void function's return requirement. Returning an integer from `main` is
also available and completes the function normally. `process.run` requires an
explicit `array.slice(...)` view rather than accepting an owned array
directly.

Run a child program and inspect both success and recoverable failure:

```helio
import array;
import io;
import process;

@uses console, process
func main() {
    var arguments = array.alloc(2, "");
    arguments[0] = "-c";
    arguments[1] = "exit 5";
    match process.run("/bin/sh", array.slice(arguments)) {
        ok(status) { io.println("status: ${status.exit_code} ${status.signal}"); }
        err(error) { io.println("failed: ${error.operation}/${error.kind}"); }
    }
    val empty = array.alloc(0, "");
    match process.run("/missing/helio-program", array.slice(empty)) {
        ok(status) { io.println("unexpected"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

This prints `status: 5 0` and `exec/not_found`. See the
[process execution example](../../examples/io/process_run.hlo).

## Compatibility and scope

Unqualified calls are rejected. Import `process` and qualify each call. Existing builtin reference URLs remain valid.

Console and file operations belong to [`io`](io-library.md), and lexical paths
to [`path`](path-library.md). Environment mutation, a full environment listing
before typed maps and PC3, changing the working directory or environment of a
child, capturing output, feeding standard input, asynchronous children,
timeouts, cancellation, and signal forwarding are not provided. The compiler's
internal `cc` and bootstrap process invocation remains a separate compiler-host
bridge, not part of this public API; its private `host_getenv` helper is not
the public `process.env` implementation. A missing `process` import, an
unknown export, a duplicate import, or a module-name conflict produces a
compile-time error under the existing [module rules](modules.md).
