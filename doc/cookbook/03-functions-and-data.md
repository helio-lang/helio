# 03 · Functions and value data

Functions organize a program into typed operations. Arrays and structs are
ordinary value data: assigning them, passing them, or returning them copies
their elements. This chapter covers fixed-size data; runtime-sized buffers
come later with arenas.

## Define and return from functions

Write `func name(parameters) -> result { ... }`. Parameters are typed and
immutable. Omit `-> result` for `void`. A non-void function may use
`return expression;` or end with a correctly typed expression followed by
`;`. A `return;` is for a void function. Functions may call themselves and
may refer to functions declared later in the file.

```helio
import io;

func twice(value: int) -> int {
    value * 2;
}

@uses console
func main() {
    io.println(twice(21));
}
```

```text
42
```

The [function returns example](../examples/functions/explicit_and_final_expression_returns.hlo)
shows explicit returns and an early void return; [fibonacci](../examples/functions/recursive_fibonacci.hlo)
shows recursion.

### Return several values

When a helper computes several small results, put their types in a return
shape. The caller uses a matching pattern to give each result a name. A nested
shape groups related results; `_` discards a result you do not need.

```helio
import io;

func measure(n: int) -> (int, (bool, float)) {
    return (n + 1, (n > 0, 3.5));
}

func forward(n: int) -> (int, (bool, float)) {
    return measure(n);
}

@uses console
func main() {
    val (count, (ready, _)) = forward(4);
    io.println(count);
    io.println(ready);
}
```

```text
5
true
```

`measure` returns three primitive results in a nested shape. `forward`
passes the whole result directly to its caller. The call runs once, and the
pattern names its first two leaves. A multiple return function needs an
explicit `return`; its final expression cannot supply the shape. Return
shapes accept `int`, `float`, `bool`, and `string` leaves, and the nesting must
match at the call site. Try replacing `(count, (ready, _))` with
`(count, ready)` to see the shape error. See the
[multiple return example](../examples/functions/multiple_returns.hlo) and
[reference](../reference/concepts/tuple-assignment.md) for assignment and
placement rules.

A return shape can also include text. The caller supplies storage for returned
string leaves based on how the destructured bindings are used, just as it does
for a scalar string result:

```helio
import io;

func label(n: int) -> (int, string) {
    return (n + 1, "row $n" + "!");
}

func forward(n: int) -> (int, string) {
    return label(n);
}

@uses console
func main() {
    var (last, saved) = (0, "");
    for i in 0..2 {
        val (number, text) = forward(i);
        io.println("$number: $text");
        (last, saved) = forward(i + 10);
    }
    io.println(last);
    io.println(saved);
}
```

```text
1: row 0!
2: row 1!
12
row 11!
```

The two string expressions in `label` build directly in the caller's chosen
destination. `forward` passes that destination along instead of copying the
whole result. In the loop, `text` is printed immediately, so the call can use
that iteration's storage. `saved` is printed after the loop, so calls assigned
to it use the enclosing function's storage. A destructured text leaf can also
be copied into an owned array or retained by a callee; retaining uses fall back
to process storage when their lifetime is unknown. Returning text built inside
an explicit `arena` block is rejected as an escape. An explicit `in arena`
clause still applies only to scalar string or scoped results, not to a tuple
return shape. Run the
[text return shapes example](../examples/functions/text_return_shapes.hlo) for
nested text results, forwarding, wildcards, and caller storage. The
[text tuple assignment example](../examples/basics/tuple_text_assignment.hlo)
shows string leaves in literal declarations and assignments.

### Reuse a function, including from itself

A parameter is the input name declared in a function; an argument is the value
you pass when calling it. Calls have their own local bindings. Recursion is a
function calling itself, with a base case that eventually stops the calls.

```helio
import io;

func factorial(n: int) -> int {
    if n <= 1 { return 1; }
    n * factorial(n - 1);
}

@uses console
func main() {
    io.println(factorial(0));
    io.println(factorial(5));
}
```

```text
1
120
```

For a nonnegative input, `factorial(5)` waits for `factorial(4)`, and so on,
until the base case returns `1`. Multiplications then finish as calls return.
Large inputs may overflow or exhaust the native stack; this teaching example
assumes small nonnegative integers.

### Reuse one function for several types

When a helper only passes a value through, declaring a separate version for
`int`, `string`, and other types repeats the same logic. Put a type parameter
in square brackets after the function name. `T` stands for the type inferred
from the argument at each call:

```helio
import io;

func identity[T](value: T) -> T {
    value;
}

@uses console
func main() {
    io.println(identity(42));
    io.println(identity("hello"));
}
```

```text
42
hello
```

The first call creates an `int` version; the second creates a `string`
version. Both are checked before native compilation. If a type parameter
appears in two parameter positions, both arguments must have exactly the
same type. The compiler can also infer `T` from a fixed array:

```helio
import io;

func first[T](values: [T; 2]) -> T { values[0]; }

@uses console
func main() {
    io.println(first([5, 6]));
    io.println(first(["red", "blue"]));
}
```

```text
5
red
```

`[T]` also accepts different fixed lengths while inferring the element
type. Once you learn about options and results in Chapter 04, you can use
`option[T]` and `result[T, E]` in generic function signatures. Generic type
parameters can appear in returns and local annotations as well. Write type
arguments at a call when you want to choose them yourself. You can give a
trailing type parameter a default:

```helio
import io;

func seven[T = int]() -> T { 7; }
func identity[T](value: T) -> T { value; }

@uses console
func main() {
    io.println(seven());
    io.println(seven[int]());
    io.println(identity[string]("hello"));
}
```

```text
7
7
hello
```

The two `seven` calls both select `int`: the first uses the default, and the
second names it explicitly. `seven` cannot infer `T` from a value because it
takes no arguments. Without the default, its caller would have to write a
type argument. `identity[string]` must receive a string; the explicit type
argument is checked against the value. Defaults apply after inference, so
`identity[T = int]` can still infer `string` from a string argument.

Copyable values and move-only arena owners or owner structs may be passed to
generic functions. Owners transfer to the callee, so the original binding
cannot be read afterward. A function can also take a scoped owned handle or
view as a generic argument when its result does not contain that type. The
handle stays tied to its original arena; an owned handle moves into the call.
Chapter 05 shows this with a complete program. The
[generic functions reference](../reference/concepts/functions-and-calls.md#generic-functions)
has the current limits, and the [example](../examples/functions/generic_identity.hlo)
shows a recursive generic call. As practice, write a `first[T]` function
that accepts two `T` values and returns the first; then try calling it with
two different types and read the compiler diagnostic.

### Follow a type through containers

After Chapter 04 introduces options and results, return here to see how a
generic function can infer a type from inside a container. An option holds
either a value or nothing. A result holds either a value or an error.
The following program uses a two-element array, an option and a result.

```helio
import io;

func first[T](items: [T; 2]) -> T { items[0]; }
func keep_option[T](value: option[T]) -> option[T] { value; }
func keep_result[T](value: result[T, string]) -> result[T, string] { value; }

@uses console
func main() {
    io.println(first([4, 5]));
    val answer = keep_option(tag option[string].some("yes"));
    match answer {
        some(text) { io.println(text); }
        none { io.println("missing"); }
    }
    val outcome = keep_result(tag result[int, string].ok(9));
    match outcome {
        ok(number) { io.println(number); }
        err(reason) { io.println(reason); }
    }
}
```

```text
4
yes
9
```

The first call sees an array of integers and chooses `T = int`. The second
sees `option[string]` and chooses `T = string`. In the third call, only
the success type varies. The error type stays `string`. Each function
returns the same kind of value it receives. Matching the result lets the
caller decide what to print for either case.

## Supply named arguments and defaults

Parameters may have constant defaults. At a call site, give positional
arguments first, then optional named arguments. Names can appear in any order;
the compiler rejects duplicate, unknown, or missing arguments. Explicit
arguments run once in source order, then omitted defaults run in declaration
order. Defaults cannot call a function or capture a parameter or local name.

```helio
import io;

func greeting(name: string = "world", count: int = 1) -> string {
    "hello $name ($count)";
}

@uses console
func main() {
    io.println(greeting());
    io.println(greeting(count: 2, name: "Helio"));
}
```

```text
hello world (1)
hello Helio (2)
```

See the [named argument example](../examples/functions/named_and_default_arguments.hlo)
for evaluation order. Builtins accept positional arguments only.

### Make calls self-explanatory

For a function with several parameters of the same type, named arguments can
prevent confusion. A default is a fallback value used only if that argument
is omitted. Positional and named arguments can also be combined.

```helio
import io;

func rectangle(width: int, height: int = 10) -> int {
    width * height;
}

@uses console
func main() {
    io.println(rectangle(3));
    io.println(rectangle(3, height: 4));
    io.println(rectangle(height: 5, width: 2));
}
```

```text
30
12
10
```

Try omitting `width`, repeating `width`, or supplying an unknown name: the
compiler rejects the call. Defaults are constant expressions, not a place to
run setup code. See [functions and calls](../reference/concepts/functions-and-calls.md).

## Understand fixed-size arrays

An array stores several values of the same type under one name. For example,
three exam marks can be stored in a single `[int; 3]` instead of three
individual `int` bindings.

Read `[T; N]` as an array of `N` elements of type `T`:

| Array type | Meaning | Example literal |
| --- | --- | --- |
| `[int; 3]` | Three integers | `[10, 20, 30]` |
| `[float; 2]` | Two floating-point numbers | `[1.5, 2.5]` |
| `[bool; 2]` | Two boolean values | `[true, false]` |
| `[string; 2]` | Two strings | `["red", "blue"]` |
| `[[int; 2]; 2]` | Two arrays, each containing two integers | `[[1, 2], [3, 4]]` |

The semicolon separates the element type from the length in the type
annotation. Commas separate the actual values in an array literal. The length
is part of the type: `[int; 3]` and `[int; 4]` are different types.

## Create, read, and update arrays

You can annotate the type explicitly or let Helio infer it from the literal.
Use `.len` to find the number of elements, and use square brackets to read or
write one element. Indexing starts at zero, so the valid indices of a
three-element array are `0`, `1`, and `2`. An invalid index stops the program
with a runtime diagnostic.

```helio
import io;

@uses console
func main() {
    var scores: [int; 3] = [3, 4, 5];
    scores[1] = 9;
    for score in scores {
        io.println(score);
    }
    io.println(scores.len);
}
```

```text
3
9
5
3
```

An array declared with `val` cannot have its elements replaced. A `var`
array allows element updates, but its length cannot change. The compiler
rejects a literal with mixed element types or the wrong length. Arrays are
not directly printable; print their elements or format them individually.

### Bounds checking protects memory

For three elements, `scores[3]` is outside the array, even though `3` is its
length. A negative index is invalid too. Bounds checking occurs when you use
an index: Helio stops with a runtime error rather than reading or overwriting
unrelated memory. To handle a possibly invalid index without trapping, check
it first.

```helio
import io;

@uses console
func show_at(values: [int; 3], index: int) {
    if index >= 0 && index < values.len {
        io.println(values[index]);
    } else {
        io.println("outside array");
    }
}

@uses console
func main() {
    val scores = [10, 20, 30];
    show_at(scores, 2);
    show_at(scores, 3);
    show_at(scores, -1);
}
```

```text
30
outside array
outside array
```

If you remove the check, calling `show_at(scores, 3)` traps. In [Chapter 04](04-a-recoverable-errors.md)
you will learn to return `option[int]` instead of printing an error.

## Visit each element directly

When you need the values rather than their positions, use `for value in
collection`. This works on fixed arrays, owned arrays, and views. The
collection expression is evaluated once, each element is bound immutably for
one iteration, and `break` and `continue` work as in the other loops. The
binding is a copy of the element, so changing it is rejected and it does not
change the array.

```helio
import io;

@uses console
func main() {
    val readings = [4, 9, 6, 11];
    var total = 0;
    for reading in readings {
        if reading == 6 { continue; }
        total += reading;
    }
    io.println(total);
    for reading in readings {
        if reading > 10 {
            io.println("too high: $reading");
            break;
        }
    }
}
```

```text
24
too high: 11
```

The first loop skips `6` and adds the remaining readings. The second stops at
`11`. Try assigning `reading = 0;` inside the loop to see the compiler reject
a write to the immutable loop binding. For the exact expression-once,
borrowing, and mutation-conflict rules, see [`for`](../reference/keywords/for.md).
Keep an indexed loop such as `for i in 0..readings.len` when you need both the
index and the value.

## Pass and return arrays in functions

Use exactly the same array type syntax in a parameter or return type as in
a binding. The caller must provide a matching element type and length.

```helio
import io;

func sum(values: [int; 3]) -> int {
    var total = 0;
    for value in values {
        total += value;
    }
    total;
}

func replace_first(values: [int; 3], replacement: int) -> [int; 3] {
    var copy = values;
    copy[0] = replacement;
    copy;
}

@uses console
func main() {
    val numbers = [10, 20, 30];
    val revised = replace_first(numbers, 99);
    io.println(sum(numbers));
    io.println(numbers[0]);
    io.println(revised[0]);
}
```

```text
60
10
99
```

This demonstrates **value semantics**: passing an array to a function or
assigning it to another binding copies its values. Function parameters are
immutable, so `replace_first` creates a mutable copy and returns that copy.
Changing the copy does not change the caller's array. This differs from a
reference-based array in languages such as Java.

When the length is known only at runtime, use the arena-backed buffers and
views introduced in [Chapter 05](05-b-ownership.md). A view is not
an implicit conversion from a fixed array.

## Accept several fixed lengths

Most functions should name the exact array size they need. When the same
algorithm works for any fixed length, write `[T]` in a function parameter.
Helio creates a concrete version of that function for each array shape used by
the program. This keeps `.len`, indexing, and ordinary array-copy behaviour
just as predictable as `[T; N]`; it does not turn the parameter into a view or
runtime-sized collection.

```helio
import io;

func show_total(values: [int]) -> int {
    var total = 0;
    for value in values { total += value; }
    total;
}

@uses console
func main() {
    io.println(show_total([1, 2, 3]));
    io.println(show_total([10, 20, 30, 40]));
}
```

```text
6
100
```

Use `[T]` only for direct function parameters. Local bindings, struct fields,
and return types still use a concrete `[T; N]`. A function called with many
different shapes can add code to the executable, so use this form when its
convenience is worth the extra specializations. The [array reference](../reference/types/arrays.md)
defines the exact matching and specialization rules; run the complete
[length-independent parameter example](../examples/aggregates/length_independent_parameters.hlo)
to see it in practice.

Think of `[int]` as telling the compiler: "the elements must be integers, but
generate a function for each fixed length I actually pass." An invocation with
`[1, 2, 3]` specializes for `[int; 3]` and an invocation with `[10, 20, 30, 40]`
specializes for `[int; 4]`. Calls with the same shape reuse the specialization.
An array of floats is not accepted, and there is no general-purpose generic
type parameter or dynamic collection behind this syntax. The size is known
when code is generated, not passed as an extra runtime length argument.

## Use nested arrays

Think of a two-dimensional array as an array whose elements are themselves
arrays. `grid[1][0]` selects the first element in the second row.

```helio
import io;

@uses console
func main() {
    var grid: [[int; 2]; 3] = [[1, 2], [3, 4], [5, 6]];
    grid[1][0] += 7;
    io.println(grid.len);
    io.println(grid[0].len);
    io.println(grid[1][0]);
}
```

```text
3
2
10
```

For the exact array rules, see [fixed-size arrays](../reference/types/arrays.md)
and the [array example](../examples/aggregates/fixed_arrays_and_value_copies.hlo).

## Model a value with a struct

Arrays group values of one type; structs group related values using named
fields that can have different types. A struct declaration introduces a new
type, which you can then use in variable declarations, parameters, arrays,
and return types.

```helio
import io;

struct Product {
    name: string,
    quantity: int,
    available: bool,
}

@uses console
func main() {
    var item: Product = Product { name: "Notebook", quantity: 2, available: true };
    item.quantity += 1;
    io.println(item.name);
    io.println(item.quantity);
    io.println(item.available);
}
```

```text
Notebook
3
true
```

Use the type name followed by named field initializers to construct a struct,
and use `.` to access a field. Every declared field needs a value. As with
arrays, `val` prevents field updates, and struct assignment and function calls
copy the value.

### Copies are independent values

This is easy to miss if you come from a language where an assignment can
copy a reference to an object. A struct assignment copies its fields. Changing
one copy does not change the other.

```helio
import io;

struct Point { x: int, y: int }

func shifted(point: Point) -> Point {
    var copy = point;
    copy.x += 10;
    copy;
}

@uses console
func main() {
    val original = Point { x: 1, y: 2 };
    val moved_point = shifted(original);
    io.println(original.x);
    io.println(moved_point.x);
}
```

```text
1
11
```

These ordinary structs copy their values. [Chapter 05](05-d-advanced-arenas.md#move-an-arena-with-its-data)
introduces move-only structs for carrying dynamic storage and its owner.

### Make a reusable value struct

A generic struct uses a type parameter for one or more fields. Supply the
actual type in brackets when constructing it. A function can then infer that
type from a boxed value:

```helio
import io;

struct Box[T] { value: T }

func unbox[T](box: Box[T]) -> T { box.value; }

@uses console
func main() {
    val count = Box[int] { value: 12 };
    val color = Box[string] { value: "blue" };
    io.println(unbox(count));
    io.println(unbox(color));
}
```

```text
12
blue
```

`Box[int]` and `Box[string]` are separate value types. Their fields still
copy like those of ordinary structs. Type arguments may include other
copyable generic structs, arrays, options, and results. Define a generic
struct before using it in the same file; public generic structs can be used
through a module name. A bare `Box` is incomplete. A declaration such as
`struct Box[T = int] { value: T }` lets you write `Box[] { value: 12 }` to
use the default. An `arena_owner` type argument makes a concrete generic
struct move-only. A generic field may also hold a scoped handle if it says
`in pool` and the struct has a concrete `pool: arena_owner` field.
[Chapter 05](05-d-advanced-arenas.md#move-an-arena-with-its-data)
explains this ownership rule. See the
[struct rules](../reference/types/structs.md#generic-value-structs) and the
[nested example](../examples/aggregates/generic_value_structs.hlo).
As practice, define `Pair[A, B]` with two fields, then construct
`Pair[int, string]` and read both fields.

## Name fixed choices with an enum

Sometimes a value is one of a small, closed set of choices: a direction, a
connection state, or the kind of token in a compiler. A fieldless `enum`
gives those choices one type, so the checker can reject a misspelled case and
confirm that every case is handled.

Write `enum Name { case1, case2 }`. Commas or semicolons may separate cases,
and a trailing separator is allowed. Select a case with the enum type and a
dot, such as `Mode.read`. Case names are not bare variables: you must write
the type name too. Enum values compare with `==` and `!=`; they do not convert
to numbers or strings. Use `match` with a qualified pattern for every case.
Coverage is checked before the program runs, so leaving out a case is a
compile error.

```helio
import io;

enum Mode {
    read,
    write,
}

func describe(mode: Mode) -> string {
    match mode {
        Mode.read { "reading"; }
        Mode.write { "writing"; }
    };
}

@uses console
func main() {
    val mode = Mode.write;
    io.println(describe(mode));
    io.println(mode == Mode.write);
    io.println(mode != Mode.read);
}
```

```text
writing
true
true
```

`Mode` is a new type; assigning an `int` or another enum to a `Mode` binding
is rejected. `match` treats each qualified case as a distinct pattern and
requires all of them exactly once. Arms may appear in any order. A case
pattern does not take a payload binding, and there is no wildcard arm in this
form. To branch on one case without matching every case, compare with `==` in
an `if` instead. Enums are ordinary copyable values, so they can be stored in
structs, fixed arrays, and `option` or `result` payloads.

Try removing the `Mode.write` arm from the match and read the missing-case
diagnostic. Then add a third case and update the match. See the
[fieldless enums example](../examples/aggregates/fieldless_enums.hlo) and the
[`enum` reference](../reference/keywords/enum.md) for the complete rules,
including public module enums and the generated C99 representation. Payload-
carrying enum variants are not implemented yet.

## Hash supported keys consistently

When a program later needs a lookup table, a key must have a repeatable
equality test and a matching hash. A hash turns a value into an integer
fingerprint so a collection can find a candidate bucket quickly. The bundled
`hash` module provides `hash.key` for the four key types in the map/set
contract: `int`, `bool`, `string`, and fieldless `enum` values.

Import `hash` before the first declaration and call `hash.key(value)` with one
positional argument. Equal values of the same key type always produce the same
deterministic hash, even for strings built in different ways or temporary
strings. Different values may collide, so a hash is never a substitute for
equality.

```helio
import hash;
import io;

enum Mode { read, write }

@uses console
func main() {
    io.println(hash.key(42) == hash.key(21 + 21));
    io.println(hash.key("ab") == hash.key("a" + "b"));
    io.println(hash.key("a\0b") == hash.key("a\0b"));
    io.println(hash.key(Mode.write) == hash.key(Mode.write));
}
```

```text
true
true
true
true
```

Strings are hashed byte for byte with their length, so embedded NUL bytes and
empty strings are ordinary keys; no Unicode normalization or case folding is
applied. `hash.key` evaluates its argument once, borrows it only for the call,
copies no bytes, and returns a plain `int` bit pattern that may be negative.
The value is deterministic across runs, hosts, and compiler stages. It is
pure, so no effect annotation is needed beyond the `console` effect used by
`io.println` in this example.

`float` is deliberately not a key type because `NaN != NaN` and signed zeros
compare equal; arrays, structs, tagged values, and owned or scoped handles are
also rejected before C generation with `map key type must be int, bool,
string, or enum, got ...`. Typed maps use this same key contract; the next
section shows how they store and find values consistently. See
[hash.key](../reference/builtins/hash-key.md), the
[hash library](../reference/concepts/hash-library.md), the
[complete example](../examples/basics/key_hashing.hlo), and the map key
contract in ADR 0063. As practice, compare a value with an equal computed
expression for each key type, and try hashing a `float` to read the
compile-time diagnostic.

## Store keyed values in a typed map

Sometimes you need to associate values with keys instead of using positions
in an array. A typed map, `map[K, V]`, stores unique keys and their values in
insertion order. The bundled `map` module provides the operations, so import
it before the first declaration. Keys can be `int`, `bool`, `string`, or a
fieldless `enum`; values can be any copyable value type other than `void`,
including structs, arrays, options, and strings.

A map is created with `map.new()`. An expected map type from a binding,
parameter, or return annotation supplies the key/value types; you can also
write `map.new[K, V]()` explicitly. `map.set` requires a `var` map binding,
inserts a new key or updates an existing key's value, and returns `true` for a
new key and `false` for an update. `map.get` returns `option[V]`, so a missing
key is handled with `match` instead of trapping. `map.contains`, `map.len`,
`map.remove`, and `map.clear` inspect membership and remove entries.

```helio
import map;
import io;

@uses console
func main() {
    var ages: map[string, int] = map.new();
    io.println(map.set(ages, "Ada", 36));
    io.println(map.set(ages, "Ada", 37));
    map.set(ages, "Lin", 41);
    io.println(map.len(ages));
    io.println(map.contains(ages, "Lin"));
    io.println(map.contains(ages, "Grace"));
    for name in map.keys(ages) { io.println(name); }
    for age in map.values(ages) { io.println(age); }
    match map.get(ages, "Ada") {
        some(age) { io.println(age); }
        none { io.println(-1); }
    }
    io.println(map.remove(ages, "Lin"));
    io.println(map.remove(ages, "Lin"));
    map.clear(ages);
    io.println(map.len(ages));
}
```

```text
true
false
2
true
false
Ada
Lin
37
41
37
true
false
0
```

Notice that updating `"Ada"` kept its first position, so the snapshots print
`Ada` before `Lin`, not `Lin` before `Ada`. `map.remove` preserves the order of the remaining
keys, and reinserting a removed key appends it at the end.

`map.keys` and `map.values` create independent fresh `owned` array snapshots
in insertion order; you iterate them with ordinary `for ... in` loops. Map
handles are move-only and arena-backed like owned arrays, so passing a map to
a user function transfers it, and its stored keys and text-bearing values are
copied into the map's backing arena. A map returned from a function uses
caller-provided storage under the fresh-`owned` result rules, and a map or a
snapshot can instead name an explicit arena, as in `map.new(memory)` or
`map.keys(m, memory)`:

```helio
import map;
import io;

func build() -> map[string, string] {
    var m: map[string, string] = map.new();
    map.set(m, "first", "value " + "one");
    map.set(m, "second", "value " + "two");
    m;
}

@uses console
func main() {
    arena keep {
        var m = build();
        val keys = map.keys(m, keep);
        map.clear(m);
        for key in keys { io.println(key); }
        io.println(map.len(m));
    }
}
```

```text
first
second
0
```

The explicit arena keeps `keys` alive while `keep` is open, and the snapshot
still contains copied strings after `map.clear` changes the map. Wrong key or
value types, unsupported keys such as `float` or structs, mutation through a
`val` binding, indexing a map, and moving a map while using it are rejected
before C generation. Maps currently expose key/value snapshots rather than
direct map iteration; `map[K, V]` type errors and the complete rules are in
the [maps type reference](../reference/types/maps.md) and the
[map library](../reference/concepts/map-library.md), with runnable examples in
[typed maps](../examples/memory/typed_maps.hlo) and
[map storage](../examples/memory/map_storage.hlo). As practice, build a word
counter that uses `map.get` to update counts and then print words with their
counts in `map.keys` insertion order.

## Store unique values in a typed set

When you only need to remember whether a value is present, a typed set,
`set[K]`, stores unique keys in insertion order. It uses the same key rules as
a map: `int`, `bool`, `string`, or a fieldless `enum`. Import the bundled `set`
module and call its operations with the `set.` prefix. Create an empty set with
`set.new()`, using the expected binding type, or write `set.new[K]()` when the
type is not otherwise known.

`set.add` requires a `var` set binding and returns `true` when the key is new
or `false` when it was already present; `set.insert` is an equivalent spelling.
`set.contains` tests membership, `set.len` (or `.len`) reports the number of
members, and `set.remove` and `set.clear` delete one key or every key.
`set.items` returns a fresh `owned[K]` array snapshot in insertion order so you
can visit it with an ordinary `for ... in` loop; `set.values` and `set.to_array`
are equivalent spellings.

```helio
import set;
import io;

@uses console
func main() {
    var tags: set[string] = set.new();
    io.println(set.add(tags, "alpha"));
    io.println(set.add(tags, "beta"));
    io.println(set.add(tags, "alpha"));
    io.println(set.len(tags));
    io.println(set.contains(tags, "beta"));
    io.println(set.remove(tags, "beta"));
    io.println(set.remove(tags, "beta"));
    for tag in set.items(tags) { io.println(tag); }
    set.add(tags, "gamma");
    for tag in set.items(tags) { io.println(tag); }
}
```

```text
true
true
false
2
true
true
false
alpha
alpha
gamma
```

Adding an already-present key keeps its original position, so `set.items`
still prints `alpha` first after the duplicate insert and removal of `beta`.
Re-adding a removed key appends it at the end.

Sets are move-only arena-backed handles just like maps. String keys are copied
into the set's backing arena on insertion, and snapshots are independent of
later set changes. You can allocate a set or its snapshot in an explicit arena
with `set.new(memory)` and `set.items(s, memory)`, or return a fresh set from a
function using caller storage:

```helio
import set;
import io;

func build() -> set[string] {
    var s: set[string] = set.new();
    set.add(s, "first" + "1");
    set.add(s, "second" + "2");
    s;
}

@uses console
func main() {
    arena keep {
        var s = build();
        val items = set.items(s, keep);
        set.clear(s);
        for item in items { io.println(item); }
        io.println(set.len(s));
    }
}
```

```text
first1
second2
0
```

Wrong key types such as `float` or structs, mutation through a `val` binding,
indexing a set, and direct `for` iteration over the set handle are rejected
before C generation; use `set.contains` and iterate over `set.items` snapshots.
The complete rules are in the [sets type reference](../reference/types/sets.md)
and [set library](../reference/concepts/set-library.md), with runnable
examples in [typed sets](../examples/memory/typed_sets.hlo) and
[set storage](../examples/memory/set_storage.hlo). As practice, collect the
distinct words from a list into a set and print them in insertion order.

## Combine arrays and structs

```helio
import io;

struct Point { x: int, y: int }

@uses console
func main() {
    val points: [Point; 2] = [Point { x: 1, y: 2 }, Point { x: 3, y: 4 }];
    io.println(points[1].x);
    io.println(points[1].y);
}
```

```text
3
4
```

Read [struct fields and copies](../examples/aggregates/struct_fields_and_value_copies.hlo)
and [arrays of structs](../examples/aggregates/array_of_structs.hlo) for
complete examples. The [function](../reference/keywords/func.md),
[array](../reference/types/arrays.md), and
[struct](../reference/types/structs.md) pages are the authoritative syntax
references.

### Forward a tuple return

A function can return several primitive values in a nested tuple. Another
function can forward that shape unchanged. Destructuring a call evaluates it
once, even when you bind several leaves.

```helio
import io;

@uses console
func measure(n: int) -> (int, (bool, float)) {
    io.println(n);
    return (n + 1, (n > 0, 3.5));
}
@uses console
func forward(n: int) -> (int, (bool, float)) {
    return measure(n);
}
@uses console
func main() {
    val (count, (positive, _)) = forward(4);
    io.println(count);
    io.println(positive);
}
```

```text
4
5
true
```

The first line comes from inside `measure`. The float is computed and
discarded. Change the call to `forward(0)` and predict all three lines.
Tuples are syntax for multiple results and parallel assignment, not a
first-class value. Return shapes support primitive and string leaves; a
forwarded text result passes the caller's result storage through as well. Use
a struct for named fields or other data.

### Explore generic boundaries

The [explicit defaults example](../examples/functions/generic_explicit_defaults.hlo)
shows a default type, an inferred type and an explicit type argument.
Predict which calls to `seven` choose `int`. A default is used when a
type cannot be inferred. Explicit arguments must agree with the values passed.

Try `choose[string](7, 8)` in that example and read the type mismatch.
The intentionally invalid [generic escape](../../tests/fixtures/diagnostics/generic_escape.hlo)
passes an owned handle to a function that returns its type parameter.
Run `./helio emit-c tests/fixtures/diagnostics/generic_escape.hlo`.
The compiler reports `generic type argument cannot escape its arena` at
the call. Use a concrete arena-associated return when appropriate.
Owned arguments move into a generic call, so the caller cannot
reuse the original binding. See the [owner example](../examples/functions/generic_owner.hlo).
Each concrete type combination creates a specialization. A function is
limited to 128 specializations, so avoid generating unbounded combinations.

## Practice

- Write a function that returns the largest element of an `[int; 3]`.
- Change its parameter to `[int; 4]` and update the caller.
- Create a struct for a student and store two students in an array, then print each with `for student in students`.
- Define an enum for three states, write an exhaustive `match` expression that returns a label for each state, and check the result of comparing two cases.

Next, learn how to represent values that may be absent or operations that
may fail in [Chapter 04](04-a-recoverable-errors.md).

