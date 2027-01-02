# Human ergonomics plan (proposed)

This is a delivery plan, not a language reference. Implemented slices are
marked with their public reference contracts; examples for unimplemented slices
are proposals and do not compile. The current contracts remain in the
[reference](../reference/README.md). No syntax or API in this plan is accepted
until its design gate is resolved, implementation and verification pass, and
the reference is updated.

## Goal and decision rule

Helio should be safe, readable, and enjoyable for people writing real programs.
Common tasks should take little ceremony. Programmers who need precise storage,
ownership, or failure control should retain the existing explicit forms.
Convenience must elaborate to checked operations with predictable evaluation,
failure, move, and cleanup behavior.

Use the maintainer's experience with three existing programs as the baseline:
the [expense tracker](../cookbook/projects/expenses/main.hlo), the
[streaming record reader](../examples/io/record_reader.hlo), and the
[fresh-collections example](../examples/memory/fresh-collections.hlo).
For each slice, compare current and proposed versions for repeated notation,
control-flow nesting, points where ownership becomes surprising, and how
quickly a compiler diagnostic leads to a fix. Line count alone is insufficient.
Present these comparisons to the maintainer when proposing the public form.

The earlier T2-first feature sequence is paused while H1–H3 are designed and
evaluated. This plan does not remove existing capabilities or change their
safety guarantees.

## H1: Lower ceremony for recoverable errors

**Status:** Implemented. The accepted contract is in
[contextual constructors](../reference/concepts/contextual-constructors.md) and
[ADR 0033](../internals/decisions/0033-contextual-tag-constructors.md).

### Current friction

`option[T]` and `result[T, E]` make expected failure explicit, and postfix `?`
already handles compatible propagation. Constructing a variant can still
repeat its entire type (`tag result[int, string].err(...)`). Translating an
`option` failure into a `result` error requires a verbose fallback. Routine
callers can also accumulate nested `match` blocks.

### Proposed first slice

Allow context-typed `ok(value)`, `err(value)`, `some(value)`, and `none()` only
where one expected tagged type is known. A function return, typed binding,
parameter, or the explicit fallback of `? else return` can provide that type.
The full `tag option[...]` and `tag result[...]` forms remain available.

The implemented [expense parser](../cookbook/projects/expenses/amounts.hlo)
now reads:

```helio
func parse_amount(line: string) -> result[int, string] {
    val amount = line.parse_int()? else return err("invalid integer");
    if amount < 0 { return err("amount out of range"); }
    ok(amount);
}
```

This keeps the `return` at an early exit and never converts an `option` to a
`result` without an explicit fallback. It adds no implicit exception handling.

### Design gate

- Specify where an expected type is available and reject ambiguous calls with
  a diagnostic that points to the explicit `tag` form.
- Preserve evaluation once, payload type checks, scoped payload lifetimes, and
  the existing `?` compatibility rules.
- Resolve collisions with user functions named `ok`, `err`, `some`, or `none`
  before choosing the spelling. A distinct contextual spelling is preferable
  to silently changing an existing call's meaning. Implemented rule: ordinary
  user functions with those names always win; explicit `tag` remains available
  to construct variants in the same program.
- Compare the expense tracker and parsing examples after this first slice.
  Consider a one-branch option/result handling shorthand only if nested
  `match` remains a concrete pain point; retain exhaustive handling and do
  not invent an implicit failure path.

### Delivery and acceptance

Delegate parser, checker, C lowering, Stage 0/hosted parity, diagnostics,
focused positive and negative regressions, editor syntax if affected,
reference, cookbook, examples, and feature-matrix updates as one H1 task.
Check ambiguous context, nested tags, generic results, wrong payload types,
scoped payload escapes, and calls to same-named user functions. Acceptance
requires the example to be clearer to the maintainer without weakening an
existing error or changing explicit `tag` behavior.

## H2: Read-only full-view slices

**Status:** Implemented after design revision. The accepted contract is in
[views](../reference/concepts/views.md#full-view-slices) and
[ADR 0036](../internals/decisions/0036-explicit-full-view-slices.md), which
supersedes [ADR 0034](../internals/decisions/0034-automatic-full-view-borrows.md).
The revision uses explicit `array.slice(source)` full views, removes implicit
owned-to-view call conversion, and preserves same-call borrow conflicts for
explicit slice arguments. The original proposal below is retained as design
history.

### Current friction

Local collections and fresh owned returns already receive automatic storage.
But a call passing an `owned[T]` handle transfers it. A helper that only reads
the collection must use a view and the caller may need to construct a
full-length slice explicitly.

### Proposed first slice

When a parameter is declared `view[T]` and an argument is `owned[T]`, allow
the call to construct a read-only full view of that owner automatically.
The owner remains usable after the call. A parameter declared `owned[T]`
continues to consume its argument. Explicit `array.slice(...)` remains the
way to select a subrange; explicit arena parameters and `in` return contracts
remain the way to control provenance.

Proposed call-site form (historical design history; it uses the unimplemented
implicit owned-to-view conversion and predates current `@uses` contract
annotations, so it is not a valid Helio program today):

```helio
import array;
import io;

func total(values: view[int]) -> int {
    var sum = 0;
    for i in 0..values.len { sum += values[i]; }
    sum;
}

func main() {
    val values = array.alloc(3, 7);
    io.println(total(values));
    io.println(values[0]); // the owner remains usable
}
```

### Design gate

- Define exact conversions for owned arrays, including generic and
  length-specialized calls. Do not add an implicit conversion for mutating
  or consuming parameters.
- Preserve the caller's arena identity and all escape checks. A borrowed view
  may not outlive its owner or arena; a function's declared return contract
  must not manufacture a longer lifetime.
- Specify how a borrow interacts with another argument that moves or mutates
  the same owner, argument evaluation order, aliasing, and overload resolution
  if overloads later become available. Reject ambiguous or unsafe calls.
- Decide separately whether buffers need a read-only borrowed interface.
  This first slice covers arrays only.

### Delivery and acceptance

Delegate the signature and call-site design, Stage 0 and hosted checking,
lowering, diagnostics, focused regressions, reference, cookbook, examples, and
feature-matrix updates as one H2 task. Include safe reads, owner reuse,
explicit moves, nested arenas, generic calls, returned views, same-call
move/borrow conflicts, and invalid escapes. Review at deep ownership and
lifetime depth. Existing explicit `view[T]` and `array.slice` behavior must
remain valid.

## H3: Recoverable file I/O and scoped streams

### Current friction

`io.read_file` and `io.file_open_read` trap on ordinary file failures.
Streaming calls expose integer stream IDs, and the programmer must close them
manually. This makes a simple input-processing task both verbose and hard to
recover from safely.

### H3a: Recoverable whole-file operations

**Status:** Implemented. The accepted contract is in [`io.IoError`](../reference/types/io-error.md),
[`io.read_file_result`](../reference/builtins/read-file-result.md),
[`io.write_file_result`](../reference/builtins/write-file-result.md), and
[ADR 0035](../internals/decisions/0035-recoverable-whole-file-io.md). The
original proposal below is retained as design history.

Design qualified, additive APIs for reading and writing whole files with
`result` return types and a typed I/O error. Choose names and error fields
with the actual runtime behavior in view. Keep the current trapping APIs for
programs that intentionally use them. Reuse H1's concise constructors and
propagation where applicable; H3a must still be implementable independently
of H1.

Define failures for bad paths, open/read/write/close errors, partial writes,
and allocation failure. Decide which failures are recoverable and which
remain runtime traps; do not label an operation recoverable if its common I/O
failures still trap. Specify text storage and error payload lifetimes.

Delegate runtime/native bridge, bundled `io` signatures, checked use in all
stages, diagnostics, positive and failure-path tests, reference, cookbook,
examples, and feature-matrix updates as H3a. Acceptance requires a small file
reader to report a missing or unreadable input without a process trap, while
the old API continues to work.

### H3b: Scoped streaming resources

**Status:** Implemented. The accepted contract is in [`stream`](../reference/keywords/stream.md),
[`io.Stream`](../reference/types/io-stream.md), the typed stream builtins, and
[ADR 0037](../internals/decisions/0037-recoverable-scoped-streams.md). The
proposal below is retained as design history. The implementation uses an
opaque move-only `io.Stream`, a scoped `stream read|write|append Expr as name`
expression returning `result[bool, io.IoError]`, close-error precedence with
body-error details preserved in `message`, compile-time rejection of scoped
moves/manual close/cross-scope jumps, and no stream handles in tagged payloads.

Design a typed stream handle and a scoped use form that guarantees exactly one
cleanup attempt on normal completion, early return, `?` propagation, and
loop exits. The form should make a one-file loop easy to read. Keep explicit
open/close for advanced control, but prevent use after close and unsafe
duplication in the scoped API. Avoid leaking raw integer stream IDs into its
public contract.

Resolve close-error precedence before implementation: a close failure must
not disappear silently when the body succeeds or fails. Specify what the
scope returns, how body and close errors are represented, and whether early
exits are permitted before selecting syntax. Check interactions with arena
cleanup and moved owners. Do not imply that an arena can close a file merely
because it releases memory.

Tagged payloads currently exclude `arena_owner` and owner structs. Do not
assume that a move-only stream can be returned inside `result` without
designing and verifying its representation and ownership rules first.

Delegate the accepted resource contract, implementation across runtime and
compiler stages, cleanup-path regressions, diagnostics, reference, cookbook,
examples, and feature-matrix updates as H3b. Review at deep resource and
lifetime depth. Test every scope exit, failed open, failed read/write, failed
close, double close, and attempted use after close.

## P1: Nested tagged match patterns

**Status:** Implemented. The [design record](nested-match-patterns-proposal.md)
and [`match` reference](../reference/keywords/match.md) define recursive
variant patterns with exhaustive, non-overlapping coverage.

H1 reduced construction ceremony, and H3b supplied scoped cleanup. A caller
that needs separate handling of `ok(some(text))`, `ok(none)`, and `err(error)`
can now inspect consecutive `result` and `option` variants in one arm list.
P1 adds no general `defer`: use the existing `stream read|write|append` scope
for automatic close and handle its `result` for open or close failures. When
`err` should propagate unchanged, the existing `?` followed by a `some`/`none`
match remains concise. See
[ADR 0038](decisions/0038-nested-match-patterns.md).

## Verification and handoff for every slice

Before implementation, settle that slice's design gate with concrete valid and
invalid programs. Do not treat the proposed examples here as a specification.
Then require focused regressions and the mandatory `make test`,
`make docs-check`, and `make bootstrap-check` for compiler/runtime changes.
Compare generated C, diagnostics, and native behavior across Stages 0–2.
Update the canonical reference only when behavior exists; update the book,
examples, editor support, capability matrix, and `doc/features.md` as affected.
Record a new ADR for each accepted cross-cutting language or resource decision;
do not rewrite earlier accepted ADRs.

Each delegation should ask DeepSeek to perform root-cause analysis, finalize
the design within the gate, implement and verify one slice, preserve existing
working-tree changes, and return a concise summary of changes, test results,
and unresolved issues. It should not commit or push. Review H1 and H3a at
standard depth and H2 and H3b at deep safety depth, expanding only for a
concrete defect.
