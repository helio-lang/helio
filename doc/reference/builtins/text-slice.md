# `text.text_slice`

`text.text_slice(text: string, start: int, end: int) -> option[string]`

Safely returns the half-open byte interval `[start, end)`. It returns `some`
only for `0 <= start <= end <= text.len`; equal endpoints give `some("")` and
invalid bounds return `none`.

The slice borrows its source locally. An ordinary function returning the
slice can [copy the selected bytes into caller storage](../concepts/string-interpolation.md#returned-text).

## Example

Skip the first byte and stop before byte 4. This prints `ell`. Changing the end to 6 prints `invalid range`.

```helio
import text;
import io;

func main() {
    match text.text_slice("Hello", 1, 4) {
        some(part) { io.println(part); }
        none { io.println("invalid range"); }
    }
}
```

[Complete example](../../examples/basics/text_inspection_and_parsing.hlo)
