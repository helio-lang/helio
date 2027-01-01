# ADR 0060: C99 backend output quality

**Status** — Proposed. Not accepted or implemented. Tracked as CG1 at
suggested priority 17, after TH1 and before T3. This proposal does not change
the v1.0.0 release gate.

## Context

The hosted compiler emits C99 through `compiler/codegen_c.hlo`, with a
corresponding Stage 0 seed traversal in `stage0/codegen.c`. The example
`doc/examples/math/float_math_and_constants.hlo` currently emits about 410
lines on the reviewed checkout. Imports bring in unused functions and types,
temporary names depend on earlier functions, and checked arithmetic embeds
absolute paths in diagnostic strings. Some discarded assignments and
temporary initializers also add noise.

The existing self-hosting contract requires matching compiler C across
Stages 0–2 and hosted parity for fixtures, diagnostics and native behavior.
Output changes must update the relevant expectations together.

## Proposed decision

1. Mark reachable functions and required types after checking, starting from
   `main` and any explicitly retained external entry points. Follow resolved
   calls, specializations and type dependencies, including recursive cycles.
   Filter declarations, definitions and type emission in both backends.
   Ordinary `pub` module visibility should not automatically retain every
   imported function. Define the external export contract before implementing
   additional roots.
2. Derive C identifiers from stable module identity, declaration name and
   concrete generic arguments. Apply this to types, functions and enum
   constants. Specify collision-free encoding and preserve native ABI names.
3. Reset temporary numbering at each function boundary. Emit in a stable
   order independent of hash-table iteration or allocation order.
4. Add an explicit path-stripping build option and ensure release builds
   omit developer directory layouts from compiler-generated diagnostic strings.
   Retain line, column, source excerpt and caret information using logical
   project-relative and bundled-module paths. Keep source lookup unchanged.
5. Retain checked integer arithmetic by default. Consider eliminating checks
   only when safety is proven or existing failure behavior is otherwise
   preserved. A possible `@unchecked` annotation needs a separate language
   and safety decision before adoption.
6. Avoid reading discarded assignment results after stores. Keep necessary
   unused-value suppression and side effects. Omit zero initialization only
   when all paths assign before any read.

## Open questions and risks

- Decide how externally retained entry points are declared. Public module
  visibility and native bindings have distinct purposes.
- Define canonical module identities for local imports, bundled modules and
  generic instantiations without incorporating absolute host paths.
- Signed C overflow and invalid division or remainder can cause undefined
  behavior. `abs_int` and `gcd` can encounter an unrepresentable positive
  result; `lcm` can overflow. A blanket unchecked annotation would change
  existing trapping behavior. Assess safe internal operations individually.
- The sample's E comparison uses floating-point values and does not exercise
  integer check elimination. Its size is a useful observation, and the
  under-100-line goal remains aspirational with existing float lowering.

## Consequences and verification

The proposed pass adds compiler bookkeeping and requires coordinated seed and
hosted changes. Smaller translation units and stable names should improve
inspection and reduce unrelated output changes. Keep float code generation,
the runtime API and the arena model unchanged.

Before implementation, settle export, naming and path policies. Verify
reachability through recursion, generics and aggregate types; collision
handling; deterministic output across repeated runs and unrelated edits;
path stripping; checked arithmetic boundary failures; and initialization
across branches and loops. Compile generated C with `-std=c99 -Wall -Wextra`.
Run `make test`, `make docs-check` and `make bootstrap-check`, preserving
the existing bootstrap and host-shim contracts.
