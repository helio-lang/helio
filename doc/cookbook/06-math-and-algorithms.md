# 06 · Math and algorithms

## Sort and search a small list

This program sorts five integers using insertion sort. Each pass takes the
next value and shifts larger values right until there is room for it.
Binary search then repeatedly halves the remaining range. It requires sorted
input and can return any matching position when values repeat.

```helio
import io;

func find(values: [int; 5], target: int) -> option[int] {
    var low = 0;
    var high = values.len;
    for low < high {
        val mid = low + (high - low) / 2;
        if values[mid] == target { return tag option[int].some(mid); }
        if values[mid] < target { low = mid + 1; }
        else { high = mid; }
    }
    tag option[int].none();
}

@uses console
func main() {
    var values = [5, 2, 2, 4, 1];
    for i in 1..values.len {
        val current = values[i];
        var j = i;
        for j > 0 && values[j - 1] > current {
            values[j] = values[j - 1];
            j -= 1;
        }
        values[j] = current;
    }
    for value in values { io.println(value); }
    match find(values, 4) {
        some(index) { io.println(index); }
        none { io.println("missing"); }
    }
    match find(values, 8) {
        some(index) { io.println(index); }
        none { io.println("missing"); }
    }
}
```

```text
1
2
2
4
5
3
missing
```

The search interval includes `low` and excludes `high`. When they meet,
the interval is empty and the function returns `none`. The loop condition
uses short-circuit evaluation to avoid reading index -1 during sorting.
Trace the array after the first two passes. Try searching an empty interval
by setting both bounds to zero.

## Calculate basic statistics

**Trace a search.** In the sorted list `[1, 2, 2, 4, 5]`, searching for
4 first checks index 2, whose value is 2. The remaining interval starts at
3. Its midpoint is 4, whose value is 5. The next midpoint is 3, where
the search finds 4. Try tracing a search for 2. Either duplicate can match.

For a nonempty list, the mean is the sum divided by the number of values.
Use floats for the division when you need a fractional answer. This example
uses small values so the integer sum fits in the signed range.

```helio
import math;
import io;

@uses console
func main() {
    val values = [2, 4, 6, 8];
    var total = 0;
    for value in values { total += value; }
    io.println(total);
    io.println(math.to_float(total) / math.to_float(values.len));
}
```

```text
20
5
```

Before computing a mean for a growable collection, check its length for
zero. Large integer sums can overflow and trap. Floating-point values have
limited precision, so a mean may be rounded. As practice, change the last
value to 9 and predict the mean.

Place `import math;` before the first declaration to use the math library. Call its functions with `math.`, as with the path library. It exposes Helio helpers such as `abs_int`, `gcd`, `lcm`, `isqrt`, and `clamp_int`, plus float helpers and the C99 functions `sqrt`, `floor`, `ceil`, `round`, `sin`, `cos`, and `pow`. `math.PI` and `math.E` are floats. Use the module prefix for every library function and constant. Global conversion calls have also been removed: write `math.to_int` and `math.to_float`.

Helio has no implicit numeric conversion: C math functions require floats, so write `math.sqrt(81.0)`, not `math.sqrt(81)`. Integer helpers trap on overflow; `isqrt` traps on a negative value. C math edge behavior follows the platform library.

Single-receiver math operations also have zero-argument receiver forms that need no import: `x.sqrt`, `x.floor`, `x.ceil`, `x.round`, `x.sin`, `x.cos` on floats, `n.abs`, `n.isqrt` on integers, `x.abs` on floats, and `x.to_int`/`n.to_float` for conversions. For example, `9.isqrt` is `3` and `(-2.5).abs` is `2.5`. Parentheses are optional (`9.isqrt()` is the same), the receiver is evaluated once, and `.abs` selects integer or floating-point magnitude from the receiver type. See [call zero-argument receivers](04-b-io.md#call-zero-argument-receivers) for the full built-in set; qualified `math.` calls remain available.

## Choose integer helpers for exact whole numbers

Named arguments make the bounds of a clamp clear. In
[`named_arguments_in_math.hlo`](../examples/math/named_arguments_in_math.hlo),
`math.clamp_int(x, low: 0, high: 20)` limits the value to that interval.
Run the example and predict the result when `x` is negative. The
[numeric conversion and bitwise example](../examples/basics/numeric_conversions_and_bitwise.hlo)
also shows how truncation and bit shifts differ from ordinary division.

The math module is optional: importing it makes the library names available
in the source file. Use these integer helpers when a computation represents
whole quantities rather than fractional measurements.

| Helper | Purpose |
| --- | --- |
| `math.abs_int(n)` | Magnitude of an integer |
| `math.min_int(a, b)`, `math.max_int(a, b)` | Smaller or larger of two integers |
| `math.clamp_int(value, low, high)` | Restrict a value to a range |
| `math.gcd(a, b)`, `math.lcm(a, b)` | Greatest common divisor and least common multiple |
| `math.isqrt(n)` | Floor of the square root of a nonnegative integer |

```helio
import io;

import math;

@uses console
func main() {
    io.println(math.abs_int(-7));
    io.println(math.min_int(7, -4));
    io.println(math.max_int(7, -4));
    io.println(math.clamp_int(26, low: 0, high: 20));
    io.println(math.gcd(42, 18));
    io.println(math.lcm(42, 18));
    io.println(math.isqrt(50));
}
```

```text
7
-4
7
20
6
126
7
```

`math.isqrt(50)` is `7` because 7 squared is 49 while 8 squared is 64. `gcd`
finds the largest positive divisor shared by the two nonzero inputs shown,
while `lcm` finds their smallest positive common multiple. Integer operations
can overflow even if their inputs are legal integers, and `clamp_int` expects
valid ordered bounds. The [math reference](../reference/concepts/math-library.md)
links to precise edge cases for every helper.

## Work with fractional measurements

Floating-point operations are useful for geometry, averages, and approximate
real-valued calculations. They are not interchangeable with integer math.
The `floor`, `ceil`, and `round` functions return floats, even when the
printed result looks like a whole number.

| Function or constant | Purpose |
| --- | --- |
| `math.fabs(x)`, `math.clamp_float(x, low, high)` | Magnitude and bounded float value |
| `math.floor(x)`, `math.ceil(x)`, `math.round(x)` | Round down, up, or to nearest (ties away from zero) |
| `math.sqrt(x)`, `math.pow(x, y)` | Square root and power |
| `math.sin(x)`, `math.cos(x)` | Trigonometric functions with angles in radians |
| `PI`, `E` | Mathematical constants of type `float` |

```helio
import io;

import math;

@uses console
func main() {
    val radius = 2.0;
    val area = math.PI * radius * radius;
    io.println("area between 12 and 13: ${area > 12.0 && area < 13.0}");
    io.println(math.fabs(-2.5));
    io.println(math.clamp_float(1.25, low: 0.0, high: 1.0));
    io.println(math.floor(-2.25));
    io.println(math.ceil(-2.25));
    io.println(math.round(-2.5));
    io.println(math.sqrt(81.0));
    io.println(math.pow(2.0, 8.0));
    io.println(math.sin(0.0));
    io.println(math.cos(math.PI));
    io.println(math.E > 2.0 && math.E < 3.0);
}
```

```text
area between 12 and 13: true
2.5
1
-3
-2
-3
9
256
0
-1
true
```

Notice that rounding a negative number down is not the same as truncating
toward zero. Floating-point arithmetic is approximate and can produce special
values depending on the operation and platform. For a floating result,
choose float operands (`2.0`, not `2`) or explicitly convert an integer with
`math.to_float(value)`. Use `math.to_int(value)` to truncate a float toward zero; it traps if
the result cannot fit in `int`. Numeric text parsing in
[Chapter 04](04-b-io.md) is a different operation. Bitwise integer
work uses `~`, `&`, `^`, `|`, `<<`, and `>>`; see the
[operator reference](../reference/concepts/expressions-and-operators.md).

## Pack a shipment and schedule deliveries

A shop ordered 26 boxes, has 20 in stock and needs to reserve two for
returns. Use `min_int` to cap the shipment at the available stock.
Use `max_int` to keep the shortage at zero if you have extra stock.
When both limits matter, `clamp_int` keeps a request inside a range.

```helio
import io;

import math;

@uses console
func main() {
    val order = 26;
    val stock = 20;
    io.println(math.min_int(order, stock));
    io.println(math.max_int(order - stock, 0));
    io.println(math.clamp_int(order, 0, stock - 2));
    io.println(math.abs_int(stock - order));
    io.println(math.gcd(18, 24));
    io.println(math.lcm(4, 6));
    io.println(math.isqrt(stock));
}
```

```text
20
6
18
6
6
12
4
```

- Reserving two boxes leaves 18 available. `abs_int` measures the size of the discrepancy even when stock exceeds demand. It loses the sign, so use the shortage formula to decide how much to reorder.
- For lots of 18 and 24, `gcd` gives the largest equal pack size that divides both lots exactly. For deliveries every four and six days starting today, `lcm` gives the next shared delivery day.
- To display 20 boxes in a square, `isqrt` gives four per side. Five per side would need 25 boxes.

## Estimate materials for a floor

A rectangular floor measures 3 by 4 metres. Calculate the diagonal with
the Pythagorean theorem. One carton covers 2.5 square metres. The area
divided by coverage tells you how many cartons you would use if you
could buy part of a carton.

```helio
import io;

import math;

@uses console
func main() {
    val width = 3.0;
    val depth = 4.0;
    io.println(math.sqrt(math.pow(width, 2.0) + math.pow(depth, 2.0)));
    val cartons = width * depth / 2.5;
    io.println(math.floor(cartons));
    io.println(math.round(cartons));
    io.println(math.ceil(cartons));
    io.println(math.fabs(width - 3.25));
    io.println(math.clamp_float(13.0 / (width * depth), 0.0, 1.0));
}
```

```text
5
4
5
5
0.25
1
```

- `pow` squares each length. `sqrt` turns the sum of squares into a length of five metres.
- Of the 4.8 cartons needed, `floor` counts four full cartons used. `round` gives a rough estimate. Buy `math.ceil(cartons)` so you always have enough. Try coverage of 2.9 to see where the estimate falls short.
- `fabs` measures the gap between the plan and a measured width of 3.25 metres. `clamp_float` keeps the displayed completion fraction at 1 even if someone records 13 square metres for a 12-square-metre job.

## Locate a point on a circle

For a point six units from the centre, `cos` gives the horizontal fraction
of the radius and `sin` gives the vertical fraction. Measure the angle
counterclockwise from the positive horizontal axis. Convert degrees to
radians by multiplying by `PI / 180.0`.

```helio
import io;

import math;

@uses console
func main() {
    val angle = 90.0 * math.PI / 180.0;
    io.println(math.round(6.0 * math.cos(angle)));
    io.println(math.round(6.0 * math.sin(angle)));
}
```

```text
0
6
```

A quarter turn places the point directly above the centre. Floating-point
approximations can leave a tiny horizontal component. Round only for
display and keep the original coordinates for further calculations.

## Put the pieces together: test for primality

A prime is an integer greater than one with no positive divisors except
one and itself. Rather than dividing by every smaller number, test possible
divisors up to the integer square root. If a number has a factor larger than
its square root, it also has a factor no larger than that square root.

```helio
import io;

import math;

func is_prime(n: int) -> bool {
    if n < 2 { return false; }
    for divisor in 2..(math.isqrt(n) + 1) {
        if n % divisor == 0 { return false; }
    }
    true;
}

@uses console
func main() {
    for number in 10..20 {
        if is_prime(number) { io.println(number); }
    }
}
```

```text
11
13
17
19
```

The range excludes its end, so adding one includes `math.isqrt(n)`. The remainder
operator tells us whether the divisor divides exactly. `return false;` stops
the helper immediately, while the final `true;` is returned only after the
loop finds no factor. This combines iteration, conditionals, early returns,
and integer arithmetic.

For many primes, an arena-backed boolean buffer is useful: the
[sieve example](../examples/algorithms/sieve_of_eratosthenes.hlo) marks
multiples as composite and prints the unmarked values. Its arena owns the
runtime-sized buffer for the duration of the computation.

Run [integer helpers](../examples/math/integer_math_helpers.hlo) and [floating-point math](../examples/math/float_math_and_constants.hlo) for the full inventory. The [primality](../examples/algorithms/primality_by_trial_division.hlo) and [sieve](../examples/algorithms/sieve_of_eratosthenes.hlo) programs combine loops, checked arithmetic, arenas, and views in complete algorithms.

## Practice

- Change the stock to 30 and compare shortage with absolute difference.
- Find a coverage where rounding to the nearest carton leaves the floor unfinished.
- Predict the coordinates for zero degrees and check them.

- Find the integer square root of 100 and 101 and compare the results.
- Use `clamp_float` to limit a fraction to the interval from 0.0 to 1.0.
- Print all primes below 100, then compare the trial division and sieve approaches.
