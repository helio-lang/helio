# `math.cos` (`math`)

`math.cos(x: float) -> float`

`value.cos` and `value.cos()` are equivalent receiver calls on a `float` and
do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the cosine of an angle in radians through C99 `math.h`. Precision and
special-value behaviour follow the platform library.

## Example

A half turn is π radians. This prints `-1`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.cos(math.PI));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
