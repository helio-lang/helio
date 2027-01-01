# `math.round` (`math`)

`math.round(x: float) -> float`

`value.round` and `value.round()` are equivalent receiver calls on a `float`
and do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the nearest integral-valued float, with halfway values rounded away
from zero. The result remains a `float`.

## Example

The negative tie rounds away from zero. This prints `-3`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.round(-2.5));
}
```

[Complete example](../../examples/math/float_math_and_constants.hlo)
