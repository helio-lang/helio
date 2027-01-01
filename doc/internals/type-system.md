# Type system implementation

The canonical contracts are the [type reference](../reference/types/README.md). Internally, `Type` has a `TypeKind`, unique id, source name, element/failure links, fixed array length, struct fields, declaration state, module owner, and scoped/owned payload flags. `primitive()` exposes the preinitialized `void`, `int`, `float`, `bool`, and `string` records; Helio helpers in `compiler/semantics.hlo` intern arrays, scoped handle types, tagged `option`/`result` types, named types, generic instantiations, and fieldless enums (whose ordered case list uses the existing `fields` list without new model fields). Hosted semantics use Helio bridge helpers over narrow model primitives; the Stage 0 seed retains C implementations only for its bootstrap-only subset.

`Field` represents struct fields and function parameters, including a default AST, parameter index, and (for scoped returns) lifetime relation. `Function` has result, parameter list/count, and optional template/specialization relationship. The hosted `Type`, `Field`, `Function`, and `Program` records, including field layout and mutation, are stored in the Helio-owned model graph and reached through generated model accessors; validated typed handles protect record identity across the bridge. Stage 0 keeps compact C value records only as the bootstrap seed.

Generic type parameters carry optional concrete defaults. A call stores explicit
and inferred type arguments before specialization; the complete tuple is part
of a function instance's identity, including return-only parameters. Scoped
handle arguments are accepted only when no generic result uses their type.
Generic function parameters may also use scoped types directly with a generic
element (`view[T]` and `owned[T]`), which specialize alongside other generic
forms; generic scoped results remain rejected. An `owned[U]` argument passed to
a specialized `view[T]` parameter binds `T` to `U` from an explicit `array.slice` view; passing the owned array directly is rejected with a diagnostic suggesting `array.slice(...)`.
For generic structs, a scoped argument requires every occurrence of its type
parameter to be a direct field associated with an `arena_owner` field. The
concrete instance then follows the ordinary owner struct checks. See
[ADR 0024](decisions/0024-explicit-and-owned-generics.md) and
[ADR 0036](decisions/0036-explicit-full-view-slices.md) (superseding
[ADR 0034](decisions/0034-automatic-full-view-borrows.md)).

## Arrays and specialization

An ordinary `[T; N]` is a fixed-size value type. A parameter written `[T]` is a length-independent array parameter: the checker accepts compatible fixed arrays and Helio specialization cloning in `compiler/semantics.hlo` produces a concrete function copy for each required length. This makes C layout concrete while preserving a simple source-level call. Do not add runtime-sized array semantics by assuming this mechanism supplies them; dynamic storage is represented by scoped handles/views instead.

## Tagged and scoped types

`option[T]` and `result[T, E]` lower as tagged C representations. Fieldless enums lower as dedicated C99 `enum` typedefs with unique case constants and ordered arm comparisons for exhaustive matches. `owned[T]` and `view[T]` are scoped types with different mutability and move rules; `arena` is a capability-like type. Type layout, tags, and generated declarations are emitted by the Helio C99 emitter. Changing a type kind requires coordinated enum/ABI work across `helio.h`, seed and hosted parser/checker, C99 codegen, runtime if applicable, and tests.

There are no implicit primitive coercions. Keep type rules explicit and reject unsupported composite formatting, equality, or conversions at compile time rather than relying on C behavior.

Return shapes are private `T_TUPLE` descriptors whose leaves are concrete
`int`, `float`, `bool`, or `string` types. The checker computes recursive
`contains_text` on each result shape before selecting caller result storage, and
compares shapes structurally instead of creating a value type.
