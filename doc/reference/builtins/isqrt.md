# `math.isqrt` (`math`)

`math.isqrt(n: int) -> int`

`value.isqrt` and `value.isqrt()` are equivalent receiver calls on an `int`
and do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns the floor of the nonnegative integer square root. A negative input
traps; the maximum signed input returns `3037000499`.

## Example

Three squared fits within 15, but four squared exceeds it. This prints `3`.

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.isqrt(15));
}
```

[Complete example](../../examples/math/integer_math_helpers.hlo)
