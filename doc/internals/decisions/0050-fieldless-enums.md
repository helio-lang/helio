# ADR 0050: Fieldless enums

**Status:** Accepted; C99 identifier naming superseded by [ADR 0060](0060-c99-backend-output-quality.md).

## Context

The compiler still represents tokens, AST node kinds, type kinds, and other
closed choices with integer constants or parallel naming tables. Those
representations permit invalid combinations, need duplicate coverage checks,
and give diagnostics only integer values. Payload-bearing algebraic variants
are already served by `option` and `result`; a smaller feature is needed for
finite named choices.

## Decision

Add fieldless `enum` declarations, syntax, checking, match coverage, and C99
lowering:

- `enum Name { case1, case2 }` declares a non-generic, distinct named value
  type with one or more unique case names, optionally exported with `pub`.
  Commas or semicolons separate cases and a trailing separator is allowed.
- Cases are accessed through the enum type: `Name.case`, and
  `module.Name.case` for a public enum from a local module. Bare case names
  are not introduced into expression or pattern scope. Case access is a
  constant expression, so it also works in parameter defaults.
- Enum values are copyable scalar values. `==` and `!=` require both operands
  to have the same enum type. Ordering, arithmetic, bitwise operations, unary
  operators, implicit conversions, printing, and interpolation are rejected.
  Enum values store in structs, fixed arrays, owned arrays, options, results,
  and generic value types.
- `match` over an enum requires qualified case arms covering every case
  exactly once, in any order. Missing cases, duplicate cases, cases from a
  different enum, bare patterns, payload bindings, and wildcards are rejected
  before C generation. Match remains usable as a statement or expression.
- Generated C99 uses `typedef enum { H_ENUM_<type-id>_<case> = <ordinal>, ... }
  h_enum_<type-id>;` with zero-based declaration ordinals. Exhaustive enum
  matches lower to ordered `if` / `else if` / `else` comparisons so the final
  arm needs no runtime failure path and strict warning settings stay clean.
- Stage 0 seed parser/checker and hosted parser/checker share the type kind
  value, case resolution, pattern validation, and codegen representation.
  Existing `Type`/`Field` model records are reused without new layout fields:
  enum cases live in the `Field` list by name, and `T_ENUM` is appended to the
  type-kind ABI.

## Consequences

The language now has an explicit closed-choice type with exhaustive handling
and no runtime overhead beyond a C enum value. Compiler-kind migration can use
enums without changing the model graph ABI. Payload-bearing variants remain a
separate design question and are not implied by this decision.

The canonical contract is [`enum`](../../reference/keywords/enum.md) and
[`match`](../../reference/keywords/match.md).
