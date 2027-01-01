# `math.floor` (`math`)

`math.floor(x: float) -> float`

`value.floor` and `value.floor()` are equivalent receiver calls on a `float`
and do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the greatest integral-valued float no larger than `x`; it rounds toward
negative infinity. IEEE special-value behaviour follows the platform library.

## Example

Rounding downward moves a negative number away from zero. This prints `-3`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.floor(-2.3));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
