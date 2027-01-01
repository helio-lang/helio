# ADR 0057: Compile-time function effect contracts

**Status** — Proposed. No implementation or public language contract is accepted
yet. See the [design and migration plan](../effect-contracts-proposal.md).

## Context

Imports expose names but do not describe whether a function interacts with the
outside world. Helio's I/O module contains operations with external effects,
while modules such as `path` and `text` contain pure computations. Requiring
capabilities for every imported module would add unnecessary annotations.
Function-level contracts could make external dependencies visible and detect
unintended effects during refactoring.

## Proposed decision

- Use `@uses effect_a, effect_b` on ordinary functions to declare the effects
  they may exercise. An unannotated function declares no effects.
- Use `@provides effect` for effect sources in the Helio runtime and bundled
  standard library only. Reject user-defined `@provides` declarations at
  compile time. Determine trust from compiler-resolved provenance.
- Include provided effects in the callable contract. Check each call against
  the caller's declared set, transitively through function boundaries, across
  modules and for recursion. Allow a declared set to be larger than the set
  actually used. Do not let library wrappers hide effects of their bodies.
- Enforce contracts at compile time before C emission. Add no runtime checks,
  service injection, handlers or capability objects. Imports alone have no
  effect. Entry points obey the same rules as other functions.

## Consequences

Function signatures expose external dependencies and changes can be caught in
callers during compilation. The system requires a trusted inventory of native
effects and may cause substantial annotation churn in the standard library and
self-hosted compiler. It does not prove general purity, prevent arbitrary
behavior of trusted native code, or provide runtime isolation.

## Open decisions and acceptance

Resolve effect name declaration and scoping, the initial native effect inventory,
combined `@provides` and `@uses` for library wrappers, and rules for defaults,
generics and future callable values. Evaluate migration cost before accepting
the implementation. Preserve Stage 0 bootstrap scope, hosted fixpoint and
existing safety checks. Acceptance requires positive and negative tests,
actionable diagnostics and the project verification gates described in the plan.
