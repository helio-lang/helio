# Helio roadmap

Helio is an experimental native language for learning compiler design and
building command-line programs. The [feature checklist](doc/features.md)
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
| 4. Caller storage | Implemented | [Return strings](doc/examples/memory/caller-text.hlo) and text inside copyable structs, fixed arrays, options and results. |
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
- **Ownership ergonomics.** Which read-only calls could borrow automatically
  while keeping ownership transfers visible and diagnostics predictable?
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
is the authority for dependencies and iteration order. Its suggested sequence
continues with text tuple leaves (T1), concrete receiver calls (E1), and text
return shapes (T2), after qualified standard libraries (S0) and path manipulation
(S1). Filesystem and time work follows,
alongside the extension rollout. Resource and scoped-view tuple leaves come
later, followed by maps and sets, JSON, networking, remaining generics and
checked C interoperability. Independent work can move forward as needed.

Primitive syntax-only tuple destructuring and multiple returns are implemented
(T0), including nested patterns, wildcards and forwarding. Text, owned resources
and scoped views still need their respective lifetime and cleanup rules (T1–T5).
Built-in string parsing receivers are implemented (E0); general extension
declarations and concrete and generic receivers remain open (E1–E7).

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
