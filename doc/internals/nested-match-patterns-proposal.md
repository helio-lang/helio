# Nested tagged match patterns

**Status:** Implemented. The accepted contract is documented in the
[`match` reference](../reference/keywords/match.md). This design adds only
recursive tagged patterns; stream cleanup continues to use the existing
[`stream` scope](../reference/keywords/stream.md).

## Problem and scope

`io.stream_read_line(input)` returns `result[option[string], io.IoError]`.
Handling its three outcomes separately currently requires a `match` inside
the `ok` arm. Allow match arms to inspect consecutive `result` and `option`
variants in one pattern. This proposal changes match patterns only. It does
not add a general `defer` statement or change stream ownership: the existing
[`stream` scope](../reference/keywords/stream.md) already closes its handle
on normal completion and early return or `?`, and its result reports open and
close failures.

## Accepted form

```text
MatchArm       := VariantPattern Block
VariantPattern := some(PayloadPattern) | none
                | ok(PayloadPattern) | err(PayloadPattern)
PayloadPattern := name | VariantPattern
```

The outer pattern must be a variant of the matched value. A nested variant is
valid only when its containing payload has the corresponding `option` or
`result` type. `name` binds the entire payload at that point; `none` has no
payload. This first slice adds neither wildcards, guards, tuple/struct
destructuring, nor alternate patterns. Existing one-level arms remain valid.

For example, the following program uses the accepted form:

```helio
import io;

@uses console, filesystem
func print_lines(path: string) -> result[bool, io.IoError] {
    stream read path as input {
        for true {
            match io.stream_read_line(input) {
                ok(some(text)) { io.println(text); }
                ok(none) { break; }
                err(error) { return err(error); }
            }
        }
    }?;
    ok(true);
}

@uses console, filesystem
func main() {
    match print_lines("./demos/stream_read.hlo") {
        ok(done) {}
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

The `stream read` result is propagated with `?`, so failed opens and closes
also reach `main`. If a read error returns from inside the scope, the
existing close-error precedence applies. When every read error should simply
propagate, the already-supported `match io.stream_read_line(input)?` with
`some` and `none` arms remains the shorter form.

## Matching rules

- Evaluate the match subject once. Inspect only the active variant at each
  level; a nested pattern does not evaluate a new expression.
- Require exhaustive, non-overlapping coverage of the tagged-value tree.
  For `result[option[T], E]`, `ok(some(x))`, `ok(none)`, and `err(e)` cover all
  outcomes. `ok(inner)` covers both `ok` outcomes, so combining it with
  `ok(none)` or `ok(some(x))` is an overlap error. Missing either nested `ok`
  outcome is an exhaustiveness error. Arm order does not change coverage.
- Check each constructor against its payload type. Reject `ok(some(x))` when
  the `ok` payload is not an `option`, and reject payload parentheses on
  `none`. Bind a name only within its arm block, with the type and lifetime
  of the payload at that depth.
- Preserve the current match result-type rules, move tracking, and scoped
  escape checks. Matching a value containing an owned handle still consumes
  that value; nested inspection must not copy or expose an inactive payload.
  A nested match does not extend the lifetime of a payload binding.
- Diagnose missing branches, overlapping arms, invalid variants, and type
  mismatches before C generation, with a span on the relevant pattern.
  Exhaustiveness errors report the missing path (`match pattern is not
  exhaustive: missing ok(none)`), overlap errors report `overlapping match
  pattern`, and one-level duplicate arms keep `duplicate match case`.

## Implementation and verification

Stage 0 and the hosted parser represent nested payload patterns as recursive
pattern nodes hanging from each arm. The checker validates the tagged-value
tree recursively, rejects overlaps pairwise, and proves exhaustion branch by
branch before C generation. C99 lowering compiles the validated tree into
nested tag branches over a single frozen subject, binding only the active
payload at each level. Move snapshots merge across every continuing arm, and
text/ownership flow planning visits nested payload bindings.

The focused regression script `tests/nested-match.sh` covers nested
`result[option[T], E]` and `option[result[T, E]]`, deeper nesting, one-level
compatibility, single subject evaluation, payload binding types and scopes,
match expressions, moves, scoped escapes, stream integration, and negative
cases for missing nested branches, overlaps, wrong constructor types, and
malformed payload syntax. `make test` passes 553 cases plus book checks,
`make docs-check` passes 129 reference pages, and `make bootstrap-check`
passes 528 cases per stage with Stage 0–2 C, diagnostics, and behavior parity.
The normative reference, cookbook, runnable example
`doc/examples/recoverable-errors/nested_match_patterns.hlo`, editor grammar,
feature checklist, capability matrix, and ADR 0038 record the implemented
behavior.
