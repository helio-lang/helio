# `match`

Exhaustively handles an `option[T]`, a `result[T, E]`, or a fieldless
[`enum`](enum.md), including nested tagged payloads.

## Syntax

```text
MatchArm       := VariantPattern Block | EnumPattern Block
VariantPattern := some(PayloadPattern) | none
                | ok(PayloadPattern) | err(PayloadPattern)
PayloadPattern := name | VariantPattern
EnumPattern    := EnumType "." Case
```

A single-level arm such as `some(name)`, `none`, `ok(name)`, or `err(name)`
remains valid. A nested arm inspects consecutive tagged payloads in one arm,
for example `ok(some(name))`, `ok(none)`, or `some(ok(name))`.

## Evaluation and coverage

- Helio evaluates the expression after `match` once. Each level inspects only
  the active variant of the value at that level; a nested pattern never
  evaluates a new expression.
- The outer pattern must be a variant of the matched `option` or `result`.
  When the matched type is a fieldless enum, each arm must name a case as
  `EnumType.case`; enum arms cannot have payload bindings or parentheses. A
  nested variant pattern is valid only when the containing payload has the
  matching `option` or `result` type. A payload `name` binds the entire payload
  at that depth, and `none` has no payload.
- A bare `none` in a payload position is a nested `none` variant when that
  payload's type is `option`, and a payload binding named `none` otherwise.
  For example, `ok(none)` matches the inner `none` of
  `result[option[T], E]`, but binds the `string` payload of `ok("text")` in
  `result[string, E]` to a variable named `none`; `err(none)` and
  `some(none)` follow the same rule. Because the name is reserved as the
  nested variant beside an `option` payload, bind an `option` payload to a
  different name, such as `ok(value)`.
- Enum coverage must include every declared case exactly once, in any order.
  Missing cases report `match pattern is not exhaustive: missing Mode.write`;
  repeated cases report `duplicate match case`; a case from another enum
  reports `enum case belongs to B, not A`. Bare case names and wildcards are
  rejected for enums.
- Coverage must be exhaustive and non-overlapping over the whole tagged-value
  tree. For `result[option[T], E]`, `ok(some(x))`, `ok(none)`, and `err(e)`
  cover all outcomes. Missing either nested `ok` outcome is an exhaustiveness
  error. `ok(inner)` covers both `ok` outcomes, so combining it with
  `ok(none)` or `ok(some(x))` is an overlap error. Arm order does not change
  coverage.
- Each constructor is checked against its payload type before C generation.
  `ok(some(x))` is rejected when the `ok` payload is not an `option`, and
  payload parentheses on `none` are rejected.
- This form adds neither wildcards, guards, tuple or struct destructuring, nor
  alternate patterns.

## Types, scope, and ownership

Only the arm's block sees its payload binding. A nested binding has the type
and lifetime of the payload at that depth, and a payload binding is not
visible in sibling arms or after the match. A value-producing match requires
matching result types on arms that reach its join, exactly as for a one-level
match.

Matching a value containing an owned handle still consumes that value, and
nested inspection neither copies nor exposes an inactive payload. Move
tracking and scoped escape checks apply to nested bindings normally; a nested
match does not extend a payload binding's lifetime. If any arm that can
continue past the match moves an outer owned binding, that binding is moved
after the match; moves in arms that return, break, or continue do not
contribute to the join. A stream-scoped result still requires the existing
`stream` scope for automatic close; nested match does not change stream
ownership or add a defer statement.

## Diagnostics

Exhaustiveness, overlap, variant validity, and payload type errors are
reported before C generation with a span on the relevant pattern. Examples
include `match pattern is not exhaustive: missing ok(none)`, `overlapping
match pattern`, `duplicate match case`, `pattern requires a payload binding`,
`pattern does not accept a payload binding`, and `invalid variant 'some' for
int`.

## Example

```helio
import io;

func describe(value: result[option[int], string]) -> string {
    match value {
        ok(some(number)) { "reading: $number"; }
        ok(none) { "no reading"; }
        err(reason) { "error: $reason"; }
    };
}

@uses console
func main() {
    io.println(describe(tag result[option[int], string].ok(tag option[int].some(7))));
    io.println(describe(tag result[option[int], string].ok(tag option[int].none())));
    io.println(describe(tag result[option[int], string].err("sensor unavailable")));
}
```

This prints `reading: 7`, `no reading`, and `error: sensor unavailable`.
When every `err` outcome should propagate unchanged, `match operation()?` with
`some` and `none` arms remains the shorter form; see
[recoverable errors](../concepts/recoverable-errors.md) and
[fallible propagation](propagation.md).

See the [nested match patterns example](../../examples/recoverable-errors/nested_match_patterns.hlo)
and the [nested tags example](../../examples/recoverable-errors/nested_tags_and_scoped_payloads.hlo).
