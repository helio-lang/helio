# Helio roadmap

Helio is an experimental native language aimed at safe, readable, enjoyable
general-purpose programming. The [feature checklist](doc/features.md)
tracks implementation status and priorities. The [release notes](CHANGELOG.md)
distinguish development builds from tagged releases.

## v1.0.0 target

Helio reaches `v1.0.0` when it is **fully self-hosted**, has the **core
capabilities for practical native programs**, and is **stable**. Finish the
self-hosting milestone during `0.x` so the hosted compiler can be used to
build out the language and libraries before the stable release. All three
gates must pass before `v1.0.0`, the first Terra release; `0.x` retains the
Luna codename.

### Self-hosting milestone in 0.x

- **Compiler logic lives in Helio.** Lexing, parsing, diagnostics, semantic
  checking, type and layout rules, C99 lowering, CLI dispatch, check mode, and
  editor integration are implemented in `compiler/*.hlo`. The hosted compiler
  owns its AST, type, symbol, scope, call, borrow, move, and module state
  instead of storing it in C bridge records.
- **Hosted stages do not depend on the seed.** Stage 1 and Stage 2 link only
  the shared C99 runtime and documented host/native shim
  (`runtime/helio_rt.h`, `runtime/helio_math.h`, and narrow internal
  `runtime/helio_host.h` bindings). They do not link `stage0/` compiler
  support files.
- **The seed is minimal.** Stage 0 contains only the bootstrap path needed to
  build the hosted compiler: one root unit plus the bundled imports needed by
  `compiler/*.hlo`, internal build/emit-c mode, and no local modules, check,
  LSP, or public CLI. C retains no independent semantic, lowering, editor, or
  CLI policy; the bootstrap-only seed contract is enforced by
  `tests/seed-subset.sh` and supersedes ADR 0009 (see ADR 0055).
- **Bootstrap is a verified fixpoint.** Stage 1 builds Stage 2 with
  byte-identical compiler C and matching diagnostics and native behavior. The
  hosted verification covers the complete regression suite, including local
  source modules, `check`, and the language server. Bootstrap output
  machine-verifies the documented runtime/host header allowlists and the hosted
  compiler C include/dependency closure, with the verification limits stated.

The migration work and checkboxes are tracked under
[self-hosting workstream](doc/features.md#self-hosting-workstream). The
[self-compilation performance](doc/features.md#self-compilation-performance-workstream)
(SH6) milestone is complete: it added a reproducible benchmark/profiling gate
and profile-driven optimizations (internal compiler `-O1`, model-handle hash
scattering, and lexer token dispatch) that preserved byte-identical bootstrap
output and added no language features. The tracked same-host baseline-vs-
candidate run measured a 12.10x median `emit-c` speedup, exceeding the
aspirational at-least-2x target, with self-build time and peak RSS also
recorded.

The `0.x`
[self-compilation memory investigation](doc/features.md#self-compilation-memory-workstream)
(SH7) is complete. It added opt-in phase and allocation attribution to the
tracked harness, measured the pre-SH7 baseline and candidate on the same Linux
x86_64/GCC 15.2.0 host, and adopted the first evidence-ranked improvement:
removing redundant model span-text snapshot copies. Peak RSS fell from
516,140 KiB to 165,528 KiB for `emit-c` (-67.9%) and from 516,152 KiB to
298,840 KiB for `build` (with the separate child `cc` at 298,840 KiB and the
compiler process at 165,528 KiB), while `emit-c` and `build` wall/CPU medians
improved. No language features were added, no memory target was predetermined,
and the existing safety, performance-regression, and byte-identical bootstrap
gates passed. Residual graph-growth, string-copy, handle-growth, and emission
buffer candidates are recorded in the SH7 checklist and benchmark README for
later evidence-backed slices.

### Core capability gate

The `v1.0.0` standard library and language must support representative
multi-file programs that use the following capabilities. The
[feature checklist](doc/features.md#v100-capability-workstream) tracks the
remaining work.

- **Collections.** Growable arrays and buffers, typed maps and sets, with
  documented key equality, hashing, ownership, and iteration rules.
- **Files and processes.** Recoverable whole-file and streaming I/O, path and
  directory operations, file queries and metadata, public environment lookup,
  and public process execution with recoverable failures. A full environment
  snapshot as a typed map remains pending PC3.
- **Networking.** TCP client and server sockets with explicit resource
  ownership, cleanup, and recoverable errors.
- **Threads.** Spawn and join threads with checked ownership transfer and a
  defined way to share data safely. Document and test thread failure and
  cleanup behavior. Design these rules before implementation so existing
  ownership guarantees remain sound.

These are minimum capabilities, not a promise to complete every feature in
the backlog. Higher-level network protocols, general C interoperability,
full extension declarations, and asynchronous programming can follow in
`1.x`.

### Stable gate

- **Supported contracts are complete.** Every language feature, standard-library
  API, diagnostic contract, and CLI command available at `v1.0.0` is
  implemented to its documented reference contract, taught in the Helio Book,
  and covered by positive and negative regression tests. No half-finished or
  placeholder syntax remains reachable; unsupported constructs fail before C
  generation with span diagnostics.
- **There are no known correctness blockers.** No open miscompilation,
  memory-safety violation, unsound move/escape acceptance, crash on malformed
  input, or divergence between hosted compiler stages remains in the supported
  surface. Generated C stays warning-free under strict C99 flags.
- **Ownership and memory rules are complete for supported values.** Cleanup,
  move, borrowing, slice/view, tuple-leaf, and escape rules are implemented
  consistently across all supported value forms, with automatic storage and
  explicit arenas preserving their documented contracts.
- **The release is frozen with semver.** Language, standard library, CLI, and
  documented diagnostic behavior are frozen at `v1.0.0`. Breaking changes then
  require a new major version; compatible features and deprecations follow
  minor releases. The release updates the version and codename to `1.0.0`
  (`Terra`), publishes migration notes from `0.x`, and removes the pre-1.0
  warning from the README.
- **Verification is release-grade.** `make test`, `make docs-check`, and
  `make bootstrap-check` pass, the full hosted suite (including local modules,
  check-only mode, and LSP) passes on the fixpoint compiler, and CI is green
  on the documented supported host and C-compiler matrix.

As the release approaches, the core capability and stability gates take
priority over optional backlog features. The exact APIs may evolve during
`0.x`, but each required capability must have a documented and tested
contract before `v1.0.0`.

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
- **Cache entry lifetimes.** `arena.destroy(owner)` already supports early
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
deferred until a later milestone needs it. M1 now defines map/set key rules,
equality/hash consistency, copy-on-insert ownership, insertion-order
iteration, and the deterministic `hash.key` primitive for `int`, `bool`,
`string`, and fieldless enum keys ([ADR 0063](doc/internals/decisions/0063-map-key-contract.md)).
M2 implements typed maps on those rules and existing generics and `owned[T]`
handles; M3 implements typed sets by reusing the map storage, hashing,
equality, ownership, and diagnostics. PR2 adds one-variable `process.env`
lookup; a full environment snapshot as a typed map remains pending PC3. See
the feature tracker for the full cross-track order.

## Bootstrap direction

The hosted compiler lives in `compiler/*.hlo`; Stage 0 is an enforced
bootstrap-only seed that compiles the compiler bundle subset in internal mode.
The [compiler architecture](doc/compiler.md) describes the current division
between Helio and C. Preserve deterministic C99 output, fixture C, diagnostics,
and native behavior across hosted Stages 1–2 and compiler C across Stages 0–2.
