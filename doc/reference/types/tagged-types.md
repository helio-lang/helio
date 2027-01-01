# Options and results

| Type | Variants | Example variant construction |
| --- | --- | --- |
| `option[T]` | `some(T)` or `none` | `tag option[int].some(42)`, `tag option[int].none()`; contextual `some(42)`, `none()` |
| `result[T, E]` | `ok(T)` or `err(E)` | `tag result[int, string].ok(42)`, `tag result[int, string].err("invalid")`; contextual `ok(42)`, `err("invalid")` |

The payload type `T` describes the success or present value, and `E` describes
the error value. Payloads exclude `void`, `arena`, [arena_owner](arena-owner.md), and [`io.Stream`](io-stream.md). Tagged types also exclude [owner structs](structs.md#move-only-owner-structs). They can contain
ordinary values or scoped types subject to ordinary ownership and lifetime
checking; tagged types can also nest. They are not implicit nullable types.

Construct variants explicitly with [`tag`](../keywords/tag.md) or with
[contextual constructors](../concepts/contextual-constructors.md) where one
expected tagged type is known. Inspect them with exhaustive
[`match`](../keywords/match.md), and use
[postfix `?`](../keywords/propagation.md) to propagate a compatible failure.

## Examples

- [Optional value or absence](../../examples/recoverable-errors/option_value_or_absence.hlo)
- [Result success and error](../../examples/recoverable-errors/result_success_and_error.hlo)
- [Nested tags and scoped payloads](../../examples/recoverable-errors/nested_tags_and_scoped_payloads.hlo)
- [Contextual constructors](../../examples/recoverable-errors/contextual_constructors.hlo)

## Example

A failed [parse_int](../builtins/parse-int.md) gives `none`. Here the function adds a reason for the caller. Passing `"bad"` prints `expected an integer`. Passing `"0"` prints `0` because zero is a valid success.

```helio
import text;
import io;

func number(text: string) -> result[int, string] {
    match text.parse_int(text) {
        some(n) { return tag result[int, string].ok(n); }
        none { return tag result[int, string].err("expected an integer"); }
    }
}

@uses console
func main() {
    match number("bad") {
        ok(n) { io.println(n); }
        err(reason) { io.println(reason); }
    }
}
```
