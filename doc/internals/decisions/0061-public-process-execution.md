# ADR 0061: Public process execution

**Status:** Accepted

## Context

The bundled `process` module exposed only the current program's arguments and
immediate exit. Programs could not launch another program with an argument
list, observe its termination status, or recover from a launch failure without
using host-specific foreign code. The compiler already used a private
`host_process_run` bridge for its own `cc` and bootstrap-script invocations;
that bridge is deliberately internal, has no checked argument representation,
reports failures only through stderr and a synthetic status, and must remain
independent from any public language contract. PR1 requires a checked public
API with an explicit initial standard-input/output policy and child cleanup
contract.

## Decision

### Checked API

Add one native export and two public value structs to bundled
`stdlib/process.hlo`:

```helio
pub struct ProcessError {
    operation: string;
    kind: string;
    message: string;
    code: int;
}

pub struct ProcessStatus {
    exit_code: int;
    signal: int;
}

@provides process
pub native func run(program: string, arguments: view[string])
    -> result[ProcessStatus, ProcessError];
```

`process.run` requires the `process` effect. Its arguments are checked at
compile time: exactly two positional arguments, a `string` program, and a
`view[string]` argument list (created explicitly from an owned string array
with `array.slice`). Callers retain ownership of the argument array and view;
launching copies the bytes it needs only for the host call. Unknown names,
wrong arity, wrong types, omitted effects, invalid results, and omitted or
duplicate imports follow the existing module, type, and effect diagnostics.

`program` is the executable name or path. A non-empty program with no embedded
NUL is required. A program containing `/` is executed directly; otherwise it is
resolved by searching the inherited `PATH` value in order (`:` separates
components, an empty component names the current directory; an unset `PATH`
searches `/bin:/usr/bin`). No shell is invoked, including as a fallback for a
file with an unrecognized executable format: word splitting, quoting, globbing,
command substitutions, aliases, and shell builtins never occur. Each argument
is passed as one exact byte string, including empty strings and strings with
spaces, and cannot contain a NUL. The child receives `argv[0]` equal to
`program`, inherits the caller's environment and working directory unchanged,
and inherits the caller's standard input, standard output, and standard error
unchanged. There is no stdin injection, output capture, redirection,
environment override, or working-directory option in PR1.

`run` is synchronous. On success it returns `ok(ProcessStatus)` after waiting
for the direct child to terminate:

- `exit_code` is the normal exit status (`0..255`) when the child exited
  normally, or `128 + signal` when the child was terminated by a signal.
- `signal` is `0` for a normal exit and the terminating signal number
  otherwise.

Launch and wait failures are recoverable `err(ProcessError)` values. `code` is
the numeric host error (`errno` on POSIX) for a failed host operation and `0`
for input validation failures. `kind` is the portable decision category; the
documented values are `invalid_input`, `not_found`, `permission_denied`,
`not_executable`, `is_directory`, `busy`, `too_many_open_files`,
`resource_limit`, and `io`. `message` is human-readable diagnostic text and is
not stable for parsing. Error strings follow the same automatic result-text
storage rules as other fallible native results; allocation failure remains a
runtime trap.

`operation` identifies the failing stage:

- `program` — empty program or embedded NUL in `program`.
- `arguments` — embedded NUL or encodable-count overflow in the argument list.
- `spawn` — pipe/fork setup failure or failure to read the child's launch
  status channel.
- `exec` — the child could not execute the resolved program.
- `wait` — the parent could not reap or classify the child status.

Pipe/fork setup errors and child `exec` errors are distinct from a successfully
launched child that chooses exit status `127`.

### Standard streams and child cleanup

Before `fork`, the runtime validates all input and builds the child argument
vector. It flushes the parent's C stdio buffers so buffered output is not
duplicated or reordered after the child runs.

The child reports `exec` failure to the parent through a close-on-exec pipe
using the failing host error number rather than stderr. On `exec` failure it
closes the pipe and exits with `_exit(127)` without running Helio cleanup or
flushing inherited buffers. The parent always waits for that child before
returning the `exec` error, so a failed launch leaves no zombie.

After a successful launch, `run` waits for the direct child to terminate and
reaps it before returning, retrying `waitpid` on interruption. Failed input
validation and failed `fork` create no child. `run` exposes no child handle and
no asynchronous launch, kill, timeout, cancellation, or background mode. A
long-running child blocks the caller; grandchildren are not waited for or
killed. An unrecoverable `waitpid` failure is reported as `err` with operation
`wait`; the OS then determines whether the child remains reapable.

### Implementation boundary

The public contract lowers through `runtime/helio_rt.h` (`HProcessResult`,
`h_process_run_result`, and its destination-arena variant) and both C99
emitters. The Stage 0 seed and hosted catalog install matching placeholder
structs and the native intrinsic, and `stdlib/process.hlo` supplies the public
declarations. The compiler-internal `host_process_run` binding in
`runtime/helio_host.h` stays unchanged and is not exposed through
`import process;`; compiler `cc` and bootstrap invocation keep using that
internal bridge.

## Consequences

Programs can launch a child with exact arguments, synchronously observe exit
or signal status, and branch on recoverable launch failures using ordinary
`result`, `match`, and `?` rules. Inherited standard streams avoid deadlocks
and hidden buffering in the initial slice. Output capture, stdin piping,
environment/cwd overrides, timeouts, cancellation, signals, and asynchronous
children require a future design and are not implied by this API. Verified with
process argument/status/launch-failure/cleanup/effect/diagnostic tests,
`make test`, `make docs-check`, and `make bootstrap-check`.
