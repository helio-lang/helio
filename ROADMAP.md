# Helio roadmap

Helio is an experimental native language aimed at safe, readable, enjoyable
programming for people building real command-line programs. The [feature checklist](doc/features.md)
tracks implementation status and priorities. The [release notes](CHANGELOG.md)
distinguish development builds from tagged releases.

## Memory management

The development branch implements [automatic text storage](doc/reference/concepts/string-interpolation.md#automatic-text-storage)
without a garbage collector or reference counting. These steps describe
the memory work independently of the language and library backlog.

| Phase | Status | What it enables |
| --- | --- | --- |
| 1. Function storage | Implemented | [Print temporary messages](doc/examples/memory/function-text.hlo) and release their bytes on function exit. |
| 2. Escape analysis | Implemented | [Use local bindings and slices](doc/examples/memory/local-text.hlo) without naming an arena. |
| 3. Iteration storage | Implemented | [Reclaim temporary text each iteration](doc/examples/memory/iteration-text.hlo) while preserving values needed by an outer scope. |
| 4. Caller storage | Implemented | [Return strings](doc/examples/memory/caller-text.hlo) and text inside copyable structs, fixed arrays, options, results, and multiple-return shapes. |
| 5. Dynamic collections | Implemented | Infer storage for growable arrays and byte buffers while preserving explicit arena calls. |

### Phase 5 progress

Local arrays of copyable values and byte buffers can omit the arena argument.
Helio releases temporary collections on iteration or function exit.
Callers supply storage for [fresh owned results](doc/examples/memory/fresh-collections.hlo).
[Arrays of strings](doc/examples/memory/collection-text.hlo) preserve text across growth, reads and removal.

### Open questions after Phase 5

These are research directions without an approved design or delivery order.

- **Overwritten values.** Can repeated assignment reuse storage without
  invalidating slices or other aliases? Today a loop that replaces a string
  in an outer binding can accumulate bytes until the outer arena ends.
- **Ownership ergonomics.** Explicit full-view slices now cover
  `array.slice(source)` over owned arrays and views while moves remain
  explicit; direct owned-to-view call arguments are rejected with a suggestion.
  Buffers and broader borrowing forms remain open.
- **Independent lifetimes.** What cleanup model would support individually
  removable cache entries or external resources? Existing transferable
  arenas already support bulk cleanup. File streams still need explicit close.
- **Cache entry lifetimes.** `arena.arena_destroy(owner)` already supports early
  closure of a whole arena. Define containers and access rules for independently
  owned entries that can be evicted without leaving dangling handles or views.
  See A1 in the feature backlog.
- **Collection abstractions.** How should generic collections express
  allocation, element ownership and view validity across growth?

## Language and standard library direction

The [prioritized backlog](doc/features.md#remaining-work-in-priority-order)
is the authority for dependencies and iteration order. The human ergonomics
pass has implemented recoverable-error constructors, explicit full-view
slices, recoverable whole-file I/O, recoverable scoped streams, and nested
tagged match patterns. The
[human ergonomics plan](doc/internals/human-ergonomics-plan.md)
defines accepted contracts, remaining proposals, and safety gates. The earlier
feature sequence has completed through text return shapes (T2). Existing
features and advanced explicit forms remain available.

Syntax-only tuple destructuring and multiple returns are implemented through
text leaves in literals, destructuring, and return shapes (T0–T2), including
nested patterns, wildcards, swaps, interpolation, automatic text placement,
forwarding, and caller-supplied result storage for string leaves. Owned
resources (T3–T4) and scoped views (T5) still need their respective lifetime
and cleanup rules. Built-in string parsing receivers, read-only byte/slice receiver calls with
explicit arguments, and parenthesis-free zero-argument receiver calls on
text, arrays, buffers, and numeric primitives are implemented (E0–E2);
general extension declarations, remaining builtin migrations, explicit-argument
collection receivers, consuming receivers, and generic receivers remain open
(E3–E7).

Generic functions and value structs already support type parameters, explicit
arguments and concrete defaults within the documented limits. G1 covers
remaining constraints, generic scoped returns and scoped defaults and is
deferred until a later milestone needs it. Maps and sets can build on existing
generics and `owned[T]` handles, with key equality, hashing and ownership rules
defined first (M1–M3). See the feature tracker for the full cross-track order.

## Bootstrap direction

Move more compiler behavior into `compiler/*.hlo` while keeping Stage 0 a
small, auditable seed. The [compiler architecture](doc/compiler.md) describes
the current division between Helio and C. Preserve deterministic C99 output,
diagnostics and native behavior across all three stages.
