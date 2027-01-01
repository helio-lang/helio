# `math.pow` (`math`)

`math.pow(base: float, exponent: float) -> float`

Raises `base` to `exponent` through C99 `math.h`. Domain and overflow behavior,
including NaN and infinity, follow the platform library rather than Helio traps.

## Example

The base comes first and the exponent second. This prints `8`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.pow(2.0, 3.0));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
