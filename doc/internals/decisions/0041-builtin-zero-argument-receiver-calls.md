# 0041 — Built-in zero-argument receiver calls

Accepted. Extends the built-in receiver syntax from
[0030](0030-builtin-concrete-receiver-calls.md) without changing qualified
library rules in [0029](0029-qualified-standard-libraries.md).

## Decision

Zero-argument built-in receiver operations accept both `receiver.member` and
`receiver.member()` as calls. The supported operations are text parsing
(`parse_int`, `parse_float`), array `.capacity` and `.pop`, buffer `.len`,
`.capacity`, `.string`, `.clear`, and `.pop`, and numeric `.to_int`,
`.to_float`, `.abs`, `.isqrt`, `.sqrt`, `.floor`, `.ceil`, `.round`, `.sin`,
and `.cos`. The receiver is evaluated once. No function value is produced.

The checker selects a built-in operation from the member name and the
checked receiver type. `.capacity` and `.pop` dispatch between owned arrays
and byte-buffer handles; `.abs` dispatches between `int` and `float`. Array
`.pop` keeps the existing mutable-`var` requirement. Buffer receiver
operations borrow the move-only handle. Built-in receiver calls do not require
the matching library import and do not create unqualified function names.
Qualified calls keep their imports, evaluation order, and precedence.

Parenthesis-free member access remains ordinary field access when the receiver
has a matching field, and string/array `.len` stays the built-in length field.
`value.byte` and `value.slice` still require explicit arguments and remain
unknown fields without parentheses; `.byte(...)` and `.slice(...)` retain the
E1 syntax. Existing eager `.parse_int`/`.parse_float` resolution is unchanged.

## Implementation

Both parsers recognize parenthesized zero-argument receiver names and mark the
call with the existing receiver marker. Both checkers resolve bare member
access through the same field-first fallback and resolve receiver operations
from the evaluated receiver type. The C bridge exposes syntax resolution,
receiver target lookup, function naming, and member rewrite helpers to the
hosted checker; the Stage 0 seed checker shares the same helpers. Internal
numeric receiver operations reuse checked native lowering without reserving
public `math` names. Diagnostics report the receiver span for type errors and
the member span for arity or missing-field errors across Stages 0–2.

## Scope

User-defined extension declarations, generic receivers, explicit-argument
collection receiver operations such as `.push(...)`/`.clamp(...)`, chaining,
and consuming receiver ownership remain in E3–E7.
