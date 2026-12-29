# Text library

`import text;` exposes `text.text_byte`, `text.text_slice`, `text.parse_int`,
and `text.parse_float`. There are no global aliases.

```helio
import text;
import io;
func main() {
    match text.parse_int("42") {
        some(value) { io.println(value); }
        none { io.println("Invalid number"); }
    }
}
```

This prints `42`. These calls return options for invalid input or bounds.
Slicing retains the source string's storage lifetime. See
[byte access](../builtins/text-byte.md), [slicing](../builtins/text-slice.md),
[integer parsing](../builtins/parse-int.md), and
[float parsing](../builtins/parse-float.md).

String parsing receivers such as `"42".parse_int()` remain language-supported
syntax and do not require `import text;`. This exception does not make the
unqualified function `parse_int(...)` available. Numeric conversions use
`math.to_int` and `math.to_float`, not text parsing.

[Complete example](../../examples/memory/qualified-libraries.hlo).
