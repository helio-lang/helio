# Helio feature checklist

Helio aims to be a safe, readable, enjoyable general-purpose language for
native programs. A useful early test of that goal is a
multi-file program that reads input, validates it, processes it in bounded
memory, and reports results or errors.

This page is the authoritative concise active backlog and priority index.
Checked items are implemented on the development branch and recorded with
their verification history in [completed milestones](features/completed.md).
See the [collection milestones](#phase-5-milestones) and the
[language and library backlog](#remaining-work-in-priority-order) for future
work. Detailed workstream records live in
[workstreams](features/workstreams/self-hosting.md), and unnumbered proposals
live in [design candidates](features/design-candidates.md).

## v1.0.0 target

`v1.0.0` is the first stable release and ships when Helio is fully
self-hosted, supports the core capabilities for practical native programs,
and is stable. The complete release gate is in the
[roadmap](../ROADMAP.md#v100-target). Complete the self-hosting milestone
earlier in `0.x`, then finish the capability and stability work before 1.0.

### Self-hosting workstream

SH1–SH5 are complete. The hosted compiler owns its data model, semantic and
layout policy, C99 emission, source/module loading, request-local
checking/LSP transport, and CLI dispatch in Helio
([compiler architecture](internals/compiler-architecture.md)). Stage 0 is a
minimal bootstrap-only C seed that builds Stage 1, plus the shared C99
runtime/host shim. See the
[self-hosting workstream](features/workstreams/self-hosting.md).

### Self-compilation performance workstream

SH6 is complete. It profiles hosted self-compilation, establishes a
reproducible performance baseline, and pursues measured speedups without
adding language features. The tracked harness validated a 12.10x median
`emit-c` speedup while retaining byte-identical bootstrap output and all
safety checks. See the
[self-compilation performance workstream](features/workstreams/self-compilation-performance.md).

### Self-compilation memory workstream

SH7 is complete. It investigated hosted self-compilation memory consumption
without adding language features, added reproducible opt-in phase and
allocation attribution, ranked candidates by measured evidence, and adopted
only the first measured improvement. See the
[self-compilation memory workstream](features/workstreams/self-compilation-memory.md).

### v1.0.0 capability workstream

The [core capability gate](../ROADMAP.md#core-capability-gate) requires the
existing growable arrays and buffers, recoverable whole-file and scoped stream
I/O, and path operations, plus the remaining capability chunks. See the
[v1.0.0 capability workstream](features/workstreams/capability.md) for
completed and pending capability records and the
[priority tracker](#remaining-work-in-priority-order) for active numbered work.

### Stability release gate

The stability side of the target is verified at release time:
[the stable gate](../ROADMAP.md#stable-gate) requires complete documented
contracts for the included surface, no known correctness or safety blockers,
consistent ownership and memory rules, a frozen 1.x compatibility contract,
and green release-grade verification on the supported host matrix. Optional
backlog features can ship in `0.x` or `1.x`.

## Completed milestones

Completed milestones, verification history, and the completed iteration-tracker
entries are archived in [completed milestones](features/completed.md).

### Phase 5 milestones

Automatic dynamic collections (5A–5E) are implemented. See the
[Phase 5 milestones](features/completed.md#phase-5-milestones) checklist for
details.

## Remaining work in priority order

Work iteratively using the suggested order below. Independent chunks can be
pulled forward when useful. Complexity is an estimate of engineering effort
and risk on a scale of 1 (small) to 5 (cross-cutting ownership or compiler work).
Priority numbers rank unfinished chunks in the current suggested order; completed
chunks and unscheduled design candidates have no rank. Complete
[SH1–SH5](#self-hosting-workstream) as a `0.x` milestone (now complete),
[SH6](#self-compilation-performance-workstream) (now complete), and
[SH7](#self-compilation-memory-workstream) (now complete), then FX1 design
review and FX2 implementation (now complete), then return to
the [v1.0.0 capability work](#v100-capability-workstream), where PR1 and PR2
are complete, M2 now provides typed maps on the M1 key rules, and PC3 remains pending.
CG1 backend output quality is implemented per
[ADR 0060](internals/decisions/0060-c99-backend-output-quality.md). It filters C
emission to reachable functions/types, uses stable collision-free identifiers,
resets function-local temporaries, renders logical diagnostic paths with an
explicit `--strip-paths` option, and applies safe initialization and
discarded-store hygiene while retaining checked arithmetic. T3 remains the
next language-owned resource milestone.
Neither SH6 nor SH7 adds language features;
SH1 established
the Helio-owned compiler data model using existing language facilities; EN1
fieldless enums are now available for follow-up compiler-kind refactors. For all remaining work, implement in Helio as much as
possible. Keep host
compiler changes limited to the syntax and runtime support required for
bootstrapping.
Dependencies are chunk IDs; a dash means no dependency on another pending chunk.
Check off a chunk after its tests and affected documentation are verified.
Compiler and runtime changes also require bootstrap checks.

### Iteration tracker

| Done | Priority | Chunk | Scope | Complexity | Depends on |
| --- | ---: | --- | --- | --- | --- |
| [ ] | 17 | PM1 | Project and package design: manifest, identity and visibility | 2/5 | — |
| [ ] | 17a | PM2 | Local path packages and hierarchical module imports with `as` aliases, dependency graph, cycle checks and safety | 5/5 | PM1 |
| [ ] | 17b | PM3 | Project-aware CLI and shared language-server resolution | 4/5 | PM2 |
| [ ] | 18 | T3 | Owned resource leaves and move tracking | 5/5 | — |
| [ ] | 19 | T4 | Resource cleanup, wildcard disposal and parallel reassignment | 5/5 | T3 |
| [ ] | 20 | T5 | Scoped view leaves and escape checks | 5/5 | — |
| [ ] | 22 | E3 | User-defined declarations and overload resolution | 4/5 | E1 |
| [ ] | 23 | E4 | Imports, visibility and name conflicts | 4/5 | E3 |
| [ ] | 25 | E5 | Generic receiver extensions | 5/5 | E3 |
| [ ] | 24 | E6 | Mutating and consuming receivers, allocation and lifetime checks | 5/5 | E3 |
| [ ] | 26 | E7 | Chaining and migration of builtins with compatibility checks | 3/5 | E2, E3, E6 |
| [ ] | 21 | S4 | Time, durations and timestamps | 3/5 | — |
| [ ] | 27 | S5 | JSON parsing and serialization | 4/5 | — |
| [ ] | 15 | S6 | TCP sockets and basic networking | 4/5 | — |
| [ ] | 28 | S7 | Higher-level network protocols | 5/5 | S6 |
| [ ] | 14 | M3 | Typed sets using the map implementation | 3/5 | M2 |
| [ ] | 29 | G1 | Remaining generic constraints and scoped returns/defaults | 5/5 | — |
| [ ] | — | A1 | Independently evictable arena-backed entries | 5/5 | — |
| [ ] | — | F1 | Function expressions and callable values | 5/5 | — |
| [ ] | 30 | C1 | Foreign declaration and ABI design | 4/5 | — |
| [ ] | 31 | C2 | Checked C bindings and verification | 5/5 | C1 |
| [ ] | 32 | PC3 | Environment snapshot as a typed map after Maps | 3/5 | M2 |
| [ ] | 33 | FW1 | Fixed-width signed and unsigned integer types with contextual literals, explicit checked conversions, no implicit coercions, and checked arithmetic | 5/5 | — |
| [ ] | 16 | TH1 | Safe thread spawn, join, ownership transfer, and data sharing | 5/5 | — |

Completed chunks, their recorded priorities, and their verification records are
in [completed milestones](features/completed.md). Reorder independent chunks
when a concrete migration reveals a dependency. For S5, evaluate text ownership
and collection needs when choosing the JSON API. For networking, establish
socket ownership and error contracts within S6. G1 is deferred until needed by
a later milestone. Split chunks further if implementation reveals new
dependencies. A1 and F1 are unnumbered design candidates without a delivery
order; see [design candidates](features/design-candidates.md). PM1 is priority
17; PM2 (17a) and PM3 (17b) are ordered follow-ups to PM1 and PM2
respectively, and PM2 coordinates import conflict handling with E4 without
requiring E4 to land first.

### Pending milestone details

- [ ] **PM1. Project and package design.** Design the project/package model
  before implementation: the `helio.toml` manifest schema, package identity
  and naming rules, module path discovery, public API boundaries and
  visibility, compatibility with bundled standard-library names, and
  deterministic dependency and cycle rules. Preserve standalone `.hlo`
  compilation. Start with source packages and whole-program checking and C99
  emission; defer remote fetching, registries, binary packages and incremental
  compilation. Acceptance: a reviewed design, recorded in the canonical
  documentation, fixes the manifest fields, package identity, path discovery,
  visibility boundaries, bundled-name compatibility, standalone behavior, and
  dependency/cycle policy. This design milestone makes no compiler behavior
  change.

- [ ] **PM2. Local path packages and hierarchical module imports.** First
  ordered follow-up to PM1. Implement local path packages declared in
  `helio.toml` with module-only hierarchical imports such as
  `import graphics::ui;`, `import geometry::area;`, and
  `import terminal::ui as terminal_ui;`. The last path segment is the default
  file-local module name, and `as` assigns an alternative name. Access public
  members through that name; reject duplicate local module names with a
  diagnostic suggesting an alias, and do not import individual functions,
  types, or bindings. Keep existing bundled and relative imports working,
  keep aliases independent of type and generated C symbol identity, resolve
  declared dependencies deterministically, reject cycles before C emission,
  and preserve ownership, arena lifetime, effect, and trusted-library rules
  across package calls. Coordinate import conflict handling with E4 without
  assuming E4 must precede PM2. Acceptance: alias and duplicate-name
  diagnostics, hierarchical local-package imports, deterministic dependency
  graph and cycle tests, ownership/effect/trusted-library safety tests across
  package calls, unchanged standalone and bundled/relative imports, updated
  reference/cookbook/examples, and Stage 0–2 bootstrap parity pass.

- [ ] **PM3. Project-aware CLI and shared language-server resolution.** Second
  ordered follow-up, after PM2. Add manifest-driven project commands to
  `helio` using the local path package graph while preserving standalone
  `build`, `run`, `emit-c`, and `check` behavior. Share one package/module
  resolver between the CLI and the language server so project files, aliases,
  visibility, diagnostics, and request-local overlays resolve identically.
  Acceptance: manifest-driven project CLI tests, shared CLI/LSP resolution
  tests covering package and module paths, aliases, visibility, and cycles,
  preserved standalone CLI behavior and LSP overlays, updated CLI/reference/
  cookbook documentation, and bootstrap parity pass.

- [ ] **PC3. Environment snapshot after Maps.** Typed maps are implemented
  (M2), but this snapshot remains pending. Intended contract:
  `process.list_env()` with the `process` effect returns a new typed map
  snapshot of the current inherited environment at call time. Names and values
  are copied into managed storage, explicitly empty values are preserved, and
  malformed entries without a valid name are excluded, and duplicate/iteration
  rules align with the final map API. Not implemented by PR2 or M2;
  `process.env` remains the only public environment operation.

- [ ] **FW1. Fixed-width signed and unsigned integers.** Pending and not
  implemented. Proposed syntax adds `int8`, `int16`, `int32`, and `int64`
  (with `int` retained as an alias for `int64`) plus `uint8`, `uint16`,
  `uint32`, and `uint64`. Integer literals are contextual and range-checked at
  compile time against the expected width and signedness. There are no
  implicit coercions between integer widths, signedness, or ordinary `int`;
  changing type requires an explicit checked conversion that diagnoses
  out-of-range values. Arithmetic, comparisons, bitwise operations, and shifts
  define and enforce the selected width and signedness with checked
  overflow/underflow and division-by-zero behavior, preserving existing `int`
  semantics. Cover exact C99 fixed-width lowering and limits, interpolation and
  parsing, min/max constants, numeric library APIs, arrays/structs/tagged
  values, Stage 0 seed support, and hosted Stage 1–2 bootstrap parity.
  Priority 33 places this after the current v1.0 capability and C ABI backlog
  because it is not required by the v1.0 core capability gate; design width and
  ABI rules alongside C1/C2 and pull it forward when C interoperability, binary
  protocols, or networking need exact integer widths.

- [ ] **TH1. Safe threads.** Define spawn and join, ownership transfer to and
  from a thread, and at least one safe mechanism for shared data. Specify
  which values can cross thread boundaries, how failures are reported, and
  how resources are cleaned up. Verify concurrent programs and rejection of
  unsafe transfers across Stage 0 and the hosted compiler.

- [ ] **Syntax-only tuple destructuring and multiple returns.** Add nested
  return shapes, declaration and assignment patterns, wildcard targets, and
  parallel assignment literals. These are syntax, not first-class tuple values;
  multi-return calls cannot initialize one binding. See the
  [technical design](internals/tuple-destructuring-plan.md) and
  [current reference](reference/concepts/tuple-assignment.md).
  T0–T2 are complete; see
  [completed tuple milestones](features/completed.md#completed-tuple-milestones).

  - [ ] **Remaining typed leaves (T3–T5).** Add owned resource leaves and move
    tracking (T3), resource cleanup and wildcard disposal during parallel
    reassignment (T4), and scoped view leaves with escape checks (T5).

- [ ] **Extension functions.** Allow functions declared outside a type to
  be called with receiver syntax such as `value.transform()`. Start with
  concrete receiver types and resolve calls at compile time. Define how imports
  and name conflicts interact with module-qualified calls. Include generic
  receivers using the current generic type support where practical. Keep existing
  function forms available until equivalent extensions pass behavior and
  compatibility tests; only then consider retiring single-purpose forms.

- [ ] **Maps and sets.** Add practical typed membership collections (M3),
  preferably implemented in Helio using the current collection and generic
  facilities, following the M1 key equality, hashing, copy-on-insert
  ownership, and insertion-order iteration contract in
  [ADR 0063](internals/decisions/0063-map-key-contract.md). M1 adds the
  supporting `hash.key` primitive for `int`, `bool`, `string`, and fieldless
  enum keys, and M2 implements typed maps; typed sets remain pending M3.
- [ ] **General-purpose generics.** Support reusable, type-safe functions
  and value types parameterized by types, building on existing compile-time
  array-length specialization. Define constraints and specialization limits
  while preserving deterministic C99 emission and ownership rules. **Paused
  after the verified current slice:** functions infer up to eight type
  parameters through direct values, fixed arrays, `option`, `result`, and
  generic value structs. Generic structs take explicit type arguments and can
  compose with those forms. Calls may supply explicit type arguments, and
  trailing generic parameters may have concrete defaults. Generic functions
  transfer arena owners and owner structs; generic structs can hold an arena
  owner or a scoped handle associated with a concrete owner field. Generic
  functions can consume scoped handles when their type parameter does not
  appear in the result, and own or borrow scoped parameters declared as
  `owned[T]` or `view[T]`. Each function or struct supports up to 128 concrete
  specializations. Declared constraints, generic scoped returns, and generic
  scoped parameter defaults remain open. Resume when a later milestone needs
  these rules or after extension functions and maps and sets are complete.
- [ ] **Controlled C interoperability.** Design explicit, checked foreign
  declarations and C ABI bindings, including clear boundaries for operations
  whose memory safety cannot be verified. Keep C99 portability and avoid
  introducing external dependencies into the core compiler or runtime.
- [ ] **Expanded standard library.** Incrementally supplement existing
  math, text, file I/O, filesystem metadata, and filesystem operations with
  process execution, networking, safe threads, time, and serialization. Prefer Helio
  implementations where practical, use thin host bridges where needed, and
  preserve structured recoverable errors.

### Design candidates

Unnumbered candidates without a delivery order are recorded in
[design candidates](features/design-candidates.md), including the pending
compiler documentation/hover proposal. The project packaging and hierarchical
namespace work is tracked as numbered milestones
[PM1–PM3](#pending-milestone-details).

## Extensions

Extensions are ordinary functions associated with a receiver type, providing
receiver-oriented syntax without requiring classes, inheritance, or dynamic
dispatch.

The implemented slice covers built-in receiver syntax: parenthesis-free and
empty-parenthesis zero-argument calls on strings, arrays, buffers, and numeric
primitives, plus explicit-argument text byte access and slicing. The other
spellings in the table are proposed. Existing function calls remain available
throughout the extension rollout. Retire a single-purpose function only after
its extension has matching checked behavior, including errors, evaluation
order, mutability, moves and lifetimes, and the compatibility transition has
been documented.

The built-in receiver forms are language syntax, not user-defined extension
declarations. Explicit parentheses are required for `.byte(...)` and
`.slice(...)`; writing `.byte` or `.slice` without a call is ordinary member
access. Zero-argument receiver calls such as `.pop`/`.pop()`, `.capacity`/
`.capacity()`, or `.sqrt`/`.sqrt()` do not create function values. Ordinary
struct fields and string/array `.len` take precedence for bare spelling.
General extension declarations, explicit-argument collection receiver APIs,
chaining, and conflict handling remain open. In particular, `parse_int`,
`parse_float`, `byte`, and `slice` after a dot with call syntax select these
built-ins, so avoid calling struct members with those names until general
extension resolution is implemented.

| Existing function | Proposed receiver syntax |
| --- | --- |
| `text.parse_int(text)`, `text.parse_float(text)` | Implemented: `value.parse_int`, `value.parse_float` (also `()`) |
| `text.byte(text, i)`, `text.slice(text, a, b)` | Implemented: `value.byte(i)`, `value.slice(a, b)` (explicit parentheses) |
| `array.push(xs, value)`, `array.pop(xs)`, `array.capacity(xs)` | Implemented: `xs.pop`, `xs.capacity` (also `()`); `xs.push(value)` proposed |
| `array.slice(xs, a, b)` | `xs.slice(a, b)` |
| `buffer.len`, `buffer.capacity`, `buffer.clear`, `buffer.pop`, `buffer.push`, `buffer.append`, `buffer.string` | Implemented: `buf.len`, `buf.capacity`, `buf.clear`, `buf.pop`, `buf.string` (also `()`); `buf.push(byte)`, `buf.append(text)` proposed |
| `math.to_int(x)`, `math.to_float(x)` | Implemented: `x.to_int`, `x.to_float` (also `()`) |
| `abs_int`, `isqrt`, `clamp_int`, `clamp_float` | Implemented: `n.abs`, `n.isqrt` (also `()`, plus float `x.abs`); `n.clamp(low, high)` proposed |
| `sqrt`, `floor`, `ceil`, `round`, `sin`, `cos`, `fabs` | Implemented: `x.sqrt`, `x.floor`, `x.ceil`, `x.round`, `x.sin`, `x.cos`, `x.abs` (also `()`) |

`pow`, `gcd`, `lcm`, `min_int`, and `max_int` remain ordinary functions for now:
neither operand is an obvious receiver. File operations also remain functions
until file handles have a distinct type; today's handles are plain `int`.
Constructors, process I/O, and arena relocation need separate design decisions.

- [ ] Support built-in and user-defined extensions on applicable types,
      including primitives, strings, arrays, structs, and collections.
- [x] Support both string parsing receiver forms, including parenthesis-free
      calls, with the existing `option[int]` and `option[float]` results.
- [x] Support built-in read-only string receiver calls with explicit arguments:
      `value.byte(index)` and `value.slice(start, end)`, preserving qualified
      forms, slice provenance, and receiver-first evaluation order.
- [ ] Support extensions with zero or more explicitly declared parameters.
- [ ] Invoke extensions using dot notation:
      - `numbers.len`
      - `numbers.pop`
      - `numbers.push(42)`
      - `numbers.insert(1, 42)`
- [x] Allow parentheses to be omitted when no explicit arguments are supplied.
      `numbers.pop` and `numbers.pop()` must be semantically equivalent.
      Access without parentheses invokes the extension immediately rather
      than producing a function reference. Implemented for built-in
      zero-argument receivers; user-defined declarations join in E3.
- [ ] Support ordinary function capabilities, including typed parameters,
      return values, named arguments, default parameters, recursion, and
      overloading. Extensions must reuse the ordinary function-overload
      resolution rules.
- [ ] Support extensions that inspect, transform, mutate, borrow, or consume
      their receiver. Extensions may return a value or be void and may
      perform side effects.
- [ ] Enforce receiver mutability at compile time. Mutating extensions
      require a mutable receiver; read-only extensions may operate on
      both immutable and mutable receivers.
- [ ] Support ownership-consuming extensions such as `.transfer`, which
      produces an `owned[T]` value and invalidates the source according
      to Helio's ownership and move-tracking rules.
- [ ] Enforce existing ownership, borrowing, lifetime, and escape-analysis
      rules for receivers, arguments, and returned values.
- [ ] Integrate allocating extensions with compiler-managed implicit arenas.
      Explicit arena declarations must not be required for ordinary usage.
- [ ] Support extension chaining, resolving each subsequent extension
      against the preceding expression's result type and evaluating
      the receiver expression exactly once.
- [ ] Reject chaining after void-returning extensions and reject any
      chain that violates mutability, ownership, or lifetime rules.
- [ ] Treat struct members and extensions as sharing the same member-access
      namespace for a receiver type. Reject extensions whose names conflict
      with existing struct members, regardless of parameter signatures,
      declaration order, or module origin.
- [ ] Resolve extensions statically at compile time using the receiver type,
      extension name, and applicable argument signature. Reject ambiguous
      overloads at compile time.
- [ ] Unify existing built-in dot-access operations, such as `.len`, under
      the extension mechanism while preserving their existing behaviour.
- [ ] Lower extensions through the ordinary function infrastructure wherever
      possible, using an implicit receiver parameter or compiler intrinsics
      where necessary. Do not introduce runtime method lookup.
- [ ] Finalize user-defined extension declaration syntax, receiver-effect
      modifiers, visibility, and module-resolution rules.
- [ ] Add positive and negative regression tests, preserve bootstrap parity,
      and update the language reference, Helio Book, examples, editor
      syntax highlighting, and README capability matrix.


Keep the language small: classes, inheritance, asynchronous programming, and
metaprogramming are not part of this prioritized backlog. Safe threads are
tracked in TH1; broader concurrency models remain open.

See the canonical [language reference](reference/README.md),
[cookbook](cookbook/README.md), and [example index](examples/README.md)
for current syntax, behavior, and runnable examples.
