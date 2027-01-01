# `enum`

Declares a named value type whose values are a fixed, finite set of named
cases. Fieldless enums are for compiler kinds, modes, states, and other closed
choices; payload-bearing variants are a separate, unimplemented feature.

```text
EnumDecl := ["pub"] "enum" Name "{" Case {("," | ";") Case} [("," | ";")] "}"
Case     := identifier
```

A declaration contains at least one case. Case names are unique within their
enum, may be separated by commas or semicolons, and may have a trailing
separator. Enums are not generic and cannot have payloads.

## Case access and types

Access a case through its enum type: `Mode.read`. A public enum imported from a
local module is named `modes.Mode` in type annotations, and its cases are
`modes.Mode.read` and `modes.Mode.write`.

Each `enum` declaration defines a distinct type. Two enums with identical case
names and order are not interchangeable, and there is no implicit conversion
to `int`, `string`, or `bool`. Enum values are copyable value types and may be
stored in bindings, structs, fixed arrays, `owned[T]` collections, `option`,
`result`, and generic value types. They have no fields and no runtime
operations beyond copying and comparing them.

Case access is not a value binding: `Mode` alone is not a value and
`modeValue.read` is rejected. Use the enum type name to select a case. A case
expression is a constant expression, so it is valid in a parameter default,
such as `func is_end(kind: Mode = Mode.end) -> bool`. Case access is
qualified; bare case names are not in scope.

## Equality

`==` and `!=` compare two values of the same enum type and return `bool`.
Operands of different enum types are a type mismatch. Ordering (`<`, `<=`,
`>`, `>=`), arithmetic, bitwise operators, unary operators, printing, and
string interpolation are not defined for enums. Extract a `bool` first when a
branch or message needs to depend on a case.

## Exhaustive handling

Use [`match`](match.md) with qualified case patterns:

```text
EnumArm := EnumType "." Case Block
```

Every case of the matched enum must appear exactly once. Arms may be written
in any order; declaration order does not affect coverage. A missing case is
reported as `match pattern is not exhaustive: missing Mode.write`; a repeated
case is `duplicate match case`; a case from another enum is
`enum case belongs to B, not A`. Bare case names, payload bindings, wildcards,
and guards are rejected for enum matches. An enum match may be a statement or a
value-producing expression like other `match` forms.

The matched expression is evaluated once. Because coverage is verified before
C generation, the generated lowering checks each case in arm order and uses
the last arm as the final branch without a runtime failure path.

## C99 representation

Each reachable concrete enum emits one C99 enum type and its case constants,
named from stable module identity, declaration name and case name rather than
numeric compiler ids:

```c
typedef enum {
    H_ENUM_Mode_x_red = 0,
    H_ENUM_Mode_x_green = 1,
    H_ENUM_Mode_x_blue = 2
} h_enum_Mode;
```

Case constants receive their zero-based declaration ordinal. Unreachable enums
and cases are omitted. Binding,
passing, and returning an enum copies the C enum value. Equality uses C `==`
or `!=`. Exhaustive matches lower to an `if` / `else if` / `else` chain over
the enum constants; a one-case match still evaluates its subject once and runs
the arm directly. All generated output compiles as strict C99 with
`-Wall -Wextra -Werror -pedantic`.

## Diagnostics

Diagnostics are reported before native compilation with a source span and
caret. Examples include `duplicate enum case`, `enum must have at least one
case`, `unknown enum case 'write' for Mode`, `type mismatch: expected A, got B`,
`enum values support only == and !=`, `enum values do not have fields`,
`enum match pattern does not accept a payload`, and the exhaustiveness and
duplicate-match diagnostics above.

## Limitations

This feature deliberately excludes payload-carrying cases, methods or
associated values, implicit case-name introduction, iteration over all cases,
wildcard match arms, ordinal casts, and automatic text formatting. Payload
variants remain a separate design question.

## Example

```helio
import io;

enum Mode { read, write }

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

This prints `writing`, `true`, and `true`. See the
[fieldless enums example](../../examples/aggregates/fieldless_enums.hlo).
