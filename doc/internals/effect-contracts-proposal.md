# Function effect contracts proposal

**Status** — Implemented through FX1 and FX2. The canonical syntax and rules
are in the [language reference](../reference/concepts/effect-contracts.md).
See [ADR 0057](decisions/0057-compile-time-effect-contracts.md) and the
[completed work list](../features/completed.md#completed-feature-milestones).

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
`@provides`. This syntax is implemented as described in the
[canonical effect-contract reference](../reference/concepts/effect-contracts.md).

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

The path operation is pure computation. Importing `path` or `text` carries no
effect by itself. A module can export both pure and effectful functions. The
library signatures and annotations shown here match the implemented standard
library.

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
  of its body. FX1 resolved the combining spelling: a bundled library
  wrapper uses both annotations, its contract is their union, and its body is
  checked against that union.
- Check contracts during compilation only, before C emission. Do not insert
  runtime checks, capability objects, or dynamic effect dispatch. Existing
  runtime error and memory checks remain unchanged.
- Entry points follow the same rules, including `main`. A declared effect is a
  static description of possible behavior and does not sandbox native code or
  guarantee referential transparency. Mutation, allocation and existing traps
  retain their current rules.

## Effect catalog

The adopted catalog is `console`, `filesystem`, `process`, and `clock`;
future candidates remain unimplemented and are rejected as unknown effect
names until adopted. Effect names describe capabilities; they are independent
of module names. A function may introduce more than one effect. The complete
binding inventory and naming rules are recorded below in the FX1 review.

| Effect | Meaning | Module or source | Implemented use | Status |
| --- | --- | --- | --- | --- |
| `console` | Read from standard input or write to standard output or error. | `io` and compiler stdio host bindings | `print`, `println`, `eprint`, `eprintln`, `read_line`, LSP/reporting bindings | Implemented |
| `filesystem` | Open, read, write, close, create, list, rename, remove, inspect, or read metadata for files and directories. | `io`, `stream` scopes, and compiler host bindings | `read_file`, `write_file`, result variants, metadata queries, filesystem query/directory operations, file-handle/stream operations, implicit stream open/close, host path/temp operations | Implemented |
| `process` | Access process arguments, environment, process launch, or change process exit status. | `process` and compiler host bindings | `arg_count`, `arg_at`, `exit_code`, `run`, environment/launch services | Implemented |
| `clock` | Read the host clock or elapsed time. | compiler host binding; future public time module | internal `host_now_ms`; public timestamp/timer APIs planned S4 | Implemented runtime binding |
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


## FX1 review and acceptance record

FX1 accepted the design and FX2 was implemented. The evidence-based review
found the migration tractable and the trust boundary enforceable without
adding runtime machinery.

### Native effect inventory and trust

The inventory covered every callable runtime binding, not only public library
declarations. The adopted catalog is `console`, `filesystem`, `process`, and
`clock`. The first three cover the proposed initial public `io`/`process`
surface; `clock` describes the existing internal `host_now_ms` binding while
the public time module remains pending S4. Other proposed names (`network`,
`random`, `threads`, `async`) remain unimplemented and are rejected as unknown
effect names until their capabilities exist.

Public bundled native declarations in `stdlib/io.hlo` (31 declarations) and
`stdlib/process.hlo` (4 declarations) carry `@provides` matching the intrinsic
table in `compiler/program.hlo` and the Stage 0 catalog in
`stage0/checker.c`. Pure `arena`, `array`, `buffer`, `text`, `hash`, `map`, `set`, `math`, and `path`
operations have empty contracts. Internal compiler bindings are also
contracted: stdin/stdout/stderr and test-report/context-close instrumentation
bindings carry `console` (with `process` for profile environment/report paths);
filesystem traversal/temp/rename/remove helpers and the checker guard callback
carry `filesystem` (plus the callback's console effect); environment and
process-launch helpers carry `process`; `host_now_ms` carries `clock`. Memory,
model, codegen-buffer, trap, and version/root bindings are pure.

Trusted provider identity is a compiler-owned `Module` flag set only when the
loader resolves a canonical bundled module name. Relative imports that resolve
to a bundled path are rejected, overlays remain disabled for bundled paths, and
the seed marks only its bundled loader modules trusted. `@provides` checks do
not consult source filenames, module spelling, or user paths; bundled native
declarations are additionally checked against the runtime intrinsic contract.

### Resolved design decisions

- **Effect names** are global built-in identifiers in a fixed catalog, not
  module exports. Unknown/duplicate names are errors; no user effect
  declarations exist in FX2.
- **Annotations** occur before declaration modifiers on functions. At most one
  `@uses` and one `@provides` may appear; effect lists are comma-separated and
  order-independent. Struct/enum annotations are rejected.
- **Combined library wrappers** use both annotations on one bundled function.
  The effective contract is the union, and the body is checked against that
  union, so a provider cannot hide an effect its body calls. Native
  declarations use `@provides` only; `@uses` on a native declaration is
  rejected.
- **Defaults and generics** need no extra rules: defaults remain constant
  expressions with no calls, and specialization copies the function record's
  effect masks into each specialization. Callable values do not exist yet and
  must join the same subset check when F1 lands.
- **Implicit cleanup** is explicit in the contract: `stream` scopes require
  `filesystem` because they open and close implicitly. Other implicit
  operations (allocation, cleanup, bounds/arithmetic traps) retain their
  non-effect rules.
- **Stage 0 subset** parses and validates annotations, provider trust, and
  native effect agreement so the seed can build the annotated compiler and
  standard library; transitive body checking is hosted-only. The Stage 1 ->
  Stage 2 fixpoint proves the compiler sources pass hosted enforcement.

### Migration impact

Annotation churn was moderate and localized: 24 bundled native declarations,
42 hosted compiler functions (mostly module loading/CLI/LSP/reporting paths),
108 runnable example functions, and 136 cookbook recipe/anchor functions were
annotated, plus test fixtures and documentation snippets. Pure library helpers
and pure compiler passes stayed unannotated. Every migrated example, book
recipe, compiler pass, and Stage 0/1/2 fixpoint build passed after migration.
New regression coverage includes multiple/transitive effects, recursion,
generics and defaults, pure imports, unused declarations, implicit stream
scopes, wrappers, imported modules, user/member `@provides` rejection, spoofed
stdlib paths, relative bundled path rejection, check/build diagnostic parity,
and LSP module-mode diagnostics. Verification: `make test` (647 cases),
`make docs-check`, and `make bootstrap-check` (Stage 0–2 byte-identical
compiler C and full hosted suite parity).
