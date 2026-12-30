# Tuple assignment and multiple returns

Tuple patterns let one statement declare or update several bindings. Functions
can return the same nested shape. This is syntax for parallel assignment and
multiple returns, not a tuple value type. Tuple literals, destructuring
declarations or assignments, and function return shapes accept `int`, `float`,
`bool`, and `string` leaves. Owned resources, scoped views, `void`, `generic`
leaves, and composites remain unavailable in return shapes.

```text
ReturnShape = "(" ReturnPart "," ReturnPart {"," ReturnPart} ")"
ReturnPart  = int | float | bool | string | ReturnShape
TupleRhs    = "(" RhsPart "," RhsPart {"," RhsPart} ")"
RhsPart     = ScalarExpr | TupleRhs
Pattern     = "(" (name | "_" | Pattern) "," (name | "_" | Pattern)
              {"," (name | "_" | Pattern)} ")"
```

There is no one-element tuple or trailing comma form. Parentheses around one
scalar expression keep their ordinary grouping meaning.

```helio
val (title, count) = ("ready", 3);
var (label, (left, _)) = ("draft", (1, 99));
(label, (left, _)) = ("ready $left", (left, 0));

func inspect(n: int) -> (int, (bool, string)) {
    return (n + 1, (n > 0, "item $n"));
}
val (number, (ready, label)) = inspect(4);
```

Each tuple node needs at least two elements. Patterns can nest and contain
names or `_`. A wildcard creates no binding and does not write a target, but
its RHS expression still runs. A declaration uses `val` or `var` for every
named leaf; the compiler infers each leaf's type. Assignment requires existing
mutable bindings. Pattern leaves cannot be indexed elements or fields; unpack
into names first, then assign an element or field separately. Duplicate names
in a declaration, an undefined target, a type mismatch, and a mismatched
nested shape are compile-time errors with
source spans. A leaf cannot be `void`, a composite, an owned handle, or a
scoped view in this slice; scalar leaves are checked against `int`, `float`,
`bool`, and `string`.

A `string` leaf follows ordinary string rules. It can be a literal, a binding,
a scalar function call returning `string`, concatenation, or interpolation.
Automatic text storage follows how each target binding is later used: a
string leaf printed locally can use function or iteration storage, while a
returned destructured string binding is copied into caller storage as needed.
A destructured string retained in an owned array is copied into that array's
backing arena, and other retaining uses such as a retaining callee or a fixed
collection store keep process storage, so reading the value after its loop,
function or inner arena ends remains valid. Inside an explicit arena, a
temporary string leaf cannot escape into a binding outside that arena; the
checker rejects that assignment or return before C emission. See
[string interpolation](string-interpolation.md) for placement details.

RHS leaves evaluate exactly once, left to right through nested groups. A
tuple-returning call runs once, then its result is unpacked before any target
is written. The compiler captures all leaves before writing any target, so swaps
work for strings as well as numeric and boolean values. An RHS leaf may be a
parenthesized scalar expression, including a string expression. Tuple literals
are only available as the whole RHS of a tuple declaration or assignment. They
cannot initialize one binding, be passed as arguments, or be stored as values.

A function spells a multiple return as `-> (Type, Type, ...)`, with nested
parentheses for nested shapes. Every tuple node needs at least two members.
The function must use an explicit `return (expr, expr, ...);` or forward a
matching tuple-returning call with `return other();`. Every path must return.
Shapes and leaf types must match exactly, including nesting. A call returning
several values can be used only as the whole RHS of a destructuring statement
or as the whole expression of a matching return. It cannot initialize one
binding, be passed as a scalar argument, appear inside a tuple literal, or be
discarded as a bare statement. A wildcard in a pattern can discard one leaf.

String leaves in a return shape use caller-supplied result storage. The
caller selects one destination for all string leaves in a tuple result based
on how the destructured bindings are used, just as for an ordinary string
return. Direct concatenation or interpolation is built in that destination;
a returned parameter, local binding, field, element, or slice is copied into
it before the callee exits. A forwarding `return other();` passes the same
destination through. A local print can use function or iteration storage, a
result stored outside a loop can use the enclosing function's storage, and a
retained use falls back to process storage. Owned collection writes still copy
active bytes into the collection's backing arena. Temporary text built inside
an explicit arena cannot escape through a return-shape leaf, and an explicit
`in arena` contract remains limited to scalar string or scoped return types,
not tuple return shapes. Use a struct for named fields or other data.

Run the [nested assignment example](../../examples/basics/tuple_assignment.hlo)
for evaluation order, wildcards, and a swap. Run the
[text tuple assignment example](../../examples/basics/tuple_text_assignment.hlo)
for string leaves, interpolation, concatenation, and nested reassignment. Run
the [multiple return example](../../examples/functions/multiple_returns.hlo)
for primitive forwarding and call-based destructuring, and the
[text return shape example](../../examples/functions/text_return_shapes.hlo)
for nested text returns, forwarding, and caller storage. See the
[assignment lesson](../../cookbook/01-basics-and-ergonomics.md#update-several-variables-at-once)
and [function lesson](../../cookbook/03-functions-and-data.md#return-several-values).
