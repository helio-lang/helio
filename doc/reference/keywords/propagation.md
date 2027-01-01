# Fallible propagation: `?`

Postfix `?` unwraps a successful option or result inside a function returning
a compatible tagged type. On `none` or `err`, it returns that failure from the
current function immediately. `? else return value` supplies an explicit
fallback. It is structured control flow, not an exception.

See [fallible propagation](../concepts/fallible-propagation.md) and the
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
