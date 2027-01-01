# Function effect contracts proposal

**Status** — Proposed for design review. Neither annotation is implemented.
The [language reference](../reference/README.md) describes current behavior.
See [ADR 0057](decisions/0057-compile-time-effect-contracts.md) and the
[pending work list](../features.md#remaining-work-in-priority-order).

## Motivation and benefits

Helio already makes ownership, storage and recoverable errors visible in APIs.
Function effect contracts would make access to the external environment visible
too. A reader could tell whether a function may write to the console, access
files or use another declared service by looking at its signature. A new effect
in a helper would produce a compile-time error in callers whose contracts no
longer cover it. This helps keep computation separate from I/O and makes changes
to library dependencies easier to review. It also identifies where tests may
need environmental setup. Substitution of services is outside this proposal.

## Proposed syntax

The standard library identifies functions that introduce effects with
`@provides`. These examples are illustrative and do not compile today.

```helio
// In the bundled io module
@provides console
pub native func println(value: any);

@provides filesystem
pub native func read_file_result(path: string) -> result[string, IoError];
```

Ordinary functions declare the effects they may use. Multiple effects are
comma-separated and order does not matter.

```helio
import io;
import path;

func greeting(name: string) -> string {
    "Hello, $name!";
}

@uses console
func say_hello(name: string) {
    io.println(greeting(name));
}

@uses console, filesystem
func show_file(filename: string) {
    match io.read_file_result(path.join("data", filename)) {
        ok(contents) { io.println(contents); }
        err(_) { io.println("Could not read file"); }
    }
}

@uses console
func main() {
    say_hello("Helio");
}
```

The path operation is illustrative of pure computation. Importing `path` or
`text` carries no effect by itself. A module can export both pure and effectful
functions. The exact library signatures used in examples must be checked when
the implementation is prepared.

## Proposed checking rules

- `@uses` declares an upper bound on the effects a function may exercise.
  An unannotated function declares the empty set. Unused declared effects are
  allowed. Duplicate and unknown effect names are errors.
- A call is valid only when the callee's declared effects are a subset of the
  caller's `@uses` set. Check this across module boundaries and in recursive
  calls. A caller of a function with several effects must cover all of them,
  even if a particular branch does not execute.
- `@provides` marks a source of an effect. Its effects are part of the callable
  function's public contract and flow to callers just like `@uses` effects.
  It does not grant permission to remove effects from a caller's contract.
- Only the Helio runtime and bundled standard library may define `@provides`.
  A user declaration is a compilation error, including in imported user files.
  Trust must come from compiler-resolved library identity or runtime binding
  provenance, never a source filename, module spelling, or user-supplied path.
- A standard-library body that calls effectful functions must account for those
  effects in its exported contract. A source annotation must not hide effects
  of its body. The precise spelling for combining introduced and used effects
  on a library wrapper remains a design gate.
- Check contracts during compilation only, before C emission. Do not insert
  runtime checks, capability objects, or dynamic effect dispatch. Existing
  runtime error and memory checks remain unchanged.
- Entry points follow the same rules, including `main`. A declared effect is a
  static description of possible behavior and does not sandbox native code or
  guarantee referential transparency. Mutation, allocation and existing traps
  retain their current rules.

## Effect catalog

No effects are implemented yet. The table proposes an initial catalog for
review and identifies future candidates. Effect names describe capabilities;
they are independent of module names. A function may introduce more than one
effect. Confirm the complete binding inventory and naming rules in FX1.

| Effect | Meaning | Module or source | Proposed use | Status |
| --- | --- | --- | --- | --- |
| `console` | Read from standard input or write to standard output or error. | `io` | `print`, `println`, `eprint`, `eprintln`, `read_line` | Initial candidate |
| `filesystem` | Open, read, write or close files and access filesystem state. | `io` | `read_file`, `write_file`, their result variants, file-handle and stream operations | Initial candidate |
| `process` | Access process arguments or change process exit status. Future process launch would also interact with the host. | `process` | `arg_count`, `arg_at`, `exit_code` | Initial candidate |
| `clock` | Read the host clock or elapsed time. | Future time module | Timestamp and timer reads | Future candidate |
| `network` | Open or communicate over network connections. | Future networking module | Socket creation, connection, send and receive | Future candidate |
| `random` | Obtain nondeterministic randomness from the host. | Future randomness module | Entropy or random-byte reads | Future candidate |
| `threads` | Start or join host threads and interact with thread synchronization primitives. | Planned thread API (TH1) | Spawn, join, synchronization | Future candidate |
| `async` | Perform operations requiring an asynchronous scheduler, such as suspending and resuming a task. | Future async language or library API | Task scheduling, suspension, awaiting | Future candidate |

The final names and granularity of future effects remain open. Deterministic
operations on an explicitly supplied seed or timestamp do not require host
randomness or clock access. A module implementing a wrapper around an effectful
function must expose the effects it calls through `@uses`.

### Concurrency and asynchronous execution

The `threads` and `async` entries are design candidates. Helio has no public
thread or async API today. Thread ownership and sharing are tracked by TH1;
async syntax, scheduling and cancellation require a separate design. Neither
effect is required by FX1–FX2 for the initial I/O contract rollout.

If these effects are adopted, a function that spawns a thread or awaits a task
would declare the corresponding effect. Its callers would declare it too.
The work executed in a task would retain its own effects, which must also be
accounted for by the spawning or scheduling function. For example, a task
that reads a file and is scheduled asynchronously could require both
`@uses async, filesystem`. Pure computation would remain unannotated.

Before adopting either name, decide whether scheduling and synchronization
need separate capabilities, how task and callback contracts flow through
callable values, and how cancellation and cleanup interact with ownership.
Effect checking remains compile-time only and does not establish thread safety
or guarantee cancellation. Those guarantees need their own rules and tests.

### Modules without external effects

The following bundled modules do not need an external effect merely because
they are imported or called. These operations retain their existing memory,
mutation and error rules.

| Module | Purpose | Proposed effect |
| --- | --- | --- |
| `path` | Lexical path manipulation without filesystem access. | None |
| `text` | String inspection, slicing and parsing. | None |
| `math` | Numeric operations and conversions. | None |
| `array` | Array allocation, slicing and mutation in Helio-managed storage. | None |
| `buffer` | Byte-buffer operations in Helio-managed storage. | None |
| `arena` | Manage and relocate Helio-owned memory. | None |

Classify individual native operations, including implicit stream-scope open
and close, before enabling enforcement. Decide how effect names are declared,
resolved and exported without collisions.

## Delivery and verification

1. Inventory native bindings and representative user programs, including the
   hosted compiler. Finalize effect names, trusted-source identity, annotation
   grammar and public contract rules. Decide how to handle defaults, generic
   specialization, future callable values and any implicit operations that
   can invoke effects. Reject unsupported forms until sound rules exist.
2. Implement parsing, declaration validation and call checking in the hosted
   compiler. Preserve effects through imports, specialization and diagnostics.
   Decide the minimum Stage 0 subset required to build the annotated compiler
   and standard library. Keep the seed bootstrap-only and verify the fixpoint.
3. Annotate standard-library sources and migrate compiler and example callers in
   reviewed slices. Estimate the annotation churn before making enforcement
   mandatory. No compatibility bypass may silently admit user `@provides`.
4. Add positive and negative tests for multiple effects, transitive calls,
   recursion, pure imports, unused declarations, spoofed library paths, unknown
   names, and wrappers. Report the missing effect and the call site, with a
   suggested `@uses` change where possible. Verify module-mode checking and
   LSP diagnostics as well as `make test`, `make docs-check` and
   `make bootstrap-check`.
5. Publish canonical reference pages and update the book, examples, editor
   syntax and capability matrix only when the implemented contract is verified.

## Scope and risks

This is cross-cutting work. It touches parsing, symbol and function records,
call checking, standard-library bindings, compiler sources and diagnostics.
The self-hosted compiler may require extensive annotation and dependency
analysis. Measure the migration on real code before committing to the final
rollout. Preserve existing ownership, cleanup, evaluation order and bootstrap
guarantees. Service replacement, runtime authorization, user-defined effect
providers and effect handlers are outside the initial scope.
