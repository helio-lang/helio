# `text.parse_float`

`text.parse_float(text: string) -> option[float]`

`value.parse_float` and `value.parse_float()` are equivalent zero-argument
receiver calls. Both return `option[float]` and preserve the behavior of
`text.parse_float(value)`. Here `value` is a string expression; receiver forms
do not require an import. The receiver is evaluated once; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls). These forms
are built-in receiver syntax; user-defined extensions are still planned.
The qualified `text.parse_float(value)` call requires `import text;`. For other receivers, `.parse_float` selects this builtin even if a struct or module defines
a member named `parse_float`; avoid that member name until general extension
resolution is implemented.

Parses complete C99 decimal floating syntax. Empty text, whitespace, embedded
NUL, trailing data, non-finite results, overflow, and underflow return `none`.

## Example

Use [`match`](../keywords/match.md) to get the `float` before multiplying it. The exponent in `"1.25e2"` means multiply by 100. A unit suffix makes the entire input invalid.

This prints `250` and then `invalid number` on separate lines.

```helio
import text;
import io;

@uses console
func show(text: string) {
    match text.parse_float(text) {
        some(value) { io.println(value * 2.0); }
        none { io.println("invalid number"); }
    }
}

@uses console
func main() {
    show("1.25e2");
    show("1.25kg");
}
```

[Complete example](../../examples/basics/text_inspection_and_parsing.hlo)
[Receiver forms](../../examples/basics/parsing_extensions.hlo)
