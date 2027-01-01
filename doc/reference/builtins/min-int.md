# `math.min_int` (`math`)

`math.min_int(a: int, b: int) -> int`

Returns the smaller operand. Equal values return the second operand, which has
the same value.

## Example

Limit a batch to the eight items available. This prints `8`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.min_int(12, 8));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
