# `result[T, E]`

Represents a success (`ok`) or failure (`err`) carrying a value. Construct it
with `tag result[T, E].ok(value)` or `.err(reason)`, or with
[contextual `ok(value)`/`err(reason)`](../concepts/contextual-constructors.md)
where one expected result type is known. Inspect it exhaustively with
[`match`](match.md). See [recoverable errors](../concepts/recoverable-errors.md).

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
