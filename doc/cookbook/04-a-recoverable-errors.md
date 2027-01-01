# 04A · Recoverable errors

Use tagged values to represent missing data and operations that can fail.

## Represent an expected absence or failure

Not every operation can produce a useful value. Instead of using a special
integer such as `-1` to signal failure, Helio provides two tagged types:

| Type | Possible values | When to use it |
| --- | --- | --- |
| `option[T]` | `some(T)` or `none` | A value might not exist. |
| `result[T, E]` | `ok(T)` or `err(E)` | An operation succeeds or gives a reason for failure. |

`T` is the type of the useful value. `E` is the type of the error, for example
a `string` describing the problem. `none` is a variant of an option, not a
general-purpose null value. Construct variants with `tag`, then use `match`
to handle both possibilities. The payload binding is available inside its arm.

```helio
import io;

func lookup(index: int) -> option[string] {
    val names = ["Ada", "Grace"];
    if index < 0 || index >= names.len {
        return tag option[string].none();
    }
    tag option[string].some(names[index]);
}

@uses console
func main() {
    val found: option[string] = lookup(1);
    match found {
        some(name) { io.println(name); }
        none { io.println("not found"); }
    }
}
```

```text
Grace
```

### Choose `option` or `result`

An option answers "is there a value?" A result answers "did this operation
succeed, and if not, why?" Both are ordinary typed values. The *tag* is the
variant name; the *payload* is the value carried by that variant. Neither is
a thrown exception. `match` exposes the payload only in the applicable arm.

The following function may divide two integers, or return a message explaining
why it cannot. `match` can be an expression as well as a statement, just like
the `if` expressions you learned in Chapter 02.

```helio
import io;

func divide(a: int, b: int) -> result[int, string] {
    if b == 0 {
        return tag result[int, string].err("division by zero");
    }
    tag result[int, string].ok(a / b);
}

func describe(value: result[int, string]) -> string {
    match value {
        ok(number) { "answer: $number"; }
        err(reason) { "error: $reason"; }
    };
}

@uses console
func main() {
    io.println(describe(divide(12, 3)));
    io.println(describe(divide(12, 0)));
}
```

```text
answer: 4
error: division by zero
```

The `match` is *exhaustive*: it handles every variant of the supplied type.
The compiler rejects a missing `err` or `ok` arm, missing `some` or `none`,
and wrong payload types. For a value-producing match, the arms that continue
must produce the same type. This means a caller cannot accidentally read a
success payload from an error or an absent option. The divide example handles
zero explicitly; signed integer overflow remains a checked runtime trap.

### Represent more than two possible states

Sometimes a successful operation still might not yield data. A sensor query,
for example, could succeed with a measurement, succeed with no reading, or fail
because the sensor is unavailable. Use `result[option[int], string]`: the
inner option describes the reading, while the outer result describes whether
the query succeeded.

```helio
import io;

@uses console
func show(reading: result[option[int], string]) {
    match reading {
        ok(optional) {
            match optional {
                some(value) { io.println("reading: $value"); }
                none { io.println("no reading"); }
            }
        }
        err(message) { io.println(message); }
    }
}

@uses console
func main() {
    show(tag result[option[int], string].ok(tag option[int].some(7)));
    show(tag result[option[int], string].ok(tag option[int].none()));
    show(tag result[option[int], string].err("sensor unavailable"));
}
```

```text
reading: 7
no reading
sensor unavailable
```

The outer match checks success versus failure. Only the success arm has an
option payload, so that is where the inner match belongs. The [nested tag example](../examples/recoverable-errors/nested_tags_and_scoped_payloads.hlo)
also shows arena-backed payloads, which you will learn about in Chapter 05.

### Match nested outcomes in one arm list

When a nested value has a separate action for each leaf outcome, one `match`
can inspect both levels directly. A nested pattern is an ordinary variant
pattern used where a payload binding would otherwise appear. This program
writes the three outcomes of `result[option[int], string]` as three arms:

```helio
import io;

func classify(reading: result[option[int], string]) -> string {
    match reading {
        ok(some(value)) { "reading: $value"; }
        ok(none) { "no reading"; }
        err(message) { "error: $message"; }
    };
}

@uses console
func main() {
    io.println(classify(tag result[option[int], string].ok(tag option[int].some(7))));
    io.println(classify(tag result[option[int], string].ok(tag option[int].none())));
    io.println(classify(tag result[option[int], string].err("sensor unavailable")));
}
```

```text
reading: 7
no reading
error: sensor unavailable
```

`ok(some(value))` checks the outer `ok`, then inspects its option payload for
`some`, and binds `value` to the inner integer. `ok(none)` matches the same
outer `ok` with no reading. The match is exhaustive only when it covers the
whole tagged-value tree: leaving out `ok(none)` (or `ok(some(...))`) is an
exhaustiveness error, and arm order does not change coverage.

A name binds the entire payload at that depth. For example, `ok(inner)` covers
both `ok` outcomes, so combining it with `ok(none)` or `ok(some(value))` is an
overlap error. Nesting works in either direction. Here an `option` contains a
`result`:

```helio
import io;

@uses console
func report(value: option[result[int, string]]) {
    match value {
        some(ok(number)) { io.println("number: $number"); }
        some(err(reason)) { io.println("failed: $reason"); }
        none { io.println("nothing"); }
    }
}

@uses console
func main() {
    report(tag option[result[int, string]].some(tag result[int, string].ok(3)));
    report(tag option[result[int, string]].some(tag result[int, string].err("bad")));
    report(tag option[result[int, string]].none());
}
```

```text
number: 3
failed: bad
nothing
```

Deeper chains follow the same rules. Each constructor is checked against the
payload type at that position, so `ok(some(x))` is rejected if the `ok`
payload is not an `option`, and `none` never accepts parentheses. Only the
active variant is inspected, and the subject expression is evaluated once.
Each binding exists only inside its arm block and has the payload's type and
lifetime. Matching a value containing an owned handle still consumes it; the
[Nested match patterns example](../examples/recoverable-errors/nested_match_patterns.hlo)
shows deeper nesting including `result[option[result[...]]]`.

The [optional lookup](../examples/recoverable-errors/option_value_or_absence.hlo)
and [result example](../examples/recoverable-errors/result_success_and_error.hlo)
are useful starting points.

## Use context-typed constructors

Repeating `tag result[int, string]` every time soon becomes noisy. When the
compiler already knows which tagged type an expression must have, you can use
the shorter constructors `some(value)`, `none()`, `ok(value)`, and
`err(value)`. The expected type is the type required by that position: a
function result, a typed binding, a call parameter, an assignment target, a
struct field, an array element, or the fallback of `? else return`. When an
`if` or `match` supplies a value for one of those positions, each value branch
receives that expected type. The `if` branches in `choose` below both use its
`result[int, string]` return type; value branches of a `match` work the same
way.

The following program uses those contexts. Notice that the inner `some(9)`
learns its type from the outer `ok(...)`, which learns it from the typed
binding.

```helio
import io;

struct Box { value: option[int] }

func maybe(value: option[int]) -> int {
    match value { some(n) { n; } none { -1; } };
}

func classify(value: result[int, string]) -> string {
    match value { ok(n) { "ok $n"; } err(reason) { "err $reason"; } };
}

func choose(flag: bool) -> result[int, string] {
    if flag { ok(1); } else { err("no"); };
}

@uses console
func main() {
    val direct: option[int] = some(7);
    val absent: option[int] = none();
    val box = Box { value: some(5) };
    var chosen: option[int] = none();
    chosen = some(8);
    val list: [option[int]; 2] = [some(1), none()];
    io.println(maybe(direct));
    io.println(maybe(absent));
    io.println(maybe(box.value));
    io.println(maybe(chosen));
    io.println(maybe(list[0]));
    io.println(classify(ok(4)));
    io.println(classify(choose(true)));
    io.println(classify(choose(false)));
    val nested: result[option[int], string] = ok(some(9));
    match nested {
        ok(inner) { io.println(maybe(inner)); }
        err(reason) { io.println(reason); }
    }
}
```

```text
7
-1
5
8
1
ok 4
ok 1
err no
9
```

The constructor and its payload are checked exactly as if you had written
`tag`. The payload is evaluated once, an owned payload still moves, and a
scoped payload still cannot escape its arena. An untyped binding such as
`val value = ok(1);` has no expected type, so the compiler reports an error
that points to the explicit `tag` form. Explicit `tag` remains available
everywhere, including default parameter values and cases where a user-defined
function has the same name as a variant. A user function named `ok`, `err`,
`some`, or `none` always keeps its ordinary call meaning; use `tag` when both
exist in one program. A generic parameter such as `T` alone is not enough
context: `wrap(some(1))` cannot infer `T` from the constructor. Supply an
explicit type argument, as in `wrap[option[int]](some(1))`, or use an explicit
`tag` value. In a `match`, bare `none` is a pattern for an existing value;
`none()` is a call that constructs a new value.

## Return failures early with `?`

When a helper only continues on success, postfix `?` unwraps `some` or `ok`.
If the value is `none` or `err`, it returns immediately from the current
function. An `option` helper can propagate into another `option` helper. A
`result` helper can propagate into another `result` helper when their error
payload types match; their success payload types may differ.

Use `? else return value` when the caller wants to translate failure into an
explicit result. The fallback is a normal return: it is type-checked against
the enclosing function and performs the same arena cleanup as `return`. Because
the fallback has the function's expected result type, `return err("...")` and
`return none()` work there directly.

```helio
import text;
import io;

func doubled(text: string) -> option[int] {
    val number = text.parse_int(text)?;
    tag option[int].some(number * 2);
}

func report(text: string) -> result[string, string] {
    val number = text.parse_int(text)? else return tag result[string, string].err("not a number");
    tag result[string, string].ok("count: $number");
}

@uses console
func main() {
    match doubled("5") {
        some(value) { io.println(value); }
        none { io.println("no number"); }
    }
    match doubled("five") {
        some(value) { io.println(value); }
        none { io.println("no number"); }
    }
    match report("3") {
        ok(message) { io.println(message); }
        err(message) { io.println(message); }
    }
    match report("three") {
        ok(message) { io.println(message); }
        err(message) { io.println(message); }
    }
}
```

```text
10
no number
count: 3
not a number
```

The operand is evaluated once. If it carries an owned payload, extracting it
moves the tagged value; do not use that binding after `?`. This is structured
return control flow, not an exception mechanism.

### Propagate a result from one function to another

When a helper calls another fallible operation, `?` lets the helper continue
with the success payload or return the original error. A caller at the boundary
of your program can then decide how to present the failure.

```helio
import text;
import io;

func read_count(text: string) -> result[int, string] {
    val count = text.parse_int(text)? else return tag result[int, string].err("invalid count");
    tag result[int, string].ok(count);
}

func count_message(text: string) -> result[string, string] {
    val count = read_count(text)?;
    tag result[string, string].ok("received $count");
}

@uses console
func show(value: result[string, string]) {
    match value {
        ok(message) { io.println(message); }
        err(reason) { io.println(reason); }
    }
}

@uses console
func main() {
    show(count_message("12"));
    show(count_message("twelve"));
}
```

```text
received 12
invalid count
```

Notice that the successful payload changes from `int` to `string`, while the
error payload is `string` in both functions. The unsuccessful path of
`count_message` skips its final expression entirely. See
[fallible propagation](../reference/concepts/fallible-propagation.md) for the
complete rules.

## Know the difference between errors and traps

Type mistakes, unknown names, bad calls, invalid moves, and invalid syntax are
compile errors with a source span; C is never invoked. A checked array index,
division by zero, I/O failure, or allocation failure is a runtime trap. Use
`option` and `result` for outcomes your program expects to handle. See
[Chapter 07](07-c99-and-debugging.md) for diagnostics and the complete
[builtin reference](../reference/builtins/README.md) for I/O behavior.


## Practice

- Write a function returning `option[int]` for a checked array lookup, using
  `some` and `none` in its return positions.
- Write a function returning `result[int, string]` for a parsed, nonnegative
  count. Distinguish invalid text from a negative number, use `err` with a
  concise reason, and handle both outcomes with exhaustive matching.
- Write a function taking `result[option[string], string]` and use one nested
  `match` to print its text when present, `"empty"` for `ok(none)`, and the
  error message for `err`. Then remove one nested arm and predict the
  compiler diagnostic before trying it.

## Parse text through its library

The `text` library groups byte access, slicing, and numeric parsing. Import it
when using its qualified functions. An option lets you handle input that is
not a valid number without terminating the program.

```helio
import io;
import text;

@uses console
func main() {
    match text.parse_int("42") {
        some(number) { io.println(number + 1); }
        none { io.println("Please enter a whole number"); }
    }
}
```

```text
43
```

The parser produces `some(42)`, so the program adds one and prints `43`.
Try replacing `"42"` with `"hello"` and predict the other branch's output.
`text.byte` and `text.slice` similarly return options for invalid
indices. Receiver spellings such as `"42".parse_int()` and `"Helio".slice(1, 4)`
also work and do not require the import. Byte and slice receivers take explicit
arguments; see [calling text receivers](04-b-io.md#call-text-receivers-with-explicit-arguments).
The old global call `parse_int("42")` is rejected.

Parsing text is different from converting a number: use `math.to_int` for a
float and `math.to_float` for an integer after `import math;`. Conversion does
not parse strings. See the [text library reference](../reference/concepts/text-library.md).
