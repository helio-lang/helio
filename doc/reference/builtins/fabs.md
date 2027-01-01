# `math.fabs` (`math`)

`math.fabs(x: float) -> float`

`value.abs` and `value.abs()` are equivalent receiver calls on a `float` and
select this operation (on an `int`, `.abs` selects `math.abs_int`). Receiver
calls do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns floating-point absolute value through C99 `math.h`. It turns negative
zero into positive zero; NaN remains NaN on supported platforms.

## Example

Use this for a floating-point distance from zero. This prints `1.25`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.fabs(-1.25));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
