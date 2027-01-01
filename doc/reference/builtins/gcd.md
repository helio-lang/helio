# `math.gcd` (`math`)

`math.gcd(a: int, b: int) -> int`

Returns the nonnegative greatest common divisor. `math.gcd(0, 0)` is zero; signs do
not affect the result. A result that cannot fit in `int` traps.

## Example

The largest equal group size that divides both counts is six. This prints `6`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.gcd(18, 24));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
