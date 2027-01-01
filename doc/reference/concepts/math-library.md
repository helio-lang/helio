# Math library

Write `import math;` before the first declaration to access the bundled
mathematical functions and the floating-point constants `math.PI` and `math.E`.
Like `import path;`, the standard form uses a module prefix: `math.sqrt(4.0)`.
Unqualified library calls and constants are rejected. Numeric conversions are `math.to_int(float_value)` and `math.to_float(int_value)`; global `int(...)` and `float(...)` calls have been removed. Primitive type names and `int.min_value`, `int.max_value`, `float.min_value`, and `float.max_value` are unchanged.

Function declarations still share the compiler's reserved-name checks: importing
math rejects a user function with the same name as a math helper. Qualification
does not yet provide independent declaration namespaces for colliding functions.

Integer helpers and `clamp_float` are implemented in Helio in
[stdlib/math.hlo](../../../stdlib/math.hlo). The transcendental and other
floating-point functions use C99 `math.h`, including its behavior for
infinity, NaN, and signed zero. The single-receiver operations also have
parenthesis-free receiver forms that need no import: `n.abs`, `n.isqrt`,
`x.to_int`, `x.to_float`, `x.sqrt`, `x.floor`, `x.ceil`, `x.round`, `x.sin`,
`x.cos`, and the optional empty-parentheses spellings of each. Receiver
`.abs` selects `abs_int` for an `int` receiver and `fabs` for a `float`
receiver; see [receiver calls](functions-and-calls.md#receiver-calls). Qualified
forms such as `math.sqrt(4.0)` still require `import math;`. See the
[builtin index](../builtins/README.md#import-math) for individual contracts.

When linking emitted C manually, include the runtime headers and put `-lm`
after the source or object files:

```sh
./helio emit-c doc/examples/math/named_arguments_in_math.hlo > /tmp/helio-math.c
cc -std=c99 -I runtime /tmp/helio-math.c -o /tmp/helio-math -lm
```

Examples: [integer helpers](../../examples/math/integer_math_helpers.hlo),
[float functions and constants](../../examples/math/float_math_and_constants.hlo),
[named arguments and defaults](../../examples/math/named_arguments_in_math.hlo).

## Example

The import supplies both `math.PI` and `math.cos`. A half turn gives `-1`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.cos(math.PI));
}
```
