# `text.text_byte`

`text.text_byte(value: string, index: int) -> option[int]`

`value.byte(index)`

Safely returns a byte in `0..255` at a zero-based index. It returns `none` for
negative or one-past-end positions and preserves embedded NUL as `0`.

`value.byte(index)` is the concrete receiver form of
`text.text_byte(value, index)`. The receiver may be any string expression and is
evaluated once before the index argument. Arguments are positional only.
Receiver calls require explicit parentheses: `value.byte` without `(index)` is
ordinary field access, not a call. The receiver form does not require
`import text;` and does not make `byte(...)` or `text_byte(...)` available as
unqualified functions. Qualified `text.text_byte(value, index)` still requires
`import text;` and retains the same behavior.

A wrong argument count, a non-`int` index, or a non-string receiver is rejected
before C compilation. Out-of-range indices return `none` at run time. A call
with `.byte(...)` selects this built-in receiver operation; reading a struct
field named `byte` without parentheses remains ordinary field access.

## Example

Index 1 selects the second byte. This prints `66`, the byte value of `B`. An
index of 2 would take the `none` branch.

```helio
import io;

func main() {
    match "AB".byte(1) {
        some(byte) { io.println(byte); }
        none { io.println("outside text"); }
    }
}
```

[Complete example](../../examples/basics/text_inspection_and_parsing.hlo)
[Receiver example](../../examples/basics/parsing_extensions.hlo)
[Text library](../concepts/text-library.md)
