# ADR 0062: Public environment lookup

**Status:** Accepted

## Context

PR1 added checked public child-process execution and left environment lookup
outside the public surface. Programs need a safe way to inspect one inherited
environment variable without touching the compiler's private `host_getenv`
host shim, without a borrowed pointer into process-global `getenv` storage, and
without conflating an explicitly empty value with an unset variable. A full
environment snapshot needs typed maps, which do not exist yet; it is tracked
separately as PC3.

## Decision

Add one native export to bundled `stdlib/process.hlo`:

```helio
@provides process
pub native func env(name: string) -> option[string];
```

`process.env` requires the `process` effect and ordinary qualified calls with
one positional `string` argument.

### Behavior

A name is valid when it is non-empty and contains neither an embedded NUL byte
nor `=`. Invalid names return `none` without consulting the host environment
as a malformed key and without trapping. A valid name present in the inherited
environment returns `some(value)`, including `some("")` for an explicitly
empty value. An unset valid name returns `none`.

### Ownership and lowering

The successful payload is an independent runtime-managed byte copy, never an
alias into the host environment. `h_process_env_in` copies the host bytes with
`h_result_copy` into the caller-selected destination arena; a null destination
uses process storage for retained or uncertain lifetimes. Empty values use the
empty string representation. This follows the same automatic result-text rules
as `io.read_line` and other native string results: function, iteration, caller
result, or process storage can hold the result, and only the active payload of
the option is copied. The Stage 0 and hosted catalogs register the intrinsic
and the C99 emitters lower the `HCheckedString` result through
`h_process_env_in`/`h_process_env` in `runtime/helio_rt.h`.

The compiler-internal `host_getenv` binding in `runtime/helio_host.h` remains
unchanged and private to hosted compiler builds. Public programs do not lower
through it.

### Deferred environment snapshot

PC3 remains pending until typed maps exist (M2). Its intended contract is a
`process.list_env()` operation requiring the `process` effect that captures a
point-in-time snapshot of the inherited environment as a new typed map of
names to values. Names and values will be independent managed copies, empty
values preserved, malformed entries excluded, and duplicate/iteration rules
aligned with the final map API. PR2 does not add mutation or listing.

## Consequences

Programs can branch on environment configuration with ordinary `option` and
`match` rules while preserving explicit effects and memory ownership. The
lookup is not a sandbox: the process can observe its own inherited environment,
and allocation failure remains a runtime trap. Host-environment mutation and a
full environment listing are outside this change. Verified with focused
`process-env` runtime/lifetime/effect/diagnostic tests, `make test`,
`make docs-check`, and `make bootstrap-check`.
