# ADR 0033: Contextual option and result constructors

**Status:** Accepted

## Context

Explicit `tag` constructors are unambiguous but repeat the full tagged type in
ordinary success and failure paths. The H1 design gate in the
[human ergonomics plan](../human-ergonomics-plan.md) asked for concise
constructors only where one expected tagged type is known, with explicit
diagnostics, preserved ownership and lifetime rules, and safe name-collision
handling.

## Decision

Accept context-typed `some(value)`, `none()`, `ok(value)`, and `err(value)` as
sugar that elaborates to the existing tagged AST and checking rules. Expected
types flow from function results, typed bindings, call parameters, assignments,
struct fields, array literal destinations, conditional expression branches,
tag payloads, and `? else return` fallbacks. Nested constructors receive the
expected payload type recursively.

A user-defined function named `some`, `none`, `ok`, or `err` always keeps its
ordinary call meaning; explicit `tag` remains the unambiguous form everywhere.
Without a known tagged expected type the compiler rejects the call and points
to the explicit `tag` spelling. Default parameter expressions remain explicit
or ambiguous like any other constant without expected-type propagation.

Payload evaluation occurs once, and payload type checks, moves, scoped-lifetime
escape checks, propagation compatibility, code generation, and C layout are
shared with explicit `tag`. No implicit conversion, exception path, or new
runtime representation is introduced.

## Consequences

Ordinary error code is shorter without weakening safety checks. Both C seed and
hosted compiler paths resolve the same contexts and diagnostics. The public
contract lives in the
[contextual constructors reference](../../reference/concepts/contextual-constructors.md).
The separate one-branch `match` shorthand considered by H1 was not added
because exhaustive matching remains clear and no concrete pain beyond nested
construction required it.
