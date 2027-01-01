# Fallible propagation

Use postfix [`?`](../keywords/propagation.md) inside a compatible option/result
function to return a failure immediately. Use `? else return value` when the
caller supplies the fallback result. The fallback is checked with the enclosing
function's expected result type, so it accepts
[contextual constructors](contextual-constructors.md) such as `err("...")` or
`none()`. See the
[runnable example](../../examples/recoverable-errors/fallible_early_return.hlo).

## Example

The `?` unwraps `some(n)` or returns `none` from `label` immediately. With `"12"` this prints `item 12`. With `"x"` the function skips the interpolation and `main` prints `invalid`.

```helio
import text;
import io;

func label(text: string) -> option[string] {
    val n = text.parse_int(text)?;
    tag option[string].some("item $n");
}

@uses console
func main() {
    match label("12") {
        some(name) { io.println(name); }
        none { io.println("invalid"); }
    }
}
```
