# `math.ceil` (`math`)

`math.ceil(x: float) -> float`

`value.ceil` and `value.ceil()` are equivalent receiver calls on a `float` and
do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the least integral-valued float no smaller than `x`; it rounds toward
positive infinity. IEEE special-value behaviour follows the platform library.

## Example

Rounding upward moves a negative number toward zero. This prints `-2`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.ceil(-2.3));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
