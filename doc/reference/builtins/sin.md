# `math.sin` (`math`)

`math.sin(x: float) -> float`

`value.sin` and `value.sin()` are equivalent receiver calls on a `float` and
do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the sine of an angle in radians through C99 `math.h`. Precision and
special-value behaviour follow the platform library.

## Example

A quarter turn is π/2 radians. This prints `1`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.sin(math.PI / 2.0));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
