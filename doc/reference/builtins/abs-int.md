# `math.abs_int` (`math`)

`math.abs_int(x: int) -> int`

`value.abs` and `value.abs()` are equivalent receiver calls on an `int` and
select this operation (on a `float`, `.abs` selects `math.fabs`). Receiver
calls do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns an integer magnitude. The minimum signed 64-bit value traps because
its positive magnitude cannot fit in `int`.

## Example

Measure the magnitude of a signed difference. This prints `7`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.abs_int(-7));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
