# `math.abs_int` (`math`)

`math.abs_int(x: int) -> int`

Returns an integer magnitude. The minimum signed 64-bit value traps because
its positive magnitude cannot fit in `int`.

## Example

Measure the magnitude of a signed difference. This prints `7`.

```helio
import io;

import math;

func main() {
    io.println(math.abs_int(-7));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
