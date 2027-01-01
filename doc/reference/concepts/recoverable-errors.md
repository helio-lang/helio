# Recoverable errors

Use `option[T]` for absence and `result[T, E]` for success or a reasoned
failure. Construct variants with explicit `tag` or, where the expected type is
known, the concise [contextual constructors](contextual-constructors.md)
`some(value)`, `none()`, `ok(value)`, and `err(value)`. Handle every variant
with `match`. This makes ordinary expected failures explicit in a function's
type instead of using exceptions.

An explicit `? else return` fallback follows the same [fresh owned result
rules](arenas-and-lifetimes.md#returning-fresh-owned-collections) as other
returns. An error propagated by `?` cannot carry an automatic collection
or its slice out of a function. A scoped error payload requires proof
of the declared arena association.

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

[Complete example](../../examples/recoverable-errors/fallible_early_return.hlo)

The same function can use contextual constructors when an expected type is
known:

```helio
import text;
import io;

func number(text: string) -> result[int, string] {
    val n = text.parse_int(text)? else return err("expected an integer");
    ok(n);
}
```

The contextual form produces the same checked payloads and `result` type as
the explicit `tag` version above. See
[contextual constructors](contextual-constructors.md) for the complete expected
contexts and collision rule.
