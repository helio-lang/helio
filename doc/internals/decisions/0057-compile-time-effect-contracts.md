# ADR 0057: Compile-time function effect contracts

**Status** — Accepted and implemented (FX1/FX2). See the
[design, review and migration record](../effect-contracts-proposal.md) and the
[canonical reference](../../reference/concepts/effect-contracts.md).

## Context

Imports expose names but do not describe whether a function interacts with the
outside world. Helio's I/O module contains operations with external effects,
while modules such as `path` and `text` contain pure computations. Requiring
capabilities for every imported module would add unnecessary annotations.
Function-level contracts could make external dependencies visible and detect
unintended effects during refactoring.

## Decision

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

## Resolved decisions

- Effect names are fixed built-in identifiers in the catalog `console`,
  `filesystem`, `process`, and `clock`; future candidates are unknown until
  adopted. Annotations are comma-separated, order-independent lists before
  declaration modifiers, at most one `@uses` and one `@provides` per function.
- Trusted provider identity is a compiler-owned module flag set only for
  canonical bundled imports; relative imports to bundled paths, user sources,
  imported user modules, lookalike paths, and symlinks cannot provide effects.
  Native declarations use `@provides` only and must match the runtime binding
  contract.
- A bundled wrapper may combine `@provides` and `@uses`; its effective contract
  is their union and its body must fit that union. Callers see the union.
- Defaults remain constant and effect-free; generic specializations copy the
  template contract; implicit `stream` scopes require `filesystem`; entry
  points including `main` follow the same subset check. Callable values are
  pending and will require the same contract propagation.
- Stage 0 parses/validates annotations, trust, and native contracts for
  bootstrap; hosted Stages 1–2 perform transitive body checking. FX1/FX2
  verified `make test`, `make docs-check`, and `make bootstrap-check` with
  full Stage 0–2 byte-identical compiler C and hosted fixpoint parity.
