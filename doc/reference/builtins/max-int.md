# `math.max_int` (`math`)

`math.max_int(a: int, b: int) -> int`

Returns the larger operand. Equal values return the second operand, which has
the same value.

## Example

Keep a remaining count from dropping below zero. This prints `0`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.max_int(-3, 0));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
