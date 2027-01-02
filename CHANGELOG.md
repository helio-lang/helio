# Release notes

Helio is pre-1.0. Breaking language and compiler changes may occur between
releases. The version reported by the compiler comes from
[stage0/version.h](stage0/version.h); the Git tag identifies the exact release
snapshot. `v1.0.0` is the planned first stable release, gated on full
self-hosting, core capabilities, and stability as defined in the
[v1.0.0 target](ROADMAP.md#v100-target).

## 0.3.21-dev (unreleased; after v0.2.0)

- Typed sets (M3): added bundled `set` with `set.new`, `set.len`, `set.add`
  (`set.insert`), `set.remove`, `set.contains`, `set.clear`, and
  insertion-order snapshots through `set.items` (`set.values`,
  `set.to_array`) over the move-only, arena-backed `set[K]` handle. Sets reuse
  the M2 `HMap` storage, deterministic hashing, language equality, and
  collision-resolution model, with a one-word membership marker in the map
  value column. Supported `int`, `bool`, `string`, and fieldless enum keys are
  checked before C generation with the shared M1 key diagnostic; string keys
  copy into the set arena on first insertion, additions preserve existing
  member position, removals preserve remaining order, reinsertion appends, and
  snapshots copy keys out independently. Automatic/explicit arenas, fresh
  returned sets and snapshots, move/escape checks, indexing/direct-iteration
  diagnostics, and generic set parameters follow the existing map and owned
  collection rules. Added runtime `h_set_*` wrappers over `HMap`, hosted
  parser/checker/emitter/catalog support, focused `tests/sets.sh`, set examples,
  reference/cookbook/ADR 0065 coverage, and updated capability/backlog records.
  Environment map snapshots (PC3) remain pending. Verified with `make test`
  (681 cases), `make docs-check` (175 canonical reference pages), and
  `make bootstrap-check` (681 cases per hosted stage with byte-identical
  compiler C and matching fixture C, diagnostics, and native behavior).

## 0.3.20-dev (unreleased; after v0.2.0)

- Typed maps (M2): added bundled `map` with `map.new`, `map.len`, `map.get`,
  `map.set`, `map.remove`, `map.contains`, `map.clear`, `map.keys`, and
  `map.values` over the move-only, arena-backed `map[K, V]` handle. Supported
  `int`, `bool`, `string`, and fieldless enum keys and copyable non-scoped
  values are checked before C generation; unsupported keys use the M1 key
  diagnostic. Open-addressed deterministic hashing resolves collisions through
  language equality while dense entry storage preserves insertion order across
  updates, removals, reinsertion, and rehashing. String keys and text-bearing
  values copy into the map arena on insertion; lookup and key/value snapshots
  copy elements out independently, with automatic/explicit arena and fresh
  return support. Added runtime `HMap` helpers, hosted parser/checker/emitter
  lowering, focused `tests/maps.sh`, reference/cookbook/example coverage, and
  updated capability/backlog records. Typed sets (M3) and environment map
  snapshots (PC3) remain pending. Verified with `make test`, `make docs-check`,
  and `make bootstrap-check`.

## 0.3.19-dev (unreleased; after v0.2.0)

- Map key rules, hashing and ownership (M1): defined the map/set contract for
  supported keys (`int`, `bool`, `string`, fieldless enums), `==`-consistent
  deterministic hashing, copy-on-insert key ownership, and insertion-ordered
  iteration in ADR 0063. Added bundled pure `hash` with `hash.key(value)` for
  those key types, deterministic SplitMix64/FNV-1a runtime helpers, and
  compile-time rejection of `float`, composites, tagged values, and scoped or
  move-only keys before `cc`. Maps and sets remain M2/M3. Added focused
  `tests/hash-keys.sh` coverage, reference/cookbook/example updates, and
  capability/backlog records. Verified with `make test`, `make docs-check`,
  and `make bootstrap-check`.

## 0.3.18-dev (unreleased; after v0.2.0)

- Environment lookup (PR2): added bundled
  `process.env(name: string) -> option[string]` with the `process` effect.
  Valid names return `some(value)` containing an independent managed string
  copy, preserving explicitly empty values as `some("")`; unset variables and
  invalid names (empty, embedded NUL, or `=`) return `none` without trapping.
  Results follow automatic result-text storage and process-storage fallback.
  Stage 0 and hosted catalogs, runtime `h_process_env` helpers, and C99
  lowering agree, while the compiler-internal `host_getenv` bridge stays
  private and separate. Added reference pages, cookbook lesson, runnable
  example, ADR 0062, and focused `process-env` tests. The full environment
  snapshot as a typed map remains pending as PC3 until maps exist.

## 0.3.17-dev (unreleased; after v0.2.0)

- Public process execution (PR1): added bundled `process.run(program,
  arguments) -> result[process.ProcessStatus, process.ProcessError]` with
  public `ProcessStatus` (`exit_code`, `signal`) and `ProcessError`
  (`operation`, `kind`, `message`, `code`) structs. The API checks non-empty
  and NUL-free program/argument strings, passes exact `view[string]`
  arguments without shell parsing or `execvp` `ENOEXEC` fallback, inherits
  standard streams/environment/working directory, flushes parent stdio, and
  synchronously waits for and reaps the direct child. Launch failures are
  recoverable validation, spawn, exec, and wait errors; exec failures are
  reported through a close-on-exec pipe and the child is reaped before `err`
  returns. Compiler-internal `cc` invocation remains the separate
  `host_process_run` host bridge. Added Stage 0 and hosted catalog/emitter
  support, runtime `HProcessResult` helpers, focused process-run tests,
  reference pages, cookbook lesson, runnable example, and ADR 0061. Verified
  with `make test`, `make docs-check`, and `make bootstrap-check`.

## 0.3.16-dev (unreleased; after v0.2.0)

- macOS strict-C99 build fix: `runtime/helio_rt.h` now defines
  `_DARWIN_C_SOURCE` before system includes so Apple Clang exposes the
  `st_*timespec` fields used by `io.metadata` during Stage 0 and hosted builds,
  preserving Linux and macOS timestamp behavior. Added a compile regression
  check for the Darwin `struct stat` field selection.

- C99 backend output quality (CG1): generated C now emits only functions and
types reachable from `main` (plus checked internal compiler host ABI roots),
uses stable collision-free identifiers derived from module identity,
declaration name and concrete generic arguments, resets temporary numbering
per function, sorts reachable declarations deterministically, omits discarded
assignment-result reads and unnecessary zero initialization when all paths
assign, and renders generated runtime diagnostics with logical project-relative
and bundled-module paths. Added explicit `--strip-paths` to `build`, `run`,
`emit-c`, and `check` for stripping frontend diagnostics too; checked integer
arithmetic, failure behavior, float lowering, runtime APIs, and Stage 0–2
parity are preserved. Added focused regression tests, reference/cookbook
coverage, and accepted ADR 0060.

- File metadata and richer errors (S3): added recoverable `io.metadata(path)`
  returning `result[io.FileMetadata, io.IoError]` with byte size, low POSIX
  permission bits, regular-file/directory flags, and millisecond
  modification/access/change timestamps. Extended `io.IoError` with a host
  error `code` integer and added stable kinds `cross_device`, `symlink_loop`,
  `invalid_input`, `busy`, `too_many_open_files`, and `file_too_large`, with
  matching hosted and Stage 0 catalogs, runtime helpers, and C99 lowering.
  Added focused metadata/error/effect/diagnostic tests, reference pages,
  cookbook lesson, runnable example, and ADR 0059. Verified with `make test`,
  `make docs-check`, and `make bootstrap-check`.

- Filesystem queries and directory operations (S2): added recoverable
  `io.exists`, `io.is_file`, `io.is_directory`, `io.create_dir`,
  `io.create_dir_all`, `io.remove_file`, `io.remove_dir`, `io.rename`, and
  `io.read_dir` with the `filesystem` effect and `io.IoError` results.
  `io.read_dir(path, memory)` returns a sorted `owned[string]` array allocated
  in the supplied arena, excluding `.` and `..`, with move and escape rules
  preserved. Extended `io.IoError` with the `not_directory`, `already_exists`,
  and `not_empty` kinds, updated both compiler catalogs and C99 emitters, and
  added focused filesystem/ownership/diagnostic tests, reference pages,
  cookbook lesson, runnable example, and ADR 0058. Verified with `make test`,
  `make docs-check`, and `make bootstrap-check`.

- CLBG benchmarks: added Helio implementations of the standard
  `fannkuch-redux` (default `N=10`) and `mandelbrot` (default `N=4000`, binary
  PBM P4) kernels with independently authored matched C baselines, a
  correctness-gated `benchmarks/clbg.sh` runner using `benchmarks/timer.c`,
  expected SHA-256 stdout checks, CLI/parity gates, `-ffp-contract=off` for
  Mandelbrot, and a measured-versus-unmeasured
  [CLBG scoreboard](benchmarks/SCOREBOARD.md) with host/compiler/flags
  recorded. Existing benchmark workloads are preserved.

- Compile-time function effect contracts (FX1 and FX2 complete): added
  `@uses effect, ...` on ordinary functions and trusted `@provides effect` on
  bundled native declarations and standard-library wrappers, with the catalog
  `console`, `filesystem`, `process`, and `clock`. Calls are checked
  transitively at compile time across helpers, imports, recursion, wrappers,
  generics, and entry points; unannotated functions are pure, unused declared
  effects are allowed, defaults remain constant/pure, and `stream` scopes
  require `filesystem` for implicit open/close. Trusted provider identity comes
  from the compiler-resolved bundled-library loader; user sources, imported
  user modules, relative bundled paths, and lookalike directories cannot use
  `@provides`, and native signatures must match the runtime binding effect
  table. Missing-effect diagnostics report the call site, missing effect(s),
  and a suggested `@uses` change. Migrated the bundled `io`/`process`
  declarations, hosted compiler, examples, cookbook, and regression fixtures;
  added positive/negative coverage plus LSP module-mode diagnostics. Stage 0
  parses and validates annotations/trust/native contracts while transitive body
  checking stays hosted; Stage 0–2 compiler C remains byte-identical. See
  [ADR 0057](doc/internals/decisions/0057-compile-time-effect-contracts.md) and
  the [reference](doc/reference/concepts/effect-contracts.md).

- 0.3.12-dev history: see the entries below for SH7 and SH6 work included in
  this development series.

- Self-compilation memory investigation (SH7 complete): added opt-in phase and
  allocation profiling to the tracked benchmark and removed redundant
  span-text snapshot copies through the existing validated model accessor.
  On the recorded same-host five-run comparison, peak RSS fell 67.9% for
  `emit-c` and 42.1% for `build`, while median wall and CPU times improved.
  Stage 0–2 compiler C remained byte-identical, and the hosted regression
  suite passed at both stages. Methodology and residual candidates are in
  `benchmarks/README.md` and `doc/features/workstreams/self-compilation-memory.md`.

- Self-compilation performance (SH6 complete): added
  `benchmarks/self-compile.sh`, a reproducible baseline/candidate benchmark and
  verification gate that reports median wall, CPU, peak RSS, and child `cc`
  time separately for hosted `emit-c` and `build` on the compiler bundle, and
  captures compiler C plus hosted suite fixture C, diagnostics, and native
  behavior for byte comparison. Internal `--bootstrap-compiler` builds now use
  `-O1` for the generated compiler C while public `build` flags and emitted C
  remain unchanged. `compiler/model.hlo` scatters handle-registry hashing to
  eliminate pathological linear-probe clustering, and `compiler/lexer.hlo`
  dispatches token labels by length without changing the seed token ABI.
  Recorded measurements and methodology are in
  `doc/features/workstreams/self-compilation-performance.md`,
  `benchmarks/README.md`, and ADR 0056; Stage 0–2 compiler C and hosted
  fixture/diagnostic/native behavior remain byte-identical. No language
  features were added.

- Minimal seed and full hosted bootstrap fixpoint (SH5 complete): Stage 0 is
  now a bootstrap-only C seed that builds the hosted compiler bundle from one
  root compilation unit plus the bundled `arena`, `array`, `buffer`, `io`,
  `process`, and `text` imports in internal mode. Local source modules,
  overlays, public CLI builds, `check`, `lsp`, `run`, `math`/`path` imports,
  and user-facing host services are rejected by the seed and live only in the
  hosted compiler. Dead C bridge files (`stage0/check.c`, `lsp.c`, `parser.c`,
  and `semantics.c`) were removed. Unused C language policy (enums, stream
  scopes, `?`, tags, nested/qualified matches, collection `for`, tuple
  assignment/literal destructuring, open arrays, generic defaults, qualified
  types, stream API calls, math builtins, and local-module lookup) was removed
  and is rejected by focused `tests/seed-subset.sh` negatives. Model
  allocation/copy policy moved into `compiler/context.hlo`, and line
  indentation moved into `compiler/codegen_c.hlo`; `runtime/helio_host.h` now
  retains only narrow model-context marshalling primitives, the request-error
  guard, the C99 output stream buffer, and OS/process/stdio/time bindings.
  `tests/host-shim.sh` machine-checks exact host-header allowlists and the
  hosted compiler C include/dependency closure, with its C-boundary verification
  limit documented. The bootstrap oracle now
  verifies Stage 1 -> Stage 2 byte-identical compiler C and runs the complete
  hosted regression suite, including local modules, `check`, and LSP, on both
  hosted stages without the old bootstrap-suite omissions. Stage 0–2 compiler C
  emission remains byte-identical. See ADR 0055, which supersedes ADR 0009's
  Stage 0–2 full-suite parity contract.

- Host services, checking, and LSP in Helio (SH4 complete): source loading and
  overlays, module resolution and parsing orchestration, request-local check
  recovery, temporary files, process spawning and compiler-internal `cc`
  invocation, and stdio LSP transport now live in Helio modules
  (`compiler/bridge.hlo`, `program.hlo`, `compile.hlo`, and `lsp.hlo`). The
  native intrinsic catalog and program/model state setup moved into
  `compiler/program.hlo`; the hosted parser/checker adapters moved into Helio
  over the model graph. Only narrow internal runtime bindings remain in
  `runtime/helio_host.h`: borrowed model-context marshalling, the codegen output
  stream, request-local error/recovery guards, and OS/process/stdio/time
  primitives. Hosted Stages 1 and 2 now compile a single generated C unit
  against `runtime/` only and link no `stage0/` compiler support files.
  Source-overlay, check, import/module, temporary-file cleanup, native compiler
  invocation, and LSP behavior remain byte- and output-compatible across
  Stages 0–2; model layout adds a private runtime-state record and `Program`
  state field for parser/checker state. Stage 0 keeps its compact C seed
  implementations until SH5.

- C99 emission in Helio (SH3 complete): `compiler/codegen_c.hlo` now performs
  the ordered C99 traversal over the Helio-owned model graph, covering type and
  aggregate declarations, return-shape typedefs, function declarations and
  bodies, statements and control flow, temporaries, arena and stream cleanup
  scopes, calls and builtin lowering, interpolation, diagnostics, and
  translation-unit assembly. Hosted `stage0/codegen.c` only streams output
  through narrow bridge primitives and invokes the Helio emitter; its C
  traversal remains compiled only into the Stage 0 bootstrap seed until SH5.
  Narrow request-scoped bridge primitives add durable model-string copies, C99
  hex float literal spelling, and streamed output, while diagnostics continue
  through the Helio renderer. Generated C, diagnostics, and native behavior
  remain byte-for-byte identical across Stages 0–2, with focused SH3 emission
  regression coverage. Hosted compilers still retain thin bridge adapters,
  module/source loading, builtin installation, request-local checking, and host
  services for SH4–SH5.

- Compiler float-literal validation (SH2): the hosted parser now owns
  the finite/range decision in Helio over a narrow bounded `strtod` status
  primitive, replacing the C `valid_float` semantic helper and bridge. Bounded
  token spans, `errno == ERANGE`, overflow, underflow-to-zero, and nonzero
  subnormal acceptance match Stage 0; `text.parse_float` retains its stricter
  all-`ERANGE` rejection. The Stage 0 seed parser and codegen use the same
  bounded runtime primitive. Expected diagnostics and generated C are
  unchanged, and boundary tests cover maximum, minimum normal, subnormal,
  overflow, underflow, and range-error parsing differences.
- Compiler semantic and layout helpers (SH2 complete): `compiler/semantics.hlo`
  now owns type predicates, equality, and interning; generic specialization and
  cloning; aggregate type ordering and owner/lifetime validation; move
  snapshots and call-scoped borrow frames; declaration validation and entry
  discovery; receiver/enum/nested-match resolution; and automatic text and
  collection placement analysis over the Helio-owned model graph through narrow
  model primitives. Hosted C keeps thin bridge adapters, the builtin catalog,
  module/source loading, ordered C99 emission, and host services; Stage 0 keeps
  the C seed implementations until SH5. Diagnostics, generated C, and native
  behavior match across Stages 0–2, and focused regression coverage was added
  for the migrated helpers.

- Fieldless enums: `enum Name { case1, case2 }` declares a distinct named
  value type with qualified case access (`Name.case`, and `module.Name.case`
  for public module enums), `==`/`!=` equality within one enum, and
  exhaustive `match` arms that must cover every case exactly once. Values copy
  like other scalar values and store in structs, arrays, options, results, and
  generic value types. No payload variants, ordering, numeric conversion, or
  implicit formatting are included. C99 output uses a dedicated `typedef enum`
  with unique case constants; Stage 0 and hosted parsers/checkers agree.
  Single-case enum matches evaluate the subject once and compile cleanly under
  strict C99 warnings.
- Language-server module checking: open documents are checked in module mode,
  so compiler and user modules without `main` no longer report `missing main
  function` in VS Code while module bodies still receive full diagnostics.
  `main` is validated when present, and `build`, `run`, `emit-c`, and `check`
  continue to require it for the root file.

- Compiler model work (SH1 complete): `compiler/model.hlo` now owns the
  hosted compiler record graph, authoritative variable-width layout table,
  field/span/string storage, links, record construction/mutation/copying,
  argument slots, `Program`/`Source` collections, and typed handle registry.
  Hosted C has opaque records and reaches Helio storage through generated
  accessors using borrowed graph capabilities; zero required records, wrong
  kinds, invalid indices, and stale sessions fail before access. Stage 0 keeps
  compact C value records only as its bootstrap seed. Model tests cover layout,
  fields, spans, strings, arrays, copies, graph/table growth, and malformed
  sessions; SH2–SH5 tracked the remaining C helpers, lowering, host services,
  and seed reduction (SH2 is now complete).

- Defined the `v1.0.0` release target: full self-hosting in `0.x`, followed by
  core collections, file and process operations, TCP networking, safe threads,
  and language stability. The roadmap and feature checklist track the gates.

- Direct array iteration: `for value in collection` iterates fixed arrays,
  `owned[T]` arrays, and `view[T]` views with an immutable element binding,
  single collection evaluation, and `break`/`continue`. Iterating a named fixed
  or owned collection borrows it read-only for the loop and rejects conflicting
  mutation or moves; range and condition loops are unchanged.

- Editor-facing checking: `helio check <file.hlo>` runs the shared frontend
  without C emission or invoking `cc`, preserving caret diagnostics and exit
  statuses. The internal check boundary supports in-memory overlays for roots
  and local imports, structured byte-offset diagnostics, and request cleanup
  after source or host failures.
- Diagnostics-only language server: `helio lsp` speaks stdio LSP with
  full-document sync, debounced current-version diagnostics, UTF-16 (and
  negotiated UTF-8) ranges, imported-file diagnostics, stale clearing, and
  isolation across workspace folders. The local VS Code extension now launches
  the server and renders diagnostics; completion and navigation remain future
  work.
- Breaking: public library calls now require imports and module prefixes. Added
  `arena`, `array`, `buffer`, and `text`; removed global I/O, process, storage,
  text, and math aliases. Conversions are `math.to_int` and `math.to_float`.
- Breaking: module-qualified builtins drop repeated module prefixes. `arena`
  exports `new`/`destroy`, `array` exports `push`/`pop`/`capacity`, `buffer`
  exports `new`/`with_capacity`/`len`/`capacity`/`clear`/`pop`/`push`/`append`/`string`,
  and `text` exports `byte`/`slice`; signatures, behavior, and receiver forms
  are unchanged. The legacy qualified spellings are rejected without aliases,
  and stable builtin reference URLs are preserved.
- Context-typed `some(value)`, `none()`, `ok(value)`, and `err(value)` construct
  options and results where one expected tagged type is known, including
  function returns, typed bindings, call arguments, assignments, struct fields,
  array literals, conditional branches, nested payloads, and `? else return`
  fallbacks. Explicit `tag` remains available, ambiguous calls diagnose the
  explicit form, and user functions with those names keep their ordinary call
  meaning.
- Explicit full-view slices: `array.slice(source)` creates a read-only view
  over a whole owned array or view, evaluates `source` once, copies no
  elements, and keeps the owner usable. The three-argument `array.slice`
  subrange form remains. Implicit `owned[T]` to `view[T]` call conversion is
  removed, including generic `view[T]` and explicit type-argument calls;
  direct owned arguments to view parameters are rejected with a diagnostic
  suggesting `array.slice(...)`. Owned parameters still move, existing views
  pass, buffers remain explicit, and source-order moves or mutations after an
  explicit slice borrow in the same call are rejected.

- Nested tagged match patterns inspect consecutive `option` and `result`
  variants in one exhaustive, non-overlapping arm list, including deeper
  nesting, single subject evaluation, payload scope/move/lifetime checking,
  and diagnostics before C generation.
- Tuple literals and destructuring declarations or assignments accept string
  leaves. String expressions use automatic text storage placement and arena
  escape checks; retained destructured text survives its producing scope via
  collection copying or process storage.
- Multiple return shapes accept `string` leaves. Tuple-returning calls share
  one caller-selected result destination across their string leaves, matching
  functions forward that destination, borrowed text leaves are copied before
  return, and temporary text from an explicit arena cannot escape through a
  return-shape leaf.
- String parsing accepts `text.parse_int` and `text.parse_float`, with or
  without empty parentheses. Function forms require the `text` import and prefix.
- Read-only text byte access and slicing accept concrete receiver calls with
  explicit arguments: `value.byte(index)` and `value.slice(start, end)`. The
  receiver is evaluated once, slice lifetime follows the receiver, a local
  binding named `array` works as a string receiver, and qualified
  `array.slice` plus the `text.byte` and `text.slice` functions remain
  unchanged.
- Parenthesis-free zero-argument receiver calls: `value.parse_int`/
  `parse_float`, array `.capacity`/`.pop`, buffer `.len`/`.capacity`/
  `.string`/`.clear`/`.pop`, and numeric `.to_int`/`.to_float`/`.abs`/`.isqrt`/
  `.sqrt`/`.floor`/`.ceil`/`.round`/`.sin`/`.cos` are equivalent to their
  empty-parenthesized forms and do not require the corresponding library
  import. Receivers evaluate once, struct fields take precedence for bare
  access, array `.pop` still requires a `var` binding, and qualified library
  calls keep their imports and precedence.
- Automatic arrays preserve strings inside structs, fixed arrays, options and results across writes, reads and removal.
- Helpers can return fresh `owned[T]` arrays and
  `owned[buffer]` values. Callers supply storage automatically.
- Local byte buffers and arrays of copyable elements can
  omit their arena argument. Temporary collections are reclaimed after
  each loop iteration. Saved owners and slices keep their backing storage
  in the enclosing iteration or function.
- Callers automatically supply storage for ordinary string results and
  strings inside copyable structs, arrays, options and results.
- Escape analysis reclaims local concatenations, interpolations, buffer
  snapshots and input strings on function exit. Explicit arenas keep their
  existing lifetime rules. Loop-local messages and input lines are reclaimed
  at the end of each iteration, including early exits.
- Standard streams and line-oriented streaming file I/O.
- Recoverable scoped streams: opaque move-only `io.Stream` handles, typed
  `io.open_*`/`io.stream_*` operations, and `stream read|write|append` scopes
  with guaranteed one close on normal and early exits, represented open/read/
  write/close errors, close-error precedence, and compile-time rejection of
  scoped copies, moves, manual close, discarded scope results, use after close,
  and double close.
- File-relative source modules with explicit public declarations.
- Arena-backed reusable mutable byte/text buffers.
- Linux portability fix for `realpath` declarations.
- Whole-file reads reject directories before seeking and report
  `read`/`is_directory` consistently instead of allocating from a filesystem
  directory-size result.
- Compilation resource profiling in the benchmark runner.
- Canonical language reference, expanded examples, and project documentation.

## v0.2.0

- Helio-hosted lexer, parser, and semantic checks, with Stage 1 built by default.
- String interpolation, named arguments, and default parameter values.
- Lexical arenas, move-only ownership, read-only views, and arena-associated
  function returns.
- Math library, tagged options and results, fallible propagation, and text
  inspection and parsing.
- Consistent statement terminators, multiline comments, documentation,
  and improved VS Code support.

## v0.1.0

- Initial C99 seed compiler, core language, native build/run/emit commands,
  examples, tests, and bootstrap tooling.

## Versioning policy

Development versions use the `-dev` suffix and releases use
`MAJOR.MINOR.PATCH`. Each final project commit advances the development patch
number once, regardless of the kind of change. An intentional minor-version
advance resets the patch number to zero: after `0.3.x-dev` comes `0.4.0-dev`,
then `0.4.1-dev` on the next final commit. The
[stage0 version header](stage0/version.h) keeps the version and codename as
separate values. Luna begins with `0.3.0-dev` and continues through all later
`0.x.x` development and stable releases. Terra begins at `1.0.0`. Minor,
patch, and development releases within a phase keep its codename. The
[VS Code extension](editors/vscode-helio/README.md) has its own version.
