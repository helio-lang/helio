# `option[T]`

Represents a present value (`some`) or absence (`none`). Construct it with
`tag option[T].some(value)` or `tag option[T].none()`, or with
[contextual `some(value)`/`none()`](../concepts/contextual-constructors.md)
where one expected option type is known. Inspect it exhaustively with
[`match`](match.md). See [recoverable errors](../concepts/recoverable-errors.md).

## Example

The constructor wraps an integer. Only the `some` branch can read it. This prints `7`. Replace the initializer with `tag option[int].none()` to print `missing`.

```helio
import io;

@uses console
func main() {
    val item = tag option[int].some(7);
    match item {
        some(n) { io.println(n); }
        none { io.println("missing"); }
    }
}
```

[Complete example](../../examples/recoverable-errors/option_value_or_absence.hlo)
