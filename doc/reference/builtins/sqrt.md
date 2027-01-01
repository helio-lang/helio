# `math.sqrt` (`math`)

`math.sqrt(x: float) -> float`

`value.sqrt` and `value.sqrt()` are equivalent receiver calls on a `float` and
do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the nonnegative square root through C99 `math.h`. Negative finite
inputs may yield NaN; special-value behaviour follows the platform library.

## Example

Use a floating input for a fractional root. This prints `1.5`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.sqrt(2.25));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
