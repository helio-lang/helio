# Architecture Decision Records

These ADRs record architectural decisions and proposed decisions. Retrospective records distinguish implementation evidence from historical motivation. Proposed records do not establish implemented language behavior. The language reference and feature backlog describe current behavior and delivery priorities.

| ADR | Status | Summary |
| --- | --- | --- |
| [0001](0001-c99-compilation-target.md) | Accepted | Emit portable C99 and use the system C compiler. |
| [0002](0002-progressive-self-hosting.md) | Accepted | Grow hosted passes while retaining a C seed. |
| [0003](0003-static-typing-and-bindings.md) | Accepted | Use explicit static types with immutable-by-default bindings. |
| [0004](0004-fixed-arrays-and-specialization.md) | Accepted | Keep arrays fixed-size and specialize open array parameters. |
| [0005](0005-lexical-arenas-and-scoped-handles.md) | Accepted | Use lexical arenas, moves, and views instead of GC. |
| [0006](0006-arena-relocation.md) | Accepted | Promote an inner arena into its enclosing owner without copying. |
| [0006](0006-semicolons-and-tail-returns.md) | Accepted | Require statement terminators while allowing block tail values. |
| [0007](0007-ergonomic-calls-and-strings.md) | Accepted | Support interpolation, named arguments, and constant defaults. |
| [0008](0008-recoverable-errors.md) | Accepted | Model expected failures as tagged values and propagation. |
| [0009](0009-bootstrap-parity.md) | Superseded by [0055](0055-bootstrap-seed-subset-and-hosted-fixpoint.md) | Treat Stage 0–2 parity as a compiler correctness invariant. |
| [0010](0010-minimal-dependency-portability.md) | Accepted | Keep build/runtime dependencies small and target POSIX hosts. |
| [0011](0011-growable-owned-arrays.md) | Accepted | Grow owned arrays while preserving the storage captured by slices. |
| [0012](0012-transferable-arena-owners.md) | Accepted | Separate movable arena ownership from scoped allocation access. |
| [0013](0013-owner-structs.md) | Accepted | Check and move associated handles together with one arena owner. |
| [0014](0014-function-text.md) | Accepted | Reclaim direct print interpolations at function exit. |
| [0015](0015-local-text.md) | Accepted | Infer function-local storage for ordinary strings. |
| [0016](0016-iteration-text.md) | Accepted | Reclaim local text on every loop exit. |
| [0017](0017-result-text.md) | Accepted | Pass a caller-selected arena for ordinary text results. |
| [0018](0018-local-collections.md) | Accepted, loop placement superseded by [0019](0019-iteration-collections.md) | Use function storage for local collections. |
| [0019](0019-iteration-collections.md) | Accepted | Place automatic collections using owner and view lifetimes. |
| [0020](0020-fresh-results.md) | Accepted | Supply caller storage for fresh owned returns. |
| [0021](0021-collection-text.md) | Accepted, owned-write copies extended by [0031](0031-owned-collection-text-copy.md) | Preserve text across automatic collection stores and reads. |
| [0022](0022-inferred-generic-functions.md) | Accepted, inference and copyability restrictions superseded by [0024](0024-explicit-and-owned-generics.md) | Infer type parameters and specialize checked functions. |
| [0023](0023-generic-value-structs.md) | Accepted, resource restriction superseded by [0024](0024-explicit-and-owned-generics.md) | Compose type parameters through arrays, tags and value structs. |
| [0024](0024-explicit-and-owned-generics.md) | Accepted | Add explicit and defaulted type arguments with guarded owner and scoped handle specialization. |
| [0025](0025-syntax-only-multiple-returns.md) | Accepted for primitive leaves; text leaves extended by [0040](0040-text-tuple-results.md) | Use signature-only return shapes and shape-specific C99 result structs. |
| [0026](0026-qualified-io.md) | Accepted; export mechanism superseded by [0028](0028-native-bindings.md) | Expose console and file I/O through `import io;`, aliases superseded by [0029](0029-qualified-standard-libraries.md). |
| [0027](0027-qualified-process.md) | Accepted; export mechanism superseded by [0028](0028-native-bindings.md) | Expose arguments and exit status through `import process;`, aliases superseded by [0029](0029-qualified-standard-libraries.md). |
| [0028](0028-native-bindings.md) | Accepted | Declare and validate bundled native bindings in Helio source. |
| [0029](0029-qualified-standard-libraries.md) | Accepted | Require qualified library calls and remove the compatibility globals from 0026–0028. |
| [0030](0030-builtin-concrete-receiver-calls.md) | Accepted | Add explicit-argument receiver forms for read-only text byte access and slicing while preserving qualified `text` functions. |
| [0031](0031-owned-collection-text-copy.md) | Accepted | Copy active text bytes into the owning arena on all owned collection fills, pushes and element writes. |
| [0032](0032-human-first-language-design.md) | Accepted principle | Prefer safe, readable, low-ceremony common paths with explicit advanced control. |
| [0033](0033-contextual-tag-constructors.md) | Accepted | Add context-typed `some`/`none`/`ok`/`err` constructors that elaborate to explicit `tag` semantics. |
| [0034](0034-automatic-full-view-borrows.md) | Superseded by [0036](0036-explicit-full-view-slices.md) | Borrow owned arrays as read-only full views at `view[T]` call arguments while preserving moves, lifetimes, and conflicts. |
| [0035](0035-recoverable-whole-file-io.md) | Accepted | Add recoverable whole-file I/O with `result` returns and a public `io.IoError` struct. |
| [0036](0036-explicit-full-view-slices.md) | Accepted | Add explicit `array.slice(source)` full views and remove implicit owned-to-view call conversions while preserving source-order slice borrow conflicts. |
| [0037](0037-recoverable-scoped-streams.md) | Accepted | Add opaque move-only `io.Stream`, recoverable typed stream operations, and a `stream` scope with guaranteed cleanup and close-error precedence. |
| [0038](0038-nested-match-patterns.md) | Accepted | Add recursive exhaustive nested `option`/`result` match patterns with non-overlapping coverage and preserved move/lifetime rules. |
| [0039](0039-editor-checking-and-language-server.md) | Accepted | Add request-local check/overlay diagnostics, `helio check`, and a diagnostics-only `helio lsp` server with a local VS Code client. |
| [0040](0040-text-tuple-results.md) | Accepted | Allow `string` leaves in multiple-return shapes with caller-selected result storage, forwarding, and escape checks. |
| [0041](0041-builtin-zero-argument-receiver-calls.md) | Accepted | Add parenthesis-free zero-argument receiver calls for built-in text, array, buffer, and numeric operations with field precedence and type-based dispatch. |
| [0042](0042-unprefixed-qualified-builtin-names.md) | Accepted | Remove repeated module names from 16 qualified builtins; supersede the name-preservation clause of 0029. |
| [0043](0043-direct-array-iteration.md) | Accepted | Add `for value in collection` over fixed arrays, owned arrays, and views with single evaluation, immutable element bindings, and read-only collection borrows. |
| [0044](0044-compiler-model-records.md) | Accepted; superseded by [0045](0045-validated-record-handles.md) and [0048](0048-authoritative-helio-compiler-records.md) | Define compiler model value records; authoritative Helio storage completed by 0048. |
| [0045](0045-validated-record-handles.md) | Accepted; superseded by [0046](0046-helio-owned-graph-arena.md), [0047](0047-helio-owned-handle-registry.md), and [0048](0048-authoritative-helio-compiler-records.md) | Use typed, generation-tagged compiler record handles with zero/kind/stale validation. |
| [0046](0046-helio-owned-graph-arena.md) | Accepted; superseded by [0047](0047-helio-owned-handle-registry.md) and [0048](0048-authoritative-helio-compiler-records.md) | Allocate a persistent Helio-owned graph arena and Program root across compiler callbacks. |
| [0047](0047-helio-owned-handle-registry.md) | Accepted; record-authority clauses superseded by [0048](0048-authoritative-helio-compiler-records.md) | Move typed handle-table storage, deduplication, growth, and validation into Helio model code. |
| [0048](0048-authoritative-helio-compiler-records.md) | Accepted | Make Helio-owned graph, layout, fields, spans, strings, Program collections, and accessors authoritative for hosted compiler records; completes SH1. |
| [0049](0049-lsp-module-mode.md) | Accepted; supersedes the imported-module clause of [0039](0039-editor-checking-and-language-server.md) | Check LSP open documents in module mode without requiring `main`; keep entry-point checks for build/check roots. |
| [0050](0050-fieldless-enums.md) | Accepted | Add distinct fieldless enum types with qualified case access, same-type equality, exhaustive `match`, and C99 enum representation. |
| [0051](0051-bounded-float-literal-validation.md) | Accepted | Move float-literal validation policy into the hosted parser over a bounded shared runtime `strtod` primitive. |
| [0052](0052-semantic-and-layout-helpers-in-helio.md) | Accepted | Move hosted semantic and layout helpers, move/borrow state, declaration/entry validation, name/match resolution, and placement analysis into Helio; completes SH2. |
| [0053](0053-c99-emission-in-helio.md) | Accepted | Move ordered C99 lowering, declarations, control flow, temporaries, cleanup scopes, calls, diagnostics, and translation-unit assembly into Helio; completes SH3. |
| [0054](0054-host-services-check-and-lsp-in-helio.md) | Accepted | Move builtin catalog, bridge policy, source/module loading, overlays, checking, temporary files, `cc` invocation, and LSP transport into Helio with narrow runtime host bindings; hosted Stages 1–2 link no stage0 support files; completes SH4. |
| [0055](0055-bootstrap-seed-subset-and-hosted-fixpoint.md) | Accepted | Restrict Stage 0 to a bootstrap-only seed subset, move remaining model/codegen policy into Helio, and require full hosted Stage 1–2 fixpoint parity; supersedes ADR 0009 and completes SH5. |
| [0056](0056-self-compilation-performance-policy.md) | Accepted | Add the reproducible self-compilation benchmark/profiling gate, use internal `-O1` for compiler builds, scatter model handle hashing, and dispatch lexer labels by length; completes SH6. |
| [0057](0057-compile-time-effect-contracts.md) | Accepted | Check function-level effect contracts at compile time and restrict effect providers to the runtime and bundled standard library. |
| [0058](0058-filesystem-queries-and-directory-operations.md) | Accepted | Add recoverable `io` filesystem queries and directory operations with an explicit arena for sorted directory listings. |
| [0059](0059-file-metadata-and-richer-io-errors.md) | Accepted | Add `io.metadata`/`io.FileMetadata` and extend `io.IoError` with a host `code` and finer stable error kinds. |
| [0060](0060-c99-backend-output-quality.md) | Accepted | Improve C99 reachability, collision-free stable naming, deterministic order, logical diagnostic paths/optional stripping and emission hygiene while preserving checked arithmetic. |
| [0061](0061-public-process-execution.md) | Accepted | Add checked synchronous `process.run` with exact arguments, inherited standard streams, waited/reaped child cleanup, status reporting, and recoverable launch errors while keeping compiler-internal process invocation separate. |
| [0062](0062-process-environment-lookup.md) | Accepted | Add `process.env(name) -> option[string]` with managed copies, empty-value preservation, invalid-name rejection, and separation from compiler-internal environment access; defer full snapshot PC3 until typed maps exist. |
| [0063](0063-map-key-contract.md) | Accepted | Define map/set key rules, deterministic `hash.key` hashing for int/bool/string/enum keys, copy-on-insert ownership, and insertion-ordered iteration for M1–M3; implements M1 hashing only. |
| [0064](0064-typed-maps.md) | Accepted | Implement M2 typed `map[K, V]` handles, the bundled `map` module, arena-backed ordered storage, copy-in/copy-out values, snapshots, and diagnostics; leave sets M3 and environment snapshots PC3 pending. |
| [0065](0065-typed-sets.md) | Accepted | Implement M3 typed `set[K]` handles, the bundled `set` module, and ordered snapshots by reusing the M2 `HMap` storage, hashing, equality, ownership, and diagnostics; leave environment snapshots PC3 pending. |

When a decision materially changes, add a new ADR that supersedes the old one; do not rewrite accepted history.
