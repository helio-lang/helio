# `text.slice`

`text.slice(value: string, start: int, end: int) -> option[string]`

`value.slice(start, end)`

Safely returns the half-open byte interval `[start, end)`. It returns `some`
only for `0 <= start <= end <= value.len`; equal endpoints give `some("")` and
invalid bounds return `none`.

`value.slice(start, end)` is the concrete receiver form of
`text.slice(value, start, end)`. The receiver may be any string expression
and is evaluated once before the explicit arguments, which run left to right and
are positional only. Receiver calls require explicit parentheses:
`value.slice` without `(start, end)` is ordinary field access, not a call. The
receiver form does not require `import text;` and does not make unqualified
`slice(...)` available. Qualified `text.slice(value, start, end)` requires
`import text;` and retains the same behavior. A local binding named `text`
still works as a receiver; the two-argument receiver form and three-argument
qualified form remain distinct. Without a local binding named `array`,
`array.slice(source)` and `array.slice(source, start, end)` remain qualified
array-library calls; collection receiver migration is not included. A local
binding named `array` acts as a string receiver, except that an imported local
module with that basename keeps qualified-call precedence.

A wrong argument count, a non-`int` bound, or a non-string receiver is rejected
before C compilation. Invalid bounds return `none` at run time. A call with
`.slice(...)` selects this built-in receiver operation; reading a struct field
named `slice` without parentheses remains ordinary field access.

The slice borrows its source locally. Provenance follows the receiver
expression: an ordinary function returning the slice can
[copy the selected bytes into caller storage](../concepts/string-interpolation.md#returned-text).

## Example

Skip the first byte and stop before byte 4. This prints `ell`. Changing the end to 6 prints `invalid range`.

```helio
import io;

@uses console
func main() {
    match "Hello".slice(1, 4) {
        some(part) { io.println(part); }
        none { io.println("invalid range"); }
    }
}
```

[Complete example](../../examples/basics/text_inspection_and_parsing.hlo)
[Receiver example](../../examples/basics/parsing_extensions.hlo)
[Text library](../concepts/text-library.md)
