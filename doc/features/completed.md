# Completed milestones and verification history

This archive records completed Helio milestones, their verification history,
and the completed portion of the iteration tracker. The authoritative active
backlog and priority index are in the [Helio feature checklist](../features.md);
unnumbered proposals are in [design candidates](design-candidates.md).

Completed workstream records:

- [Self-hosting workstream](workstreams/self-hosting.md) (SH1–SH5)
- [Self-compilation performance workstream](workstreams/self-compilation-performance.md) (SH6)
- [Self-compilation memory workstream](workstreams/self-compilation-memory.md) (SH7)
- [v1.0.0 capability workstream](workstreams/capability.md)

## Completed work summary

H1, low-ceremony recoverable errors, is implemented with context-typed
`some`, `none`, `ok`, and `err` constructors. H2, explicit full-view slices,
is implemented with `array.slice(source)` for owned arrays and views; implicit
`owned[T]` to `view[T]` call conversion is removed and buffers remain explicit.
H3a, recoverable whole-file I/O, is
implemented with additive `io.read_file_result` and `io.write_file_result`
results carrying `io.IoError`; the existing trapping calls remain. H3b,
recoverable scoped streams and guaranteed cleanup, is implemented with the
opaque move-only `io.Stream` type, typed stream operations, and the `stream`
scope with close-error precedence. See
[ADR 0037](../internals/decisions/0037-recoverable-scoped-streams.md). T2, text
leaves in multiple return shapes with forwarding and caller storage, is
implemented per [ADR 0040](../internals/decisions/0040-text-tuple-results.md);
existing checked features and explicit forms remain supported. P1, exhaustive
nested `option`/`result` match patterns, is implemented per
[the design record](../internals/nested-match-patterns-proposal.md). Scoped
stream cleanup already exists and required no new `defer` feature.

SH1, SH2, SH3, SH4, SH5, SH6, SH7, S0, S1, S2, S3, T0, T1, T2, E0, E1, E2, H1, H2, H3a, H3b, P1, I1, EN1, FX1, FX2, PR1, PR2, M1, M2, and M3 are
complete.
The numbered priorities put the `0.x` self-hosting milestone first, then
SH6 self-compilation performance and SH7 self-compilation memory, then the
v1.0.0 core capability gate. FX1 accepted the effect-contract design and FX2 is complete; PR1, PR2, M1 map key rules/hashing/ownership, M2 typed maps, and M3 typed sets are complete; PC3 remains pending, and the remaining v1.0.0 work focuses on networking and thread milestones. SH4 added the narrow
OS bindings needed for hosted source and module loading; public filesystem
queries and directory operations are in S2, S3 adds metadata and richer file
errors, PR1 adds the public process API separately from compiler-internal
`cc` invocation, and PR2 adds `process.env` with managed copies separate from
the compiler-internal `host_getenv` bridge.
SH5 completes the bootstrap-only Stage 0 seed, moves remaining model/codegen
policy into Helio, and proves the full hosted Stage 1–2 fixpoint. SH6 added the
tracked profiling gate, internal compiler build profile, model-handle hash
scattering, and lexer dispatch optimization under the
existing byte-identical bootstrap contract. SH7 added opt-in phase/allocation
attribution, measured the pre-SH7 baseline against the candidate on the same
host, and adopted its first evidence-ranked improvement (removing redundant
model span-text snapshot copies) while preserving safety, emitted C,
diagnostics, and byte-identical bootstrap output. Reorder independent
chunks when a concrete migration reveals a dependency. For S5,
evaluate text ownership and collection needs when
choosing the JSON API. For networking, establish socket ownership and error
contracts within S6. G1 is deferred until needed by a later milestone.
Split chunks further if implementation reveals new dependencies.
A1 and F1 are design candidates without a delivery order yet.
FX1 and FX2 are complete; the accepted design and migration evidence are in
the [effect-contract proposal](../internals/effect-contracts-proposal.md) and
[ADR 0057](../internals/decisions/0057-compile-time-effect-contracts.md). The
implementation does not change the current 1.0 release gates.

## Language core

- [x] Signed 64-bit `int`, double-precision `float`, `bool`, byte `string`, and
  `void`, with explicit types and local type inference.
- [x] Compile-time `int.min_value` and `int.max_value` constants.
- [x] Compile-time finite `float.min_value` and `float.max_value` constants.
- [x] Lexical scopes, immutable `val`, mutable `var`, and shadowing.
- [x] Arithmetic, comparisons, and short-circuit boolean operators. Integer
  arithmetic traps on overflow and division by zero.
- [x] `if` as a statement or expression, condition, range, and direct array
  `for` loops, `break`, and `continue`.
- [x] Functions with recursion, explicit and final-expression returns, named
  arguments, and constant defaults. Programs start at `main`.
- [x] Value structs and fixed-size arrays with checked indexing and `.len` on
  arrays, plus compile-time-specialized `[T]` function parameters for calls
  with different fixed lengths.
- [x] String concatenation, comparison, and interpolation of primitive values.
- [x] Fieldless enum declarations with qualified case access, same-type equality, exhaustive matching, and C99 enum values.

- [x] Line comments and multiline block comments.


## Memory and standard library

All future bundled `stdlib/<name>.hlo` modules must support `import <name>;`
from any source directory and expose calls as `<name>.function(...)`.
Standard-library calls require their module prefix; global aliases have been removed. File-relative imports remain for
user modules.

- [x] Lexical arenas with deterministic teardown and runtime-sized buffers.
- [x] Move-only `owned[T]`, bounds-checked read-only `view[T]`, and compile-time
  checks for moves and arena escapes.
- [x] Caller-provided arena capabilities and explicit `in arena_parameter`
  provenance contracts for arena-backed function returns.
- [x] Reusable `owned[buffer]` byte/text buffers with checked byte pushes,
  arena-local growth, clear-and-reuse, and immutable copied string results.
- [x] Standard input/output/error, command-line arguments, exit status,
  whole-file I/O (trapping and recoverable), line-oriented streaming files,
  and checked synchronous child process execution with recoverable launch errors.
- [x] `import math;` with qualified integer helpers, floating-point math, and
  constants `math.PI` and `math.E`, plus `math.to_int` and `math.to_float`.
- [x] Bundled `io` module with qualified console, whole-file, and streaming I/O.
  Calls require `import io;` and the `io.` prefix. Native bindings preserve type and storage rules.
- [x] Bundled `process` module with qualified `arg_count`, `arg_at`,
  `exit_code`, `env`, and `run` calls, including `process.ProcessStatus` and
  `process.ProcessError`. `process.env` returns managed copied values or
  `none` for unset/invalid names. Calls require `import process;` and the
  `process.` prefix; a full environment snapshot remains pending PC3.
- [x] Bundled `arena`, `array`, `buffer`, `text`, `hash`, `io`, and `process` declare their native exports and signatures
  in `.hlo` files; the compiler validates them against runtime intrinsics.
- [x] Concise module-qualified builtin names follow ADR 0042: `arena.new`/
  `destroy`, `array.push`/`pop`/`capacity`, `buffer.new`/`with_capacity`/`len`/
  `capacity`/`clear`/`pop`/`push`/`append`/`string`, and `text.byte`/`slice`.
  Legacy qualified spellings and unqualified calls are rejected, receiver
  forms keep their behavior, and stable reference URLs are preserved.
- [x] Bundled lexical path module with joining, parent, filename, stem,
  extension, and absolute-path inspection. Use `import path;` from any source directory.
- [x] Recoverable filesystem queries and directory operations in bundled `io`:
  `io.exists`, `io.is_file`, `io.is_directory`, `io.read_dir`,
  `io.create_dir`, `io.create_dir_all`, `io.remove_file`, `io.remove_dir`, and
  `io.rename` require the `filesystem` effect, report `io.IoError`, and keep
  `io.read_dir` entries sorted in the caller's explicit arena.
- [x] Recoverable file metadata in bundled `io`: `io.metadata` returns
  `io.FileMetadata` (size, permissions, file/directory flags, and millisecond
  timestamps) with `io.IoError` including host `code` and finer stable kinds.
- [x] File-relative user modules with `pub func`/`pub struct` exports and
  qualified access.


## Compiler and tooling

- [x] Native builds through C99 with `build`, `run`, `emit-c`, and `--version`.
- [x] Source-span diagnostics with caret underlines for frontend errors.
- [x] Bootstrap-only Stage 0 seed plus Stage 1 → 2 fixpoint checks for
  byte-identical compiler C, fixture C, diagnostics, and native behavior across
  the full hosted suite. Hosted Stages 1 and 2 link no `stage0/` compiler
  support files; they use Helio compiler modules plus the narrow internal
  runtime host header.
- [x] Runnable examples, a regression suite, and VS Code syntax highlighting.
- [x] Editor-facing checking and a diagnostics-first language server for VS Code.
  `helio check <file.hlo>` runs the shared frontend without C emission or
  invoking `cc`, returning the same spans and caret diagnostics as `build` and
  `emit-c`. `helio lsp` serves LSP over stdio with request-local source
  overlays for roots and local imports, structured byte-offset diagnostics,
  full-document synchronization, UTF-16/UTF-8 position conversion, debounced
  current-version publishing, module-mode checking for standalone files
  without `main`, and stale diagnostic clearing for open and imported files.
  The local VS Code extension launches the server and renders diagnostics. See the [compiler foundation](../internals/language-server-compiler-foundation-proposal.md),
  [language server integration](../internals/language-server-vscode-proposal.md),
  and [ADR 0039](../internals/decisions/0039-editor-checking-and-language-server.md).
  Completion, hover, navigation, formatting, and code actions remain deferred;
  the current server provides diagnostics only. The hosted implementation of
  checking, overlays, source/module loading, and LSP transport lives in Helio
  (`compiler/compile.hlo` and `compiler/lsp.hlo`) over narrow runtime host
  bindings.

## Additional implemented features

- [x] **Recoverable errors.** Use `option[T]` and `result[T, E]` with explicit
  `tag` or context-typed `some`, `none`, `ok`, and `err` constructors and
  exhaustive `match` for fallible operations.
- [x] **Nested tagged match patterns.** `match` arms may inspect consecutive
  `option` and `result` variants in one recursive pattern, such as
  `ok(some(text))`, `ok(none)`, and `err(error)`. Coverage is exhaustive and
  non-overlapping over the tagged tree, bindings keep payload type, scope,
  move, and lifetime rules, and diagnostics point at the relevant pattern
  before C generation. See [match](../reference/keywords/match.md) and
  [ADR 0038](../internals/decisions/0038-nested-match-patterns.md).
- [x] **Recoverable whole-file I/O.** `io.read_file_result` and
  `io.write_file_result` return `result` values carrying the public
  `io.IoError` struct (`operation`, `kind`, `message`) for path, open, seek,
  size, read, write, flush, close, and partial-write failures. Existing
  trapping APIs and streaming handles keep their contracts.
- [x] **Filesystem queries and directory operations.** `io.exists`,
  `io.is_file`, `io.is_directory`, `io.read_dir`, `io.create_dir`,
  `io.create_dir_all`, `io.remove_file`, `io.remove_dir`, and `io.rename`
  return recoverable results, require the `filesystem` effect, and preserve
  ownership and escape rules. `io.read_dir(path, memory)` returns sorted raw
  entry names excluding `.` and `..` in an `owned[string]` array backed by the
  supplied arena. See [the I/O library](../reference/concepts/io-library.md) and
  [the filesystem example](../examples/io/filesystem_operations.hlo).
- [x] **File metadata and richer file errors.** `io.metadata(path)` follows
  symbolic links and returns `result[io.FileMetadata, io.IoError]` with byte
  size, low POSIX permission bits, regular-file/directory flags, and millisecond
  modification/access/change timestamps. `io.IoError` adds a host error `code`
  and finer stable kinds for cross-device rename, symlink loops, invalid input,
  busy entries, descriptor limits, and oversized files. See
  [the metadata contract](../reference/builtins/metadata.md),
  [the metadata type](../reference/types/file-metadata.md), and
  [the metadata example](../examples/io/file_metadata.hlo).
- [x] **Explicit full-view slices.** `array.slice(source)` creates a
  full-length read-only view of an owned array or view, evaluates `source`
  once, copies no elements, and keeps the owner usable; three-argument slicing
  remains supported. Implicit `owned[T]` to `view[T]` conversion is removed
  from all call arguments, including generic `view[T]` and explicit
  type-argument calls, and a direct owned argument to a view parameter is
  rejected with a diagnostic suggesting `array.slice(...)`. Owned parameters
  still move, existing view arguments pass, buffers are not converted, and
  same-call moves or mutations after an explicit slice borrow are rejected.
  See [views](../reference/concepts/views.md#full-view-slices).
- [x] **Text and parsing.** Byte length, checked byte access and slicing, and
  fallible integer and float parsing through `option[T]` and exhaustive `match`.
  Read-only byte and slice operations also accept concrete receiver calls with
  explicit arguments (`value.byte(i)`, `value.slice(a, b)`). Parenthesis-free
  zero-argument receiver calls cover parsing, array capacity/pop, buffer
  queries and mutations, and single-receiver numeric operations.
- [x] **Fallible early return.** Postfix `?` propagates `none` or a compatible
  `err`; `? else return value` supplies an explicit failure return. This is
  structured control flow, not stack-unwinding exceptions.
- [x] **Standard streams.** `io.read_line()` reads stdin line by line as
  `option[string]`; `io.print`/`io.println` write stdout and `io.eprint`/`io.eprintln`
  write stderr.
- [x] **Streaming files and scoped streams.** Legacy integer `io.file_*`
  streaming calls remain available for explicit trapping control. New code uses
  the move-only `io.Stream` type and `stream read|write|append ... as name`
  scopes with recoverable open/read/write/close errors, guaranteed one close on
  normal and early exits, close-error precedence, and rejection of discarded
  scope results. See
  [scoped streams](../reference/keywords/stream.md) and [ADR 0037](../internals/decisions/0037-recoverable-scoped-streams.md).
- [x] **Nested arena relocation.** `arena.relocate(inner, outer)` promotes an active
  inner lexical arena into its direct enclosing owner without copying;
  existing handles, views, and growable buffers remain valid. The source arena
  is consumed and its teardown responsibility transfers to the destination.
- [x] **Numeric utilities.** Explicit `math.to_int`/`math.to_float` conversions define
  range and rounding behavior; integer bitwise operations and shifts have
  defined semantics while preserving strict typing and checked arithmetic.
- [x] **Scoped temporary text.** Concatenation and interpolation within a
  lexical `arena` allocate immutable temporary text in that arena. The checker
  tracks its provenance, rejects escapes, and permits an associated return
  only through the owning arena capability.
- [x] **Growable typed arrays.** Arena-backed `owned[T]` supports checked
  indexing, push, pop and capacity queries without general generics. Slices
  retain their original storage across growth. See [array.push](../reference/builtins/array-push.md).
- [x] **First-class transferable arena owners.** [Move-only owners](../reference/types/arena-owner.md)
  support bindings, assignment, calls, returns, exclusive scoped borrows and
  out-of-order teardown. [Move-only structs](../reference/types/structs.md#move-only-owner-structs)
  transfer an owner with its associated arrays, views and buffers. Arrays
  and tagged payloads cannot contain owners or owner structs.


## Automatic memory management

The [memory roadmap](../../ROADMAP.md#memory-management) uses phase numbers
independently of the language and library backlog below.

- [x] **Phase 1. Function storage.** Marked functions share one private
  arena per invocation and release it on normal and early exits.
- [x] **Phase 2. Escape analysis.** Local concatenations, interpolations,
  buffer snapshots and input strings can use [automatic storage](../reference/concepts/string-interpolation.md#automatic-text-storage).
- [x] **Phase 3. Loop storage.** [Iteration arenas](../reference/concepts/string-interpolation.md#iteration-storage)
  reclaim temporary text on fallthrough, false conditions, jumps, returns
  and error propagation. Outer bindings can keep their values longer.
- [x] **Phase 4. Returned text.** The caller supplies storage for
  [ordinary returned strings](../reference/concepts/string-interpolation.md#returned-text)
  and strings in copyable structs, fixed arrays, options and results.

Explicit arenas still govern text allocated in them. Uncertain text lifetimes and
retaining stores can use process storage. Reassigning a binding does
not immediately reclaim its previous bytes.


### Phase 5 milestones

[Automatic dynamic collections](../internals/automatic-collections-plan.md)
use iteration or function storage for buffers and arrays of copyable elements
including nested strings. Callers provide storage for fresh owned results. Explicit
arenas remain available for shorter lifetimes.

- [x] **5A. Shared placement.** Represent automatic collection origins separately
  from explicit capabilities and share private cleanup scopes with text.
- [x] **5B. Local construction.** Allow an omitted arena for `alloc`,
  `buffer.new` and `buffer.with_capacity` while preserving explicit-arena forms.
- [x] **5C. Owner and view lifetimes.** Infer the required scope across
  moves, growth, slices, nested loops and control-flow joins.
- [x] **5D. Fresh owned results.** Supply a non-null caller destination
  for proven fresh arrays and buffers. Preserve explicit `in` contracts.
- [x] **5E. Text elements.** Keep bytes valid across insertion, indexing,
  slicing, growth and removal, including text in nested values.

See [open questions](../../ROADMAP.md#open-questions-after-phase-5) for later
ideas about reuse, borrowing, independent lifetimes and generic collections.

## Completed feature milestones

- [x] **EN1. Fieldless enums.** `enum Name { case1, case2 }` declares named,
  distinct, copyable types with a finite set of named cases for token, node,
  type, and other compiler kinds. Cases are selected through the type
  (`Name.case`, or `module.Name.case` for a public module enum), are constant
  expressions including parameter defaults, and compare with `==`/`!=` only
  when both operands have the same enum type. Ordering, arithmetic,
  conversions, printing, and interpolation are rejected. `match` over an enum
  requires qualified case arms covering every case exactly once in any order;
  missing, duplicate, foreign, bare, payload-bearing, and wildcard patterns
  are rejected before C generation. C99 output uses a dedicated `typedef enum`
  with stable module/declaration/case names and zero-based case ordinals, and
  exhaustive matches
  lower to ordered `if`/`else if`/`else` comparisons. Stage 0 seed and hosted
  parsers/checkers share type-kind ABI, case resolution, validation, and
  lowering over the existing model records. See
  [enum](../reference/keywords/enum.md),
  [match](../reference/keywords/match.md), and
  [ADR 0050](../internals/decisions/0050-fieldless-enums.md). Payload-bearing
  variants remain a separate design question. Verified with `make test` (609
  cases plus storage placement and book project/diagnostic checks),
  `make docs-check` (132 canonical reference pages), and
  `make bootstrap-check` (582 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **FX1–FX2. Function effect contracts.** Accepted the
  [design review](../internals/effect-contracts-proposal.md) and implemented
  [ADR 0057](../internals/decisions/0057-compile-time-effect-contracts.md).
  `@uses` declares comma-separated effects (`console`, `filesystem`, `process`,
  `clock`) on ordinary functions; callers must cover callees' effective
  contracts transitively across helpers, imports, recursion, wrappers, generic
  specializations, and entry points. `@provides` is restricted by
  compiler-resolved bundled-library identity to trusted runtime/stdlib
  bindings; user declarations, relative bundled paths, and lookalike paths are
  rejected, and bundled native effects must match the intrinsic catalog.
  Library wrappers may combine `@provides` and `@uses` with body checking
  against their union. Imports alone are pure, defaults stay constant and
  effect-free, and `stream` scopes require `filesystem` for implicit cleanup.
  Missing effects report the call site with an actionable suggested change.
  Enforcement is compile-time only before C emission. Stage 0 parses and
  validates annotations, provider trust, and native effect agreement for
  bootstrap; transitive body checking is hosted-only. Migrated the 24 bundled
  native declarations, 42 hosted compiler functions, examples, cookbook
  recipes/projects, and tests. Verified with `make test` (647 cases including
  storage placement, model, lexer, profile, book projects and diagnostics),
  `make docs-check` (135 canonical reference pages and cookbook indexes), and
  `make bootstrap-check` (647 hosted suite cases per stage plus Stage 0–2
  byte-identical compiler C and hosted fixpoint parity). LSP module-mode
  effect diagnostics are covered by the framed client test.

- [x] **S2. Filesystem queries and directory operations.** Added
  recoverable `io.exists`, `io.is_file`, `io.is_directory`, `io.read_dir`,
  `io.create_dir`, `io.create_dir_all`, `io.remove_file`, `io.remove_dir`,
  and `io.rename` as bundled `io` native operations with `filesystem`
  effect contracts and `io.IoError` results. `io.read_dir(path, memory)`
  returns a sorted `owned[string]` array allocated in the explicit arena with
  move and escape checking; results exclude `.` and `..`, and stable error
  kinds add `not_directory`, `already_exists`, and `not_empty`. Stage 0 and
  hosted catalogs, C99 emitters, runtime helpers, reference pages, cookbook
  lesson, example, and ADR 0058 agree across Stages 0–2. Verified with
  `make test` (650 cases plus placement/model/lexer/profile/book checks),
  `make docs-check` (144 canonical reference pages), and
  `make bootstrap-check` (650 hosted suite cases per stage with byte-identical
  compiler C and matching fixture C, diagnostics, and native behavior).

- [x] **S3. File metadata and richer file errors.** Added recoverable
  `io.metadata(path)` returning `result[io.FileMetadata, io.IoError]` in
  bundled `io` with the `filesystem` effect. `io.FileMetadata` is a copyable
  struct carrying byte size, low POSIX permission mode bits (`07777`),
  regular-file/directory flags, and millisecond epoch
  modification/access/change timestamps; the query follows symbolic links and
  reports missing paths and unresolved links as `stat` errors. Extended
  `io.IoError` with host error `code` (0 for non-host validation failures) and
  stable kinds `cross_device`, `symlink_loop`, `invalid_input`, `busy`,
  `too_many_open_files`, and `file_too_large` across whole-file, metadata,
  query, directory, and stream results. Stage 0 and hosted catalogs, runtime
  records, and C99 emitters agree, and the placeholder metadata type resets
  when `stdlib/io.hlo` supplies the declared public struct. Added focused
  metadata/error/ownership/effect/diagnostic tests, reference pages, cookbook
  lesson, example, and ADR 0059. Verified with `make test` (653 cases plus
  seed-subset, placement, model, lexer, profile, book project and diagnostic
  checks), `make docs-check` (146 canonical reference pages), and
  `make bootstrap-check` (653 hosted suite cases per stage with byte-identical
  compiler C and matching fixture C, diagnostics, and native behavior).

- [x] **PR1. Public process execution.** Added bundled
  `process.run(program, arguments) -> result[process.ProcessStatus,
  process.ProcessError]` plus public `ProcessStatus` (`exit_code`, `signal`)
  and `ProcessError` (`operation`, `kind`, `message`, `code`) structs. The
  contract checks non-empty/NUL-free program and NUL-free `view[string]`
  arguments, passes exact arguments with no shell parsing or `execvp`
  `ENOEXEC` fallback, inherits standard streams/environment/working directory,
  flushes parent stdio, and synchronously waits/reaps the direct child
  (`waitpid` retried on `EINTR`); exec failures cross a close-on-exec pipe and
  the parent reaps that child before returning `err`. Standard input/output
  capture, piping, redirection, environment/cwd overrides, timeouts,
  cancellation, and background children remain outside PR1. Stage 0 and
  hosted catalogs, runtime `HProcessResult` helpers, and C99 emitters agree;
  the compiler-internal SH4 `host_process_run` bridge remains separate.
  Added reference pages, cookbook lesson, runnable example, ADR 0061, and
  focused process-run tests. Verified with `make test` (665 cases),
  `make docs-check` (149 pages), and `make bootstrap-check` (665 cases per
  stage with byte-identical compiler C and matching fixture C, diagnostics,
  and native behavior).

- [x] **PR2. Environment lookup.** Added bundled
  `process.env(name) -> option[string]` with the `process` effect. A valid
  non-empty name without embedded NUL or `=` returns `some(value)` containing
  an independent runtime-managed copy, including `some("")` for explicitly
  empty values; unset variables and invalid names return `none` without
  trapping. Results follow automatic result-text storage and process-storage
  fallback. Stage 0 and hosted catalogs, `HCheckedString` C99 lowering, and
  runtime `h_process_env` helpers agree; the compiler-internal
  `host_getenv` binding remains separate and is not used by public programs.
  Added `process.env` reference and process-library docs, cookbook lesson and
  runnable example, ADR 0062, and focused `process-env` tests. Verified with
  `make test` (668 cases plus seed subset, storage placement, model, lexer,
  profile, CLBG, book project, and book diagnostic checks), `make docs-check`
  (150 canonical reference pages), and `make bootstrap-check` (668 cases per
  stage with byte-identical compiler C and matching fixture C, diagnostics,
  and native behavior).

- [x] **M1. Map key rules, hashing and ownership.** Per
  [ADR 0063](../internals/decisions/0063-map-key-contract.md), map/set keys are
  limited to `int`, `bool`, `string`, and fieldless `enum` values; equality is
  ordinary `==` (byte-exact strings including embedded NUL) and must imply
  equal hashes. Added bundled pure `hash` with `hash.key(value) -> int`,
  deterministic 64-bit SplitMix64/FNV-1a hashing, compile-time rejection of
  `float`, composite, tagged, and scoped/move-only keys, non-retaining
  argument borrowing, and runtime helpers; exact algorithm, ownership, and
  insertion-order iteration implications for M2/M3 are recorded in the ADR.
  Typed sets remain pending M3. Added the focused
  `tests/hash-keys.sh` suite, `doc/examples/basics/key_hashing.hlo`, reference,
  cookbook, and capability updates. Verified with `make test` (671 cases plus
  seed-subset, placement, model, lexer, profile, CLBG, book project, and book
  diagnostic checks), `make docs-check` (152 canonical reference pages), and
  `make bootstrap-check` (671 cases per hosted stage with byte-identical
  compiler C and matching fixture C, diagnostics, and native behavior).

- [x] **M2. Typed maps.** Added the bundled `map` module and the move-only
  arena-backed `map[K, V]` handle with `map.new`, `map.len`, `map.get`,
  `map.set`, `map.remove`, `map.contains`, `map.clear`, `map.keys`, and
  `map.values`. Keys are `int`, `bool`, `string`, or fieldless enums and values
  are copyable non-scoped value types, checked before C generation; unsupported
  keys use the M1 diagnostic and unsupported values are rejected with
  `map value type must be a non-scoped value type, got ...`. Hash/equality
  consistency follows ADR 0063 with open-addressed equality resolution and
  dense insertion-order storage; updates keep the stored key and position,
  removals preserve order, reinsertion appends, and rehashing preserves order.
  String keys and text-bearing values are copied into the backing arena on
  insertion, while lookup and snapshots copy values out independently.
  Automatic/explicit arena storage and fresh returned maps/snapshots use the
  existing collection result rules. Added runtime `HMap` helpers, hosted
  parser/checker/codegen/catalog support, explicit map type diagnostics, focused
  `tests/maps.sh`, map examples, reference/cookbook/capability updates. Verified
  with `make test` (676 cases), `make docs-check` (163 pages), and
  `make bootstrap-check` (676 cases per hosted stage); typed sets (M3) and
  environment snapshots (PC3) remain pending.

- [x] **M3. Typed sets.** Added the bundled `set` module and the move-only
  arena-backed `set[K]` handle with `set.new`, `set.len`, `set.add`
  (`set.insert`), `set.remove`, `set.contains`, `set.clear`, and
  insertion-order snapshots through `set.items` (`set.values`,
  `set.to_array`). Keys use the shared M1 contract (`int`, `bool`, `string`,
  fieldless enums) with the same pre-`cc` diagnostic. Sets are lowered to the
  M2 `HMap` storage, deterministic hashing, equality, collision resolution,
  dense insertion order, and copy-on-insert string key ownership, with a
  one-word membership marker in the value column. Add preserves an existing
  member and position, removal preserves remaining order, reinsertion appends,
  snapshots copy keys out into independent `owned[K]` arrays, and automatic,
  explicit-arena, fresh-return, move, escape, and generic set parameter rules
  match maps. Added runtime `h_set_*` wrappers over `HMap`, hosted
  parser/checker/codegen/catalog support, `tests/sets.sh`, set examples,
  reference/cookbook/ADR 0065 coverage, and synchronized capability records.
  Verified with `make test` (681 cases), `make docs-check` (175 canonical
  reference pages), and `make bootstrap-check` (681 cases per hosted stage with
  byte-identical compiler C and matching fixture C, diagnostics, and native
  behavior).

- [x] **CG1. C99 backend output quality.** Implemented per
  [ADR 0060](../internals/decisions/0060-c99-backend-output-quality.md). Both C
  emitters mark functions and required types reachable from `main` (plus
  internal compiler host ABI roots), filter declarations/definitions/type
  emission through recursion and generic specializations, derive collision-free
  identifiers from module identity, declaration name and concrete arguments,
  sort output deterministically, reset temporary/local numbering per function,
  render logical project-relative and bundled-module diagnostic paths by
  default in generated C, and support `--strip-paths` for frontend diagnostics.
  Discarded assignment stores avoid result reads, necessary `(void)`
  suppression remains, and zero initialization is omitted only for fully
  assigned branches/aggregates. All checked integer arithmetic and boundary
  traps remain unchanged; no `@unchecked` feature was added. Verified with
  focused reachability/name/order/path/hygiene/arithmetic regressions,
  `make test` (662 cases), `make docs-check` (146 canonical reference pages),
  and `make bootstrap-check` (662 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **I1. Direct array iteration.** Support `for value in collection` for
  fixed arrays, owned arrays and views. Bind elements immutably, evaluate the
  collection once, and support `break` and `continue`. Preserve range and
  condition loops. Define borrowing and ownership rules for noncopyable
  elements and reject conflicting mutation or moves during iteration.
  Keep indexed loops available when an index is needed. Both parsers and
  checkers share the loop shape; named fixed and owned collections (including
  the named owner of a direct `array.slice(...)` collection expression) are
  borrowed read-only for the loop while named view aliases remain independent,
  conflicting mutation or moves are rejected, and
  noncopyable element collections are rejected rather than moved from. C
  lowering freezes the collection once, reads elements in index order, copies
  active text leaves through iteration/function storage, and reuses loop
  cleanup for break, continue, return, and fallthrough. Verified with
  `make test` (588 cases plus storage placement and book project/diagnostic
  checks), `make docs-check` (131 canonical reference pages), and
  `make bootstrap-check` (563 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **Editor checking and diagnostics-first language server.** Added the
  request-local `helio_check` boundary with structured byte-offset diagnostics,
  source overlays for roots and imports, distinct host failures, and
  allocation/arena cleanup after malformed source or import graphs; `helio
  check` exposes the disk-backed CLI. `helio lsp` provides LSP stdio framing,
  full-document sync, debounced rechecks, UTF-16 positions with negotiated
  UTF-8 support, imported-file diagnostics and stale clearing, and survives
  source, protocol, and repeated request failures without writing temporary
  project files or invoking `cc`. The local VS Code extension launches the
  server and renders diagnostics with no server-side external dependency.
  Stage 0–2 checking behavior and diagnostics agree; diagnostics-only scope is
  explicit in the references and editor README. Verified with `make test`
  (555 cases plus storage placement and book project/diagnostic checks),
  `make docs-check` (131 canonical reference pages), and
  `make bootstrap-check` (530 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2), plus a local
  VS Code client smoke run against the real server with a mock extension host.

- [x] **H1. Context-typed result and option constructors.** `some(value)`,
  `none()`, `ok(value)`, and `err(value)` construct tagged values when one
  `option` or `result` type is expected by a function return, typed binding,
  call argument, assignment, struct field, array literal, conditional branch,
  nested tag payload, or `? else return` fallback. Ambiguous calls diagnose the
  explicit `tag` form, user functions with the same names keep ordinary call
  semantics, and payload checks, evaluation once, moves, and scoped lifetimes
  match explicit `tag`. Verified with `make test` (507 cases plus storage
  placement and book project/diagnostic checks), `make docs-check`, and
  `make bootstrap-check` (483 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **H2. Explicit full-view slices.** `array.slice(source)` returns a
  full-length read-only view of an owned array or view, evaluates `source`
  exactly once, copies no elements, and leaves the owner usable; three-argument
  slicing keeps working. Implicit `owned[T]` to `view[T]` conversion is removed
  from calls, including generic `view[T]` and explicit type-argument calls;
  direct owned arguments to view parameters fail with a diagnostic suggesting
  `array.slice(...)`. Owned parameters still move, existing view arguments
  pass, bindings/fixed arrays/tagged payloads and buffers do not convert, and
  returned input views remain rejected. Source-order evaluation and same-call
  move or mutation conflicts after explicit slice borrows are preserved across
  slice and call arguments. Stage 0 and hosted paths share matching, borrow
  tracking, and diagnostics; full-view slices lower through `h_view_slice`
  with a single frozen source. Verified with `make test` (544 cases
  plus storage placement and book project/diagnostic checks), `make docs-check`,
  and `make bootstrap-check` (519 cases per stage; compiler C,
  fixture C, diagnostics, and native behavior agree across Stages 0–2).

- [x] **P1. Nested tagged match patterns.** Match arms inspect consecutive
  `option` and `result` payloads recursively (`ok(some(x))`, `ok(none)`,
  `some(ok(x))`, and deeper) with exhaustive, non-overlapping coverage,
  payload type checks, arm-scoped bindings, move/escape preservation, and
  single subject evaluation. Stage 0 and hosted parsers build recursive
  pattern nodes; shared validation reports nested missing paths and overlaps
  before C lowering into nested tag branches. No `defer` statement was added;
  scoped streams retain their cleanup contract. Verified with `make test` (553
  cases plus storage placement and book project/diagnostic checks),
  `make docs-check` (129 reference pages), and `make bootstrap-check` (528
  cases per stage; compiler C, fixture C, diagnostics, and native behavior
  agree across Stages 0–2).

- [x] **S0. Qualified standard libraries.** Added `arena`, `array`, `buffer`,
  and `text` stdlibs and removed global compatibility aliases, including
  unqualified I/O, process, and math calls. Numeric conversions are
  `math.to_int` and `math.to_float`; global `int(...)` and `float(...)` calls
  are removed. Qualified APIs preserve intrinsic ownership, lifetime, and
  allocation checks. Callers, references, book recipes, examples, editor
  syntax, and tests are migrated. Verified with `make test` (472 cases plus
  storage placement and book project/diagnostic checks), `make docs-check`,
  and `make bootstrap-check` (449 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **S0b. Concise qualified builtin names.** Per [ADR 0042](../internals/decisions/0042-unprefixed-qualified-builtin-names.md),
  `arena` exports `new`/`destroy`, `array` exports `push`/`pop`/`capacity`,
  `buffer` exports `new`/`with_capacity`/`len`/`capacity`/`clear`/`pop`/`push`/`append`/`string`,
  and `text` exports `byte`/`slice`. The legacy qualified spellings are
  rejected with no aliases. Receiver forms and stable builtin reference URLs
  remain, while local bindings named `text` still work as receivers and keep
  module-arity qualified calls distinct. Verified with `make test` (572 cases
  plus storage placement and book project/diagnostic checks), `make docs-check`
  (131 reference pages), and `make bootstrap-check` (547 cases per stage).

### Completed tuple milestones

These complete part of the still-active syntax-only tuple destructuring and
multiple returns milestone in the [feature checklist](../features.md#remaining-work-in-priority-order).

- [x] **Milestone 1. Primitive tuple syntax and multiple returns.** Nested
  declaration and assignment patterns, wildcards, parallel tuple literals,
  multiple returns, forwarding, and tuple-returning calls work with `int`,
  `float`, or `bool` leaves.
- [x] **Milestone 2. Text leaves in tuple literals and destructuring (T1).**
  Nested literal declarations and assignments accept `string` leaves
  alongside `int`, `float`, and `bool`, including interpolation,
  concatenation, scalar string-returning calls, wildcards, and swaps.
  Automatic text placement, arena provenance, and assignment/return escape
  checks apply to every string leaf, and tuple lookahead skips interpolated
  strings in both parsers. Verified with `make test` (482 cases plus storage
  placement and book project/diagnostic checks), `make docs-check`, and
  `make bootstrap-check` (457 cases per stage; compiler C, fixture
  C, diagnostics, and native behavior agree across Stages 0–2).
  - [x] **T1 regression follow-up.** Destructured temporary text retains its
    value after its iteration, function or inner arena ends. Passing it to a
    retaining callee or retaining it in a non-automatic store keeps process
    storage placement, while owned array fills, pushes and element writes copy
    active text bytes into the array's backing arena. Verified across Stages
    0–2 with focused suite cases, placement-report assertions, `make test`
    (493 cases plus storage placement and book checks), `make docs-check`, and
    `make bootstrap-check` (468 cases per stage).
- [x] **Milestone 3. Text return shapes, forwarding and caller storage (T2).**
  Return shapes accept `string` leaves alongside `int`, `float`, and `bool`.
  Text-bearing tuple results use one caller-selected destination shared by
  their string leaves, direct concatenation and interpolation build there,
  borrowed leaves copy before return, and forwarding passes the destination
  through. Destructuring calls join string target demands across function,
  iteration, caller-result, and process storage, owned collection writes keep
  copying into their backing arena, and tuple return leaves reject explicit
  arena escapes. Explicit `in arena` clauses remain limited to scalar string
  and scoped results, and resource or view leaves remain pending in T3–T5.
  Verified with `make test` (565 cases plus storage placement and book
  project/diagnostic checks), `make docs-check` (131 reference pages), and
  `make bootstrap-check` (540 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **E1. Concrete receiver calls with explicit arguments.** Built-in
  read-only string operations accept receiver syntax with explicit positional
  arguments: `value.byte(index)` and `value.slice(start, end)`. Qualified
  `text.byte` and `text.slice` and the zero-argument parsing receiver
  forms remain unchanged. Receiver expressions evaluate once before explicit
  arguments, slice provenance follows the receiver, parentheses are required,
  and no `text` import is needed. A local binding named `array` resolves as a
  string receiver for `array.slice(...)`, while qualified `array.slice(...)`
  calls and imported local-module basenames keep their qualified meaning. Both
  parsers, checkers, and the C bridge carry the receiver marker so diagnostics,
  generated C and native behavior agree across Stages 0–2. General read-only
  builtin migrations, parenthesis-free
  calls, mutating or consuming receivers, collection receiver APIs and
  user-defined extensions remain in E2–E7. Verified with `make test`
  (491 cases plus storage placement and book project/diagnostic
  checks), `make docs-check`, and `make bootstrap-check` (466 cases
  per stage; compiler C, fixture C, diagnostics, and native behavior agree
  across Stages 0–2).

- [x] **E2. Parenthesis-free zero-argument calls.** Built-in zero-argument
  receiver calls accept both `value.member` and `value.member()` and evaluate
  the receiver once. The supported built-in forms cover text parsing, array
  `.capacity`/`.pop`, buffer `.len`/`.capacity`/`.string`/`.clear`/`.pop`, and
  numeric `.to_int`/`.to_float`/`.abs`/`.isqrt`/`.sqrt`/`.floor`/`.ceil`/
  `.round`/`.sin`/`.cos`, without requiring the corresponding library import.
  Ordinary struct fields and string/array `.len` keep field precedence when
  parentheses are omitted; array `.pop` requires a mutable `var` binding,
  buffer operations borrow their handle, and qualified calls keep their
  imports and precedence. Explicit-argument `.byte(...)`/`.slice(...)` and
  existing parsing spellings remain unchanged. Both parsers resolve
  parenthesized zero-argument receivers, and the shared checker selects
  type-dependent operations such as buffer/array `.capacity` and int/float
  `.abs` across Stages 0–2. User-defined extensions, explicit-argument
  collection receivers, chaining, and consuming receivers remain in E3–E7.
  Verified with `make test` (572 cases plus storage placement and book
  project/diagnostic checks), `make docs-check` (131 reference pages), and
  `make bootstrap-check` (547 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

## Completed iteration tracker

Completed chunks and their recorded priorities and dependencies:

| Done | Priority | Chunk | Scope | Complexity | Depends on |
| --- | ---: | --- | --- | --- | --- |
| [x] | — | H1 | Context-typed result/option constructors and concise explicit failure fallback | 3/5 | — |
| [x] | — | H2 | Explicit `array.slice(source)` full views and checked rejection of implicit owned-to-view call arguments | 4/5 | — |
| [x] | — | H3a | Recoverable whole-file I/O with typed errors | 3/5 | — |
| [x] | — | H3b | Recoverable scoped streams and guaranteed cleanup | 5/5 | H3a design |
| [x] | — | P1 | Exhaustive nested `option`/`result` match patterns with non-overlapping coverage and move/lifetime safety | 3/5 | — |
| [x] | — | S0 | Move public builtins into qualified standard libraries and remove global aliases | 4/5 | — |
| [x] | — | S0b | Remove repeated module prefixes from qualified builtin names (ADR 0042) | 2/5 | S0 |
| [x] | — | T0 | Primitive tuple patterns and multiple returns | 4/5 | — |
| [x] | — | T1 | Text leaves in tuple literals and destructuring | 3/5 | — |
| [x] | — | T2 | Text return shapes, forwarding and caller storage | 4/5 | T1 |
| [x] | — | CG1 | C99 backend reachability, stable naming, path stripping and emission hygiene | 4/5 | — |
| [x] | — | E0 | Built-in string parsing receiver forms | 2/5 | — |
| [x] | — | E1 | Concrete receiver calls with explicit arguments | 3/5 | — |
| [x] | — | E2 | Parenthesis-free zero argument calls | 2/5 | E1 |
| [x] | — | I1 | Direct iteration over fixed arrays, owned arrays and views | 4/5 | — |
| [x] | — | S1 | Path manipulation | 2/5 | — |
| [x] | 7 | FX1 | Review function effect contracts, trusted providers and migration cost | 5/5 | — |
| [x] | 8 | FX2 | Implement and migrate compile-time effect checking if the design is accepted | 5/5 | FX1 |
| [x] | — | S2 | Filesystem queries and directory operations | 3/5 | — |
| [x] | — | S3 | File metadata and richer file errors | 3/5 | — |
| [x] | — | M1 | Map key rules, hashing and ownership | 4/5 | — |
| [x] | — | M2 | Typed map implementation | 4/5 | M1 |
| [x] | — | M3 | Typed sets using the map implementation | 3/5 | M2 |
| [x] | 11 | PR1 | Public process execution with arguments, exit status, and recoverable launch errors | 4/5 | — |
| [x] | — | PR2 | Public environment lookup with managed copied values and invalid-name rejection | 2/5 | — |
| [x] | — | SH1 | Move compiler data model into Helio | 5/5 | — |
| [x] | — | EN1 | Fieldless enums for compiler kinds | 3/5 | — |
| [x] | 3 | SH2 | Move semantic and layout helpers into Helio | 5/5 | SH1 |
| [x] | 4 | SH3 | Move ordered C99 emission into Helio | 5/5 | SH1 |
| [x] | — | SH4 | Move host services, check, and LSP into Helio | 5/5 | SH1 |
| [x] | — | SH5 | Minimize the seed and verify the full hosted fixpoint | 5/5 | SH2, SH3, SH4 |
| [x] | — | SH6 | Profile and optimize hosted self-compilation while preserving byte-identical bootstrap output | 4/5 | SH5 |
| [x] | — | SH7 | Investigate hosted self-compilation memory with reproducible phase/allocation attribution, evidence-ranked optimizations, and measured improvements under safety, performance-regression, and byte-identical bootstrap gates | 4/5 | SH6 |
