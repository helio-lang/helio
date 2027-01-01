# Semantic analysis

`compiler/checker.hlo` contains the hosted semantic traversal, `compiler/semantics.hlo` owns the Helio semantic/layout helpers, and `compiler/bridge.hlo` owns the hosted checker bridge state and callbacks over the model graph. `compiler/model.hlo` owns authoritative records, layout, graph/string/handle storage, and parser/checker runtime state; `runtime/helio_host.h` supplies only narrow validated model-context marshalling and field/span/string/array primitives. Stage 0 keeps compact C records and seed helpers only for its bootstrap-only subset. No semantic policy remains in hosted C.

## Responsibilities

The checker resolves names in lexical scope, creates/checks bindings, tracks mutability and moves, validates operators and expression types, checks statements and result paths, resolves calls (including named arguments and defaults), validates interpolation, and applies arena escape/provenance rules. It selects array specializations before emission. Call arguments use exact parameter types without implicit owned-to-view conversion; a direct owned array argument to a view parameter is rejected with a diagnostic suggesting `array.slice(...)`. `array.slice(source)` checks the full-view form with single source evaluation, and explicit slice arguments track active same-call borrows on owned symbols to reject later moves or array mutations. `compiler/semantics.hlo` interns types and checks predicates/equality, creates concrete generic specializations and clones their bodies/parameters, snapshots move state through request-graph records, carries hosted borrow frames in `Program` graph fields, validates declarations/layout/owner fields/lifetimes, discovers and validates the entry point, resolves names/receivers/enums/nested match patterns, and runs the text/collection placement analysis. Hosted bridge handles are typed, generation-tagged identities stored and validated by Helio model functions in the request graph arena; `compiler/model.hlo` supplies `CheckContext`, the parser value records, the graph arena lifecycle, and the handle registry across callbacks. Hosted bridge helpers access records through narrow model primitives over the Helio-owned graph; layout, construction/mutation, links, spans, strings, `Program` collections, runtime state, and handles are authoritative in `compiler/model.hlo`, with allocation/copy policy in `compiler/context.hlo` (SH1–SH5 complete).

`CheckContext` carries the current result type, function, loop state, scope depth,
loop depth, active stream-scope depth, and nearest loop's stream depth. The
seed checker mirrors these fields. Stream scopes declare an immutable
move-only `io.Stream` binding marked as scope-owned, reject copying/moving or
manual close, reject early exits unless the enclosing function returns
`result[..., io.IoError]`, reject `break`/`continue` that would leave the
scope, and reject discarded scope results (bare expressions, block tails,
branch results, and wildcard bindings) before code generation. The C checker
helpers expose the same stream type/result and symbol queries to the hosted
checker. Scope snapshots are supplied as an innermost-first name list for hosted lookup; do not treat this bridge representation as a public name-resolution algorithm.

After the ordinary body checks complete, the hosted checker runs the
function effect pass over every non-template body. Function records carry
declared `@uses` and `@provides` masks; the effective contract is their union.
The pass reports a call whose callee contract is not a subset of the caller's
effective contract, and it requires `filesystem` for each `stream` scope
because the scope opens and closes implicitly. Effects propagate through
ordinary specialization because specialization copies the function record,
through local and bundled imports because calls resolve to the shared function
record, and through recursion because declarations are complete before the
pass. The seed validates annotation syntax, duplicate/unknown names,
provider trust, and native effect agreement when loading the annotated
compiler/stdlib sources, but transitive body checking remains a hosted pass to
keep Stage 0 bootstrap-only; the Stage 1 -> Stage 2 fixpoint verifies that the
hosted compiler accepts its own contracts.

After type layout, the Helio placement planner selects eligible result signatures
and traces text uses back to producers. The hosted `native_text_use`
policy classifies builtin arguments. The C seed retains an equivalent policy
for the bootstrap-only Stage 0 seed; `tests/placement.sh` verifies identical
reports and emitted C across hosted Stages 1–2, and bootstrap verifies Stage 0–2
compiler C agreement.
See the [memory model](memory-model.md) for placement and fallback rules.

## Key invariants

- A use resolves to the nearest binding and `val` is never assigned.
- Every call must cover the callee's effective effect contract, `stream`
  scopes require `filesystem`, and only bundled trusted libraries may provide
  effects; user `@provides` and relative bundled imports are rejected.
- Types are exact except for deliberately supported open-array acceptance.
- Call binding detects positional/named ordering errors, duplicate or unknown names, missing parameters, and default type errors before C emission.
- `break` and `continue` require loop context and cannot cross an active stream
  scope; function returns must agree with the declared result.
- Typed stream handles are move-only and excluded from tagged payloads,
  arrays, and struct fields; explicit `io.stream_close` consumes the handle so
  use after close and double close are compile-time errors. Scoped stream
  results must be bound, matched, returned, or propagated with `?`, never
  discarded.
- A moved `owned[T]` cannot be read again. Views are read-only aliases.
  Owned arrays are not converted implicitly to views at call arguments; pass an
  explicit `array.slice(...)` view. Explicit slice arguments borrow the owned
  source during the rest of the enclosing call, so later same-call moves or
  mutations of that owner are rejected. Direct `for value in collection`
  iteration evaluates the collection once, declares an immutable element
  binding, and borrows a named fixed or owned collection for the whole loop.
  A direct `array.slice(...)` collection expression traces through its source
  and borrows a named owned or fixed owner for the loop body, while a named
  view alias stays an independent read-only window. Mutation or moves during
  the loop are rejected while read-only overlaps are allowed. Noncopyable
  element collections are rejected rather than copied or moved.
- Scoped data cannot escape to a shallower target; a scoped function result must name an appropriate `in` arena parameter.
- `arena.relocate(inner, outer)` consumes an active inner arena capability, re-homes
  scoped provenance to its direct enclosing owner, and rejects subsequent
  source use before C emission.

Semantic errors are reported through the common diagnostic route and must prevent `cc` invocation. Add both a positive behavior case and the smallest span-checked rejection to `tests/suite.sh` when changing a checker rule. Consult the user-facing [concept reference](../reference/concepts/README.md) for contracts; do not let this implementation page become a competing specification.
