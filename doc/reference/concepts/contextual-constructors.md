# Contextual constructors

Use `some(value)`, `none()`, `ok(value)`, and `err(value)` to construct tagged
values when exactly one expected `option[T]` or `result[T, E]` type is known.
They are concise spellings for the explicit
[`tag`](../keywords/tag.md) form and have the same payload, move, and lifetime
rules.

## Syntax

```text
some(Expr)
none()
ok(Expr)
err(Expr)
```

The spelling is contextual. A call to a user-defined function named `some`,
`none`, `ok`, or `err` keeps its ordinary function meaning. Qualified calls
such as `module.ok(...)` are never contextual constructors.

## Where an expected type is available

The checker passes an expected type into these positions:

- an explicit `return` expression and the final expression of a function body;
- the initializer of a typed `val` or `var` binding;
- a positional or named call argument whose parameter type is known;
- the right side of an assignment;
- a struct field initializer;
- an element of an array literal when the destination array type is known;
- the payload of an explicit or contextual tag constructor;
- the value branches of an `if` or `match` expression;
- the explicit fallback of [`? else return`](../keywords/propagation.md).

For an `if` or `match` used as a value, the expected type flows into each
branch. For example, when a function returns `option[int]`, each value branch
of its final `match` can return `some(7)` or `none()`.

Context flows through nested constructors. For example, in
`result[option[int], string]`, `ok(some(7))` uses `result[option[int], string]`
for `ok` and supplies `option[int]` to `some`.

An untyped binding such as `val value = ok(1);`, a default parameter
expression, or any other position without one known tagged type rejects the
call. Use the explicit `tag` form there, for example
`val value = tag result[int, string].ok(1);`. Ambiguous diagnostics name the
matching explicit spelling.

A generic parameter by itself is not a known tagged type. For example,
`func wrap[T](value: T) -> T { value; }` cannot be called as `wrap(some(1))`:
the constructor cannot infer `T` from its payload. Give the type explicitly,
such as `wrap[option[int]](some(1))`, or pass an explicitly tagged value.

## Rules

- The expected type must be `option[T]` or `result[T, E]`.
- `some` and `ok` require one argument; `none()` takes none and `err` requires
  one argument. Named arguments are not accepted.
- In a `match`, `none` is a pattern that recognizes an existing value. In an
  expression, `none()` is a constructor call that creates one.
- The variant must belong to the expected type, and the payload type must
  match the selected payload.
- The payload is evaluated once. Payload moves, scoped-payload escape checks,
  and propagation compatibility are identical to the explicit `tag` form.
- If a user-defined function with the same name exists, ordinary function
  resolution wins, even in a position that expects a tagged type. Write the
  explicit `tag` form to construct a variant when such a function shadows the
  contextual spelling.

## Diagnostics

When no tagged expected type is available, the diagnostic points to the
explicit form. For example:

```text
example.hlo:1:27: error: contextual constructor 'some' requires an expected option or result type; use tag option[T].some(value)
func main() { val value = some(1); }
                          ^^^^
```

Wrong variants, wrong payload types, and wrong argument counts are rejected
before native compilation. See
[recoverable errors](recoverable-errors.md) for `match` and explicit `tag`.

## Example

The inferred contexts construct options in a typed binding, a struct field, an
array literal, a call argument, and a nested result.

```helio
import io;

struct Box { value: option[int] }

func maybe(value: option[int]) -> int {
    match value { some(n) { n; } none { -1; } };
}

@uses console
func main() {
    val direct: option[int] = some(7);
    val absent: option[int] = none();
    val box = Box { value: some(5) };
    val list: [option[int]; 2] = [some(3), none()];
    io.println(maybe(direct));
    io.println(maybe(absent));
    io.println(maybe(box.value));
    io.println(maybe(list[0]));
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
3
9
```
