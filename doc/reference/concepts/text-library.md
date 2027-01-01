# Text library

`import text;` exposes `text.byte`, `text.slice`, `text.parse_int`,
and `text.parse_float`. There are no global aliases.

```helio
import text;
import io;
@uses console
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

Built-in receiver calls are also language syntax:

- `"AB".byte(1)` is equivalent to `text.byte("AB", 1)`.
- `"Hello".slice(1, 4)` is equivalent to `text.slice("Hello", 1, 4)`.
- `"42".parse_int`, `"42".parse_int()`, and `"4.5".parse_float` select the
  parsing forms described on their reference pages.

The byte and slice receiver forms require explicit parentheses and do not
require `import text;`. Receiver expressions are evaluated once, before their
explicit arguments. These built-in forms do not make unqualified `byte`,
`slice`, `parse_int`, or `parse_float` functions available. The qualified
library functions remain available after `import text;`. A local binding named
`text` still works as a receiver: one explicit argument to `byte(...)` or two
to `slice(...)` selects the receiver form, while `text.byte(value, index)` and
`text.slice(value, start, end)` with module arity remain qualified calls. A
local binding named `array` also works as a string receiver; without such a
binding, `array.slice(...)` remains the qualified array-library call for full
views and subranges. Numeric
conversions use `math.to_int` and `math.to_float`, not text parsing.

Built-in zero-argument receivers such as `value.parse_int`, array `.capacity`/
`.pop`, buffer `.len`/`.capacity`/`.string`/`.clear`/`.pop`, and numeric
`.to_int`/`.to_float`/`.abs`/`.isqrt`/`.sqrt`/`.floor`/`.ceil`/`.round`/
`.sin`/`.cos` also accept empty parentheses and are described in
[receiver calls](functions-and-calls.md#receiver-calls). User-defined extension
declarations, explicit-argument collection receiver forms, chaining, and
consuming receivers are still planned. See
[extension functions](../../features.md#extensions).

[Complete example](../../examples/memory/qualified-libraries.hlo).
