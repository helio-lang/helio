# Helio feature checklist

Helio aims to be a safe, readable, enjoyable general-purpose language for
native programs. A useful early test of that goal is a
multi-file program that reads input, validates it, processes it in bounded
memory, and reports results or errors.

Checked items are implemented on the development branch. See the
[collection milestones](#phase-5-milestones) and the
[language and library backlog](#remaining-work-in-priority-order) for future work.

## v1.0.0 target

`v1.0.0` is the first stable release and ships when Helio is fully
self-hosted, supports the core capabilities for practical native programs,
and is stable. The complete release gate is in the
[roadmap](../ROADMAP.md#v100-target). Complete the self-hosting milestone
earlier in `0.x`, then finish the capability and stability work before 1.0.

### Self-hosting workstream

The hosted compiler owns its data model, semantic and layout policy, C99
emission, source/module loading, request-local checking/LSP transport, and CLI
dispatch in Helio ([compiler architecture](internals/compiler-architecture.md)).
Stage 0 is a minimal bootstrap-only C seed that builds Stage 1, plus the shared
C99 runtime/host shim.

- [x] **SH1. Compiler data model in Helio.** Implement compiler-owned AST,
      type, symbol, field, function, call-slot, scope, span, and module records
      in `compiler/*.hlo` using Helio value, arena, array, and generic
      facilities. Remove compiler state from C bridge handles.

      `compiler/model.hlo` owns the hosted compiler data model: variable-width
      records in a Helio-owned graph array, an authoritative layout table for
      record kinds and fields, string and span storage, `Program` and `Source`
      collections, links, argument slots, record copying, graph/string growth,
      and the generation-tagged handle registry. Hosted C has opaque record
      types and calls generated model accessors using borrowed graph
      capabilities; bridge, parser, checker, diagnostics, and codegen traversal
      use those accessors with zero/wrong-kind/invalid/stale validation before
      access. Stages 1–2 use the Helio-owned graph; Stage 0 keeps compact C
      value records only for the bootstrap seed subset. See
      [ADR 0048](internals/decisions/0048-authoritative-helio-compiler-records.md).
- [x] **SH2. Semantic and layout helpers in Helio.** Move float-literal
      validation, type interning and equality, generic specialization and
      cloning, aggregate layout, move/borrow snapshots, declaration validation,
      entry discovery, and placement analysis into Helio without C semantic
      helpers.

      Verified in Stages 0–2: `compiler/semantics.hlo` now owns type
      predicates/equality/interning, generic specialization and cloning,
      aggregate ordering and owner/lifetime validation, move and borrow
      snapshots, declaration validation, entry discovery, name/receiver and
      exhaustive-match resolution, and automatic text/collection placement
      analysis over the SH1 model graph through narrow `compiler_model_*`
      primitives. Hosted float-literal validation remains in
      `compiler/parser.hlo` over the bounded `runtime/helio_rt.h` primitive;
      Stage 0 seed parsing and emit-c value conversion use the same primitive.
      Hosted semantic and checker bridge policy moved into Helio
      (`compiler/bridge.hlo`) during SH4; Stage 0 retains compact C seed
      implementations only for its bootstrap subset. Hosted C no longer
      implements semantic/layout helper policy. Focused regression
      cases cover semantic helpers, borrow snapshots, and model layout kinds,
      and the full suite, placement report, and bootstrap parity pass.
- [x] **SH3. C99 emission in Helio.** Implement ordered AST lowering,
      declaration and aggregate emission, statement and control-flow lowering,
      temporaries, cleanup scopes, calls, and translation-unit assembly in
      Helio. The hosted compiler must not use a C code-generation traversal.

      Verified in Stages 0–2: `compiler/codegen_c.hlo` owns the complete
      ordered C99 traversal over the Helio model graph, including type and
      aggregate declarations, return-shape typedefs, function declarations and
      bodies, statements and control flow, temporaries, arena and stream
      cleanup scopes, calls and builtin lowering, interpolation, trap
      diagnostics, and translation-unit assembly. At SH3 landing, hosted
      `stage0/codegen.c` held only the output stream bridge and `generate`
      adapter; SH4 moved the stream binding into narrow
      `runtime/helio_host.h` bindings, and the original C traversal remains
      compiled solely into the Stage 0 bootstrap seed. Narrow
      request-scoped bridge primitives provide durable graph string copies,
      C99 hex float literal spelling, and streamed output; SH5 moved line
      indentation policy into `compiler/codegen_c.hlo`.
      Generated C, diagnostics, placement reports, and native behavior match
      Stage 0 byte for byte, and focused SH3 emission regression coverage
      covers the migrated traversal. Verified with `make test` (618 cases plus
      storage placement and book project/diagnostic checks), `make docs-check`
      (132 canonical reference pages), and `make bootstrap-check` (591 cases
      per stage; compiler C, fixture C, diagnostics, and native behavior agree
      across Stages 0–2). See
      [ADR 0053](internals/decisions/0053-c99-emission-in-helio.md).
- [x] **SH4. Host services, check, and LSP in Helio.** Implement source
      loading, module resolution, overlays, request-local checking, temporary
      files, process spawning and `cc` invocation, and stdio LSP transport
      through Helio code and declared native/runtime bindings. Hosted Stage 1
      and Stage 2 binaries link no `stage0/` compiler support files.

      Verified in Stages 0–2: `compiler/program.hlo` owns program setup and the
      native intrinsic catalog; `compiler/bridge.hlo` owns the former parser,
      checker, and diagnostic adapter policy over the model graph;
      `compiler/compile.hlo` owns source loading, overlay canonicalization,
      module resolution, parser orchestration, request-local check recovery,
      temporary files, compiler-internal process/`cc` invocation, and the
      `helio check` CLI; and `compiler/lsp.hlo` owns JSON/JSON-RPC validation,
      stdio framing, document overlays, position conversion, debounced
      checking, and diagnostic publication. `runtime/helio_host.h` contains
      only narrow internal runtime bindings for borrowed model-context
      marshalling, the C99 output stream, request-local error guards, and
      OS/process/stdio/time services. Stage 1 and Stage 2 compile one generated
      C unit against `runtime/` only, link no `stage0/` compiler support files,
      and retain Stage 0–2 parity for compiler C, fixture C, diagnostics,
      overlays, check, LSP, and native behavior. See
      [ADR 0054](internals/decisions/0054-host-services-check-and-lsp-in-helio.md).
- [x] **SH5. Minimal seed and full bootstrap fixpoint.** Reduce Stage 0 to the
      bootstrap-only subset needed to build Stage 1. Prove Stage 1 → Stage 2
      fixpoint with byte-identical compiler C and matching native behavior
      across the complete hosted suite, including local source modules,
      `helio check`, and LSP. Bootstrap output must report no retained C
      compiler logic beyond the runtime/host shim. Supersede ADR 0009 if the
      seed no longer runs the full language suite.

      Stage 0 is now a bootstrap-only C seed (`stage0/common.c`,
      `seed_parser.c`, `checker.c`, `codegen.c`, `seed_compile.c`, and
      `driver.c`, plus `stage0/helio.h`). It accepts one root unit plus the
      bundled `arena`, `array`, `buffer`, `io`, `process`, and `text` imports
      in internal build/emit-c mode, and rejects public CLI commands, local
      source modules, `math`/`path`/`hash` imports, overlays, check, and LSP. Its
      concrete language subset is limited to the syntax/semantics actually used
      by the compiler bundle and bundled imports; unused C policy for enums,
      stream scopes, `?`, tags, nested/qualified matches, collection `for`,
      tuple assignment/literal destructuring, open arrays, generic defaults,
      qualified types, stream API calls, math builtins, and local-module lookup
      was removed. Dead C bridge and service files (`stage0/check.c`, `lsp.c`,
      `parser.c`, and `semantics.c`) and hosted-only adapters were removed;
      `tests/seed-subset.sh` enforces the import/CLI subset, bundled-import
      acceptance, and focused negative examples for each rejected feature.
      Model allocation/handle-growth/origin/copy policy moved to
      `compiler/context.hlo`, and output-line indentation moved to
      `compiler/codegen_c.hlo`; `runtime/helio_host.h` retains only narrow
      context marshalling primitives, the request-error guard, the codegen
      output stream buffer, and OS/process/stdio/time bindings.
      `tests/host-shim.sh` machine-verifies exact allowlists for the retained
      header surface and the hosted compiler C include/dependency closure; its
      limit is the C header/translation-unit boundary, not semantic auditing of
      Helio modules (covered by the fixpoint and full suite). The bootstrap
      oracle (`tests/bootstrap.sh`) runs the complete hosted regression suite,
      including local modules, check, and LSP, on Stages 1 and 2 with no
      `HELIO_BOOTSTRAP_SEED` omissions, and compares compiler C, fixture C,
      diagnostics, and native behavior. Stage 0–2 compiler C remains
      byte-identical. Verified with `make test` (620 cases plus seed subset,
      placement, model, book project, and book diagnostic checks),
      `make docs-check` (132 canonical reference pages), and
      `make bootstrap-check` (620 full hosted cases per stage). ADR 0009 is
      superseded by
      [ADR 0055](internals/decisions/0055-bootstrap-seed-subset-and-hosted-fixpoint.md).

### Self-compilation performance workstream

SH6 is the first `0.x` compiler milestone after SH5. It profiles hosted
self-compilation, establishes a reproducible performance baseline, and pursues
measured speedups without adding language features. Its aspirational target is
at least a 2x speedup in median self-compilation `emit-c` wall time (candidate
median at most half the baseline median) against a reproducible baseline
measured on the same hardware, with `build` time and peak memory also tracked.
The tracked harness validated a 12.10x median `emit-c` speedup while retaining
byte-identical bootstrap output and all safety checks.

The bootstrap contract is unchanged and must not be relaxed: Stage 0–2 compiler
C must remain byte-identical, and hosted Stages 1–2 must continue matching on
fixture C, diagnostics, and native behavior per the existing bootstrap oracle
(`tests/bootstrap.sh`). Stage 0 is the bootstrap-only seed and is compared only
on compiler C emission, not on fixtures, diagnostics, or native behavior. The
bootstrap-only seed boundary and host-shim allowlists stay intact.

Tracked methodology and results (`benchmarks/self-compile.sh --runs 5
--verify`, Linux x86_64, 8 logical CPUs, `cc` GCC 15.2.0, same host/toolchain/
flags; baseline compiler from revision `6153dfe` built with the original
no-`-O` internal flags, binary SHA-256
`b16f11300f13b12735436741326f4b30b966aeac63cbeeef07efa9cd0a0cc196`; candidate
current checkout): the emitted compiler C is 68,524 lines / 3,280,502 bytes
with SHA-256
`112faf0aa2ba0e33cd8b21c6b505f6927aa32a25593790e46049c178b65ef6aa`.
Baseline `emit-c` median was 41,266.685 ms wall, 41,259.808 ms CPU, 516,140 KiB
peak RSS, 99.983% CPU; candidate `emit-c` median was 3,411.088 ms wall,
3,409.901 ms CPU, 515,176 KiB peak RSS, 99.986% CPU — a 12.10x speedup
(candidate target `<= 20,633.34 ms`, PASS). Baseline `build` median was
44,409.699 ms wall, 44,403.662 ms CPU, 516,064 KiB peak RSS, with child `cc`
2,922.306 ms wall, 2,921.918 ms CPU, and 203,668 KiB peak RSS; candidate
`build` median was 11,276.549 ms wall, 11,274.703 ms CPU, 515,216 KiB peak
RSS, with child `cc` 8,112.974 ms wall, 8,111.637 ms CPU, and 298,756 KiB peak
RSS — a 3.94x `build` speedup. `--verify` captured byte-identical compiler C
and matching hosted fixture C, diagnostics, and native behavior over the full
620-case hosted suite for baseline and candidate.

Profiling with emitted C built as `cc -O1 -pg -no-pie` (the repeatable recipe
is in `benchmarks/README.md`) and focused instrumentation identified three
material costs. First, `compiler/model.hlo`'s handle registry mixed increasing
record offsets with `record / 8 + kind * 131` before linear probing; the
open-addressed deduplication index performed about 261 million probe iterations
for 184,373 registrations at self-compilation scale. Replacing only the hash
with a bounded overflow-safe odd-multiplier scatter over the low 30 offset bits
reduced that to about 0.31 million probes while preserving the table layout,
token encoding, deduplication, growth, and zero/wrong-kind/invalid/stale
validation. Second, `compiler/lexer.hlo`'s `lex_kind` linearly scanned all 35
labels for every identifier, pair, and parser token comparison; length-first
dispatch over the same token numbers and seed ABI, plus removing repeated
constant label lookups in `lex_next`, removed that hot scan. Third,
`--bootstrap-compiler` compiler builds passed no `-O` flag, so the hosted
compiler ran at `-O0`; internal-only `-O1` in `stage0/driver.c` and
`compiler/compile.hlo` produces the same generated C and leaves public `build`
flags unchanged. `-O2` was also evaluated: it emitted slightly faster than
`-O1` in a single-sample check but more than doubled child `cc` compilation
time, giving a slower end-to-end self-build, so `-O1` was adopted. Residual
field-access validation/layout double-resolution was re-profiled and evaluated
but not adopted because consolidating it would change the reviewed narrow
host/model accessor boundary; all existing validation and coverage remain.

- [x] **SH6. Profile and optimize self-compilation.** Add reproducible
      self-compilation profiling and pursue measured reductions with the
      aspirational target of at least a 2x median self-compilation `emit-c`
      speedup over a reproducible same-hardware baseline (target requires
      validation), while preserving byte-identical bootstrap output and adding
      no language features. Work in this order:
      1. **Add a self-compilation benchmark and profiling gate.** Added
         `benchmarks/self-compile.sh` reusing `benchmarks/timer.c` to report
         median wall, CPU, peak RSS, and CPU utilization for compiler `emit-c`
         and `build` on `build/compiler.hlo --bootstrap-compiler`, with child
         `cc` wall/CPU/RSS measured separately through a temporary `$CC`
         wrapper and same-host baseline-vs-candidate comparison. `--verify`
         captures compiler C and hosted fixture C, diagnostics, and
         native-behavior outputs according to the bootstrap oracle for byte
         comparison; methodology and the repeatable `gprof` recipe are in
         `benchmarks/README.md`.
      2. **Evaluate internal compiler build-profile candidates.** Measured the
         default `-O0`, `-O1`, and `-O2` compiler-build profiles for hosted and
         Stage 0 `--bootstrap-compiler` invocations, leaving public `build`
         flags and generated C unchanged. Adopted internal-only `-O1` in
         `stage0/driver.c` and `compiler/compile.hlo`; policy and rationale are
         recorded in [ADR 0056](internals/decisions/0056-self-compilation-performance-policy.md).
      3. **Evaluate model access validation and layout-lookup changes.** Profiled
         model access and found the handle-registry open-addressed probing
         cluster to be the dominant cost; fixed its bounded hash scattering in
         `compiler/model.hlo` while preserving table layout, token ABI,
         deduplication, validation, and `tests/model.sh`/`tests/handles.c`
         coverage (expanded to 2,048-record growth). Re-profiled residual field
         access/layout validation double-resolution and documented it as a
         future option because consolidating it changes the reviewed
         host/model boundary.
      4. **Evaluate lexer dispatch and repeated metadata-read changes.**
         Replaced `lex_kind`'s linear scan with length-first dispatch over the
         same token numbers and seed ABI, removed repeated constant label
         lookups from `lex_next`, and added focused token/keyword-boundary
         coverage in `tests/lexer.sh`. Preserved emitted bytes, diagnostics, and
         all checks; re-profiling confirmed the removal of the hot scan. No
         additional string/span/field hoisting changes were retained because
         the remaining measured cost did not justify them after the adopted
         changes.
      5. **Verify and record every slice.** Ran focused model/lexer tests, `make
         test`, `make docs-check`, and `make bootstrap-check`; Stage 0–2
         compiler C is byte-identical and hosted Stages 1–2 fixture C,
         diagnostics, and native behavior match per the existing oracle. The
         recorded baseline/candidate medians above cover emit time, self-build
         time, peak RSS, and child `cc` time. No validation check, generated-C
         fixture shape, runtime allowlist, or bootstrap byte comparison was
         weakened for speed. Verified with `make test` (620 suite cases plus
         seed-subset, storage placement, model/2,048-record handle, focused
         lexer, book project, and book diagnostic checks), `make docs-check`
         (132 canonical reference pages and link checks), and `make
         bootstrap-check` (620 hosted cases per stage; Stage 0–2 compiler C is
         byte-identical and hosted fixture C, diagnostics, and native behavior
         agree).

### Self-compilation memory workstream

SH7 is the completed `0.x` compiler milestone after SH6. It investigated
hosted self-compilation memory consumption without adding language features.
It added reproducible opt-in phase and allocation attribution, ranked
candidates by measured evidence, and adopted only the first measured
improvement. No predetermined memory-reduction target was set.

The SH6 reference measurements (`benchmarks/self-compile.sh --runs 5 --verify`,
Linux x86_64, 8 logical CPUs, `cc` GCC 15.2.0) recorded approximately 503 MiB
peak RSS for hosted self-compilation of the compiler bundle: 515,176 KiB for
`emit-c` and 515,216 KiB for `build`. That remains a host-specific reference
for one host, toolchain, and compiler revision, not a portable bound,
regression threshold, or promised target.

The bootstrap contract and gates are unchanged and were not relaxed:
Stage 0–2 compiler C remains byte-identical, hosted Stages 1–2 match on
fixture C, diagnostics, and native behavior per `tests/bootstrap.sh`, and the
bootstrap-only seed boundary and host-shim allowlists stayed intact. All
safety checks remain in force; no validation, diagnostic, or lifetime behavior
was weakened for memory.

- [x] **SH7. Investigate self-compilation memory consumption.** Establish a
      reproducible memory measurement and attribution method for hosted
      self-compilation, rank candidate optimizations by measured evidence, and
      adopt only measured improvements while preserving safety, performance,
      and byte-identical bootstrap behavior. Added no language features and
      set no predetermined memory-reduction target. Work in this order:
      1. **Add reproducible phase and allocation measurements.** Extend the
         tracked self-compilation harness with same-host, same-toolchain,
         same-flags repeated-sample measurement of peak RSS alongside wall and
         CPU time for `emit-c` and `build`, including separately measured child
         `cc` behavior. Record phase boundaries for source/module loading and
         parsing, semantic checking/lowering, and C99 emission, and attribute
         retained and peak memory across the compiler graph/records, handle
         registry, string/span storage, source/module buffers, emitted-output
         buffering, and transient allocations. Keep instrumentation
         exploratory or opt-in so normal emitted C and diagnostics stay
         unchanged, and record host, toolchain, flags, revision, and emitted-C
         hash with every measurement.
      2. **Attribute current usage and rank candidates by evidence.** Use the
         measurements to quantify each category and identify what drives the
         peak. Rank optimization candidates by measured expected benefit,
         runtime risk, and safety or boundary impact; investigate candidate
         areas only as the evidence warrants them, including graph/record
         growth and capacity, handle-table capacity, string/span retention,
         source/module buffers, emitted-output buffering, and transient
         allocations. The prior SH6 observation that graph and string storage
         dominate rather than the handle index is a clue to verify, not
         completed SH7 attribution.
      3. **Adopt measured improvements behind explicit gates.** For each
         candidate slice, compare a reproducible same-host pre-SH7 baseline and
         candidate with the tracked harness. Retain a change only when measured
         peak RSS improves and median `emit-c` and `build` wall and CPU time do
         not regress beyond same-host measurement noise; record any intentional
         tradeoff explicitly and reject changes without measured benefit.
         Preserve every bounds, handle zero/kind/stale, arena/move/escape/
         lifetime, diagnostic, and seed-subset/host-shim safety check; do not
         weaken validation, allowlist boundaries, generated-C fixtures, or
         bootstrap comparisons for memory. Preserve byte-identical Stage 0–2
         compiler C and matching hosted Stages 1–2 fixture C, diagnostics, and
         native behavior per `tests/bootstrap.sh`; run focused tests,
         `make test`, `make docs-check`, and `make bootstrap-check`, and retain
         `benchmarks/self-compile.sh --verify` parity.
      4. **Record methodology and verified results.** Document adopted
         measurements and host/toolchain context in `benchmarks/README.md`,
         update this checklist and the roadmap, and add an ADR when a
         cross-cutting memory policy or boundary decision is adopted. Report
         unchanged gates and explicit residual limitations; do not claim a
         profiling result or memory target until measured and verified.

Verified SH7 result (same-host Linux x86_64, 8 logical CPUs, `cc` GCC 15.2.0,
revision `fb6d5fb`, bundle SHA-256 `683fdad8...`, emitted C SHA-256
`695c185359627434aba188ee98a2ac0677a22dda2e2129c6b95eed51e8b76d4b`, 5-sample
medians via `benchmarks/self-compile.sh --baseline /tmp/helio-pre-sh7
--candidate ./helio --runs 5 --verify --profile`):

- Added `--profile` opt-in attribution to `benchmarks/self-compile.sh`:
  instrumented builds compile emitted compiler C with `-DHELIO_PROFILE`, while
  `HELIO_PROFILE` gates `compiler/compile.hlo` phase reports and runtime
  allocation reports. Normal builds, emitted C, and diagnostics are unchanged.
  Every run records host, CPU count, toolchain, flags, revision, bundle/binary
  hashes, and emitted-C hashes.
- Pre-SH7 baseline binary at revision `fb6d5fb` with pre-SH7 runtime headers
  (binary SHA-256
  `19038e5376c43fa01ee6168ee99bc6120aedff498ef88f7f98a35e3353f83eba`) versus
  SH7 candidate (binary SHA-256
  `32b48b6a2a39bda8c3ec44d041133b135134aa4e5584973d3dece8fc98e3f9eb`):
  `emit-c` wall `3,239.179 -> 2,827.211 ms`, CPU `3,238.833 -> 2,826.823 ms`,
  peak RSS `516,140 -> 165,528 KiB` (-67.9%); `build` wall
  `11,320.463 -> 10,688.004 ms`, CPU `11,318.863 -> 10,685.505 ms`, peak RSS
  `516,152 -> 298,840 KiB` (-42.1%, with the candidate compiler process at
  165,528 KiB and the separately measured child `cc` at 298,840 KiB).
- Attribution found `global_total=272,849,737` bytes with 7,672,368 global
  allocations before optimization; `frontend_other=250,440,669` bytes was
  dominated by 7.3 million `view[string]` snapshot copies on model span-text
  reads. The adopted first slice changes existing host accessor
  `h_compiler_model_span_text` to reuse the validated direct string-table
  lookup already used by `h_compiler_model_string_get`, preserving all handle
  and bounds checks. Post-change `global_total=29,035,233` bytes; context
  arena retained `133,411,584` bytes (graph arrays 100.7 MB cumulative/50.4 MB
  current, handles 21.0/10.5 MB, strings 4.18/2.10 MB plus 7.2 MB owned-copy
  text, 0.14 MB other); transient peak 0.27 MB; `allocated_peak_approx`
  162.5 MB matches process RSS within libc overhead. Median phases changed
  from `754/1705/391/2 ms` to `746/1450/408/2 ms` for
  load-parse/check-lower/emit-c/output-take.
- Ranked residual candidates were recorded but not implemented in this first
  slice: graph growth retention/capacity (largest residual, ~75 MB potential,
  crosses model/host boundary and needs policy decision), string/span
  owned-array write copies (~7 MB), handle-table growth (~10 MB), emission
  buffer growth (~8 MB cumulative), and transient arena churn (0.27 MB peak,
  not an RSS priority). No cross-cutting memory policy or host/model boundary
  changed, so no new ADR was required.
- Focused model/lexer/profile/host-shim tests, `make test`, `make docs-check`,
  `make bootstrap-check`, and `benchmarks/self-compile.sh --verify` passed with
  byte-identical Stage 0–2 compiler C and matching hosted fixture C,
  diagnostics, and native behavior.

### v1.0.0 capability workstream

The [core capability gate](../ROADMAP.md#core-capability-gate) requires the
existing growable arrays and buffers, recoverable whole-file and scoped stream
I/O, and path operations, plus these unfinished chunks:

- [x] **S2. Filesystem queries and directory operations.** Added recoverable
      `io.exists`, `io.is_file`, `io.is_directory`, `io.read_dir`,
      `io.create_dir`, `io.create_dir_all`, `io.remove_file`, `io.remove_dir`,
      and `io.rename` with the `filesystem` effect, stable `io.IoError` kinds,
      and sorted explicit-arena `owned[string]` directory listings.
      Verified with focused filesystem/ownership/diagnostic tests, `make test`,
      `make docs-check`, and `make bootstrap-check`.
- [x] **S3. File metadata and richer file errors.** Added recoverable
      `io.metadata` with `io.FileMetadata` (size, low POSIX mode bits, kind
      flags, and millisecond epoch timestamps) and extended `io.IoError` with a
      host error `code` plus stable `cross_device`, `symlink_loop`,
      `invalid_input`, `busy`, `too_many_open_files`, and `file_too_large`
      kinds. Verified with focused metadata/error/effect tests, `make test`,
      `make docs-check`, and `make bootstrap-check`.
- [x] **PR1. Public process execution.** Added checked synchronous
      `process.run(program, arguments)` with exact `view[string]` arguments,
      inherited standard streams/environment/working directory, waited and
      reaped direct-child cleanup, exit/signal status via `process.ProcessStatus`,
      and recoverable validation/spawn/exec/wait errors via
      `process.ProcessError`. Shell parsing and `execvp` shell fallback are
      excluded; compiler-internal `cc` invocation remains the separate SH4
      `host_process_run` bridge. Verified with focused process-run tests,
      `make test`, `make docs-check`, and `make bootstrap-check`.
- [x] **PR2. Environment lookup.** Added `process.env(name) -> option[string]`
      in the bundled `process` module with the `process` effect. Valid names
      return `some(value)` with an independent managed string copy (including
      `some("")` for explicitly empty values); unset variables and invalid
      names (empty, embedded NUL, or `=`) return `none` without trapping. The
      result follows automatic result-text storage and process fallback, and
      public lowering uses `runtime/helio_rt.h` helpers separate from the
      compiler-internal `host_getenv` bridge. Verified with focused
      process-env tests, `make test`, `make docs-check`, and
      `make bootstrap-check`.
- [x] **M1. Map key rules, hashing and ownership.** Defined supported keys
      (`int`, `bool`, `string`, fieldless enums), `==`-consistent deterministic
      hashing, copy-on-insert key ownership, and insertion-ordered iteration in
      [ADR 0063](internals/decisions/0063-map-key-contract.md). Added the
      bundled pure `hash` module with `hash.key(value)` for the supported key
      types, type-directed checking/rejection before `cc`, and deterministic
      runtime helpers; maps and sets remain M2/M3. Verified with
      `tests/hash-keys.sh`, the key-hashing example, reference/cookbook
      coverage, `make test`, `make docs-check`, and `make bootstrap-check`.
- [x] **M2. Typed maps.** Added the bundled `map` module with
      `map.new`, `map.len`, `map.get`, `map.set`, `map.remove`,
      `map.contains`, `map.clear`, `map.keys`, and `map.values` over the
      `map[K, V]` move-only arena-backed handle. Supported keys and
      copyable non-scoped values follow the M1 contract; string keys and
      text-bearing values are snapshotted into the map arena, updates keep
      the stored key and position, removals preserve order, and fresh
      key/value snapshots and lookups copy values out independently.
      Verified with `tests/maps.sh`, map examples, reference/cookbook
      coverage, `make test` (676 cases plus seed-subset, placement, model,
      lexer, profile, CLBG, book project, and book diagnostic checks),
      `make docs-check` (163 canonical reference pages), and
      `make bootstrap-check` (676 cases per hosted stage with byte-identical
      compiler C and matching fixture C, diagnostics, and native behavior).
- [ ] **M3. Typed sets.** Implement sets on the typed map implementation,
      reusing its key equality, deterministic hashing, copy-on-insert
      ownership, insertion-order iteration, and diagnostics.
- [ ] **PC3. Environment snapshot after Maps.** Typed maps are implemented
      (M2), while the environment snapshot itself remains pending. Intended
      public contract: `process.list_env()` requiring the `process` effect and
      returning a new typed map from environment names to values, captured as
      a point-in-time snapshot at call time. Names and values will be
      independent managed copies, explicitly empty values will be preserved,
      and malformed entries without a valid name will be excluded;
      duplicate-name precedence and iteration order will follow the final map
      contract. This remains a documented pending design and is not
      implemented by PR2 or M2.
- [ ] **S6. Basic TCP networking.** Provide client and server sockets with
      explicit ownership, cleanup, and recoverable errors. S7 protocols remain
      optional for 1.0.
- [ ] **TH1. Safe threads.** Specify and implement thread spawn and join,
      checked transfer and safe sharing of values, failure handling, and
      cleanup. Preserve the existing ownership and lifetime guarantees.

### Stability release gate

The stability side of the target is verified at release time:
[the stable gate](../ROADMAP.md#stable-gate) requires complete documented
contracts for the included surface, no known correctness or safety blockers,
consistent ownership and memory rules, a frozen 1.x compatibility contract,
and green release-grade verification on the supported host matrix. Optional
backlog features can ship in `0.x` or `1.x`.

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
  The local VS Code extension launches the server and renders diagnostics. See the [compiler foundation](internals/language-server-compiler-foundation-proposal.md),
  [language server integration](internals/language-server-vscode-proposal.md),
  and [ADR 0039](internals/decisions/0039-editor-checking-and-language-server.md).
  Completion, hover, navigation, formatting, and code actions remain deferred;
  the current server provides diagnostics only. The hosted implementation of
  checking, overlays, source/module loading, and LSP transport lives in Helio
  (`compiler/compile.hlo` and `compiler/lsp.hlo`) over narrow runtime host
  bindings.
- [ ] **Proposed (not yet accepted): function-level documentation and VS Code hover.**
  Support adjacent `///` Markdown comments immediately before annotations and
  declarations, with `@param`, `@typeparam`, `@returns`, and `@see` tags. For
  example, in `stdlib/io.hlo`:

  ```helio
  /// Read a file as a string.
  /// @param path filesystem path to read
  /// @returns the file contents
  /// @see write_file
  @provides filesystem
  pub native func read_file(path: string) -> string;
  ```

  `@see` takes plain symbol names, and `@typeparam` remains supported for
  generic declarations.

  Signatures, effects, and lifetimes are derived from declarations, not
  duplicated in doc comments. Keep documentation in a separate index keyed to
  resolved declaration origins rather than names or paths; generic
  instantiations inherit their declaration's documentation. Validate with
  `helio doc check`, offering optional strict public-coverage mode; ordinary
  builds and diagnostics remain unaffected, and Stage 0 must accept or ignore
  these comments compatibly. In a later slice, provide LSP hover from checked
  symbols and request-local overlays using the negotiated position encoding.
  The LSP server advertises `hoverProvider` and answers `textDocument/hover`;
  the existing custom VS Code client registers a VS Code `HoverProvider` that
  forwards `textDocument/hover` requests and renders the server's Markdown,
  handling incomplete edits safely without disrupting diagnostics. Roll out
  parsing/indexing, validation, then hover, with tests
  for tag syntax, declaration-origin identity, generic inheritance, malformed
  comments, incomplete overlays, UTF-16/UTF-8 positions, strict coverage, Stage
  0–2 bootstrap compatibility, and a VS Code extension-host smoke test.

## Additional implemented features

- [x] **Recoverable errors.** Use `option[T]` and `result[T, E]` with explicit
  `tag` or context-typed `some`, `none`, `ok`, and `err` constructors and
  exhaustive `match` for fallible operations.
- [x] **Nested tagged match patterns.** `match` arms may inspect consecutive
  `option` and `result` variants in one recursive pattern, such as
  `ok(some(text))`, `ok(none)`, and `err(error)`. Coverage is exhaustive and
  non-overlapping over the tagged tree, bindings keep payload type, scope,
  move, and lifetime rules, and diagnostics point at the relevant pattern
  before C generation. See [match](reference/keywords/match.md) and
  [ADR 0038](internals/decisions/0038-nested-match-patterns.md).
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
  supplied arena. See [the I/O library](reference/concepts/io-library.md) and
  [the filesystem example](examples/io/filesystem_operations.hlo).
- [x] **File metadata and richer file errors.** `io.metadata(path)` follows
  symbolic links and returns `result[io.FileMetadata, io.IoError]` with byte
  size, low POSIX permission bits, regular-file/directory flags, and millisecond
  modification/access/change timestamps. `io.IoError` adds a host error `code`
  and finer stable kinds for cross-device rename, symlink loops, invalid input,
  busy entries, descriptor limits, and oversized files. See
  [the metadata contract](reference/builtins/metadata.md),
  [the metadata type](reference/types/file-metadata.md), and
  [the metadata example](examples/io/file_metadata.hlo).
- [x] **Explicit full-view slices.** `array.slice(source)` creates a
  full-length read-only view of an owned array or view, evaluates `source`
  once, copies no elements, and keeps the owner usable; three-argument slicing
  remains supported. Implicit `owned[T]` to `view[T]` conversion is removed
  from all call arguments, including generic `view[T]` and explicit
  type-argument calls, and a direct owned argument to a view parameter is
  rejected with a diagnostic suggesting `array.slice(...)`. Owned parameters
  still move, existing view arguments pass, buffers are not converted, and
  same-call moves or mutations after an explicit slice borrow are rejected.
  See [views](reference/concepts/views.md#full-view-slices).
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
  [scoped streams](reference/keywords/stream.md) and [ADR 0037](internals/decisions/0037-recoverable-scoped-streams.md).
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
  retain their original storage across growth. See [array.push](reference/builtins/array-push.md).
- [x] **First-class transferable arena owners.** [Move-only owners](reference/types/arena-owner.md)
  support bindings, assignment, calls, returns, exclusive scoped borrows and
  out-of-order teardown. [Move-only structs](reference/types/structs.md#move-only-owner-structs)
  transfer an owner with its associated arrays, views and buffers. Arrays
  and tagged payloads cannot contain owners or owner structs.

## Automatic memory management

The [memory roadmap](../ROADMAP.md#memory-management) uses phase numbers
independently of the language and library backlog below.

- [x] **Phase 1. Function storage.** Marked functions share one private
  arena per invocation and release it on normal and early exits.
- [x] **Phase 2. Escape analysis.** Local concatenations, interpolations,
  buffer snapshots and input strings can use [automatic storage](reference/concepts/string-interpolation.md#automatic-text-storage).
- [x] **Phase 3. Loop storage.** [Iteration arenas](reference/concepts/string-interpolation.md#iteration-storage)
  reclaim temporary text on fallthrough, false conditions, jumps, returns
  and error propagation. Outer bindings can keep their values longer.
- [x] **Phase 4. Returned text.** The caller supplies storage for
  [ordinary returned strings](reference/concepts/string-interpolation.md#returned-text)
  and strings in copyable structs, fixed arrays, options and results.

Explicit arenas still govern text allocated in them. Uncertain text lifetimes and
retaining stores can use process storage. Reassigning a binding does
not immediately reclaim its previous bytes.

### Phase 5 milestones

[Automatic dynamic collections](internals/automatic-collections-plan.md)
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

See [open questions](../ROADMAP.md#open-questions-after-phase-5) for later
ideas about reuse, borrowing, independent lifetimes and generic collections.

## Remaining work in priority order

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
[ADR 0037](internals/decisions/0037-recoverable-scoped-streams.md). T2, text
leaves in multiple return shapes with forwarding and caller storage, is
implemented per [ADR 0040](internals/decisions/0040-text-tuple-results.md);
existing checked features and explicit forms remain supported. P1, exhaustive
nested `option`/`result` match patterns, is implemented per
[the design record](internals/nested-match-patterns-proposal.md). Scoped
stream cleanup already exists and required no new `defer` feature.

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
| [ ] | 18 | T3 | Owned resource leaves and move tracking | 5/5 | — |
| [ ] | 19 | T4 | Resource cleanup, wildcard disposal and parallel reassignment | 5/5 | T3 |
| [ ] | 20 | T5 | Scoped view leaves and escape checks | 5/5 | — |
| [x] | — | E0 | Built-in string parsing receiver forms | 2/5 | — |
| [x] | — | E1 | Concrete receiver calls with explicit arguments | 3/5 | — |
| [x] | — | E2 | Parenthesis-free zero argument calls | 2/5 | E1 |
| [x] | — | I1 | Direct iteration over fixed arrays, owned arrays and views | 4/5 | — |
| [ ] | 22 | E3 | User-defined declarations and overload resolution | 4/5 | E1 |
| [ ] | 23 | E4 | Imports, visibility and name conflicts | 4/5 | E3 |
| [ ] | 25 | E5 | Generic receiver extensions | 5/5 | E3 |
| [ ] | 24 | E6 | Mutating and consuming receivers, allocation and lifetime checks | 5/5 | E3 |
| [ ] | 26 | E7 | Chaining and migration of builtins with compatibility checks | 3/5 | E2, E3, E6 |
| [x] | — | S1 | Path manipulation | 2/5 | — |
| [x] | 7 | FX1 | Review function effect contracts, trusted providers and migration cost | 5/5 | — |
| [x] | 8 | FX2 | Implement and migrate compile-time effect checking if the design is accepted | 5/5 | FX1 |
| [x] | — | S2 | Filesystem queries and directory operations | 3/5 | — |
| [x] | — | S3 | File metadata and richer file errors | 3/5 | — |
| [ ] | 21 | S4 | Time, durations and timestamps | 3/5 | — |
| [ ] | 27 | S5 | JSON parsing and serialization | 4/5 | — |
| [ ] | 15 | S6 | TCP sockets and basic networking | 4/5 | — |
| [ ] | 28 | S7 | Higher-level network protocols | 5/5 | S6 |
| [x] | — | M1 | Map key rules, hashing and ownership | 4/5 | — |
| [x] | — | M2 | Typed map implementation | 4/5 | M1 |
| [ ] | 14 | M3 | Typed sets using the map implementation | 3/5 | M2 |
| [ ] | 29 | G1 | Remaining generic constraints and scoped returns/defaults | 5/5 | — |
| [ ] | — | A1 | Independently evictable arena-backed entries | 5/5 | — |
| [ ] | — | F1 | Function expressions and callable values | 5/5 | — |
| [ ] | 30 | C1 | Foreign declaration and ABI design | 4/5 | — |
| [ ] | 31 | C2 | Checked C bindings and verification | 5/5 | C1 |
| [x] | 11 | PR1 | Public process execution with arguments, exit status, and recoverable launch errors | 4/5 | — |
| [x] | — | PR2 | Public environment lookup with managed copied values and invalid-name rejection | 2/5 | — |
| [ ] | 32 | PC3 | Environment snapshot as a typed map after Maps | 3/5 | M2 |
| [ ] | 33 | FW1 | Fixed-width signed and unsigned integer types with contextual literals, explicit checked conversions, no implicit coercions, and checked arithmetic | 5/5 | — |
| [ ] | 16 | TH1 | Safe thread spawn, join, ownership transfer, and data sharing | 5/5 | — |
| [x] | — | SH1 | Move compiler data model into Helio | 5/5 | — |
| [x] | — | EN1 | Fieldless enums for compiler kinds | 3/5 | — |
| [x] | 3 | SH2 | Move semantic and layout helpers into Helio | 5/5 | SH1 |
| [x] | 4 | SH3 | Move ordered C99 emission into Helio | 5/5 | SH1 |
| [x] | — | SH4 | Move host services, check, and LSP into Helio | 5/5 | SH1 |
| [x] | — | SH5 | Minimize the seed and verify the full hosted fixpoint | 5/5 | SH2, SH3, SH4 |
| [x] | — | SH6 | Profile and optimize hosted self-compilation while preserving byte-identical bootstrap output | 4/5 | SH5 |
| [x] | — | SH7 | Investigate hosted self-compilation memory with reproducible phase/allocation attribution, evidence-ranked optimizations, and measured improvements under safety, performance-regression, and byte-identical bootstrap gates | 4/5 | SH6 |

SH1, SH2, SH3, SH4, SH5, SH6, SH7, S0, S1, S2, S3, T0, T1, T2, E0, E1, E2, H1, H2, H3a, H3b, P1, I1, EN1, FX1, FX2, PR1, PR2, M1, and M2 are
complete.
The numbered priorities put the `0.x` self-hosting milestone first, then
SH6 self-compilation performance and SH7 self-compilation memory, then the
v1.0.0 core capability gate. FX1 accepted the effect-contract design and FX2 is complete; PR1, PR2, M1 map key rules/hashing/ownership, and M2 typed maps are complete; PC3 remains pending, and the remaining v1.0.0 work starts with the M3 typed sets, networking, and thread milestones. SH4 added the narrow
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
the [effect-contract proposal](internals/effect-contracts-proposal.md) and
[ADR 0057](internals/decisions/0057-compile-time-effect-contracts.md). The
implementation does not change the current 1.0 release gates.

### Feature milestones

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
  [enum](reference/keywords/enum.md),
  [match](reference/keywords/match.md), and
  [ADR 0050](internals/decisions/0050-fieldless-enums.md). Payload-bearing
  variants remain a separate design question. Verified with `make test` (609
  cases plus storage placement and book project/diagnostic checks),
  `make docs-check` (132 canonical reference pages), and
  `make bootstrap-check` (582 cases per stage; compiler C, fixture C,
  diagnostics, and native behavior agree across Stages 0–2).

- [x] **FX1–FX2. Function effect contracts.** Accepted the
  [design review](internals/effect-contracts-proposal.md) and implemented
  [ADR 0057](internals/decisions/0057-compile-time-effect-contracts.md).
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
  [ADR 0063](internals/decisions/0063-map-key-contract.md), map/set keys are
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

- [x] **CG1. C99 backend output quality.** Implemented per
  [ADR 0060](internals/decisions/0060-c99-backend-output-quality.md). Both C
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
- [x] **S0b. Concise qualified builtin names.** Per [ADR 0042](internals/decisions/0042-unprefixed-qualified-builtin-names.md),
  `arena` exports `new`/`destroy`, `array` exports `push`/`pop`/`capacity`,
  `buffer` exports `new`/`with_capacity`/`len`/`capacity`/`clear`/`pop`/`push`/`append`/`string`,
  and `text` exports `byte`/`slice`. The legacy qualified spellings are
  rejected with no aliases. Receiver forms and stable builtin reference URLs
  remain, while local bindings named `text` still work as receivers and keep
  module-arity qualified calls distinct. Verified with `make test` (572 cases
  plus storage placement and book project/diagnostic checks), `make docs-check`
  (131 reference pages), and `make bootstrap-check` (547 cases per stage).
- [ ] **Syntax-only tuple destructuring and multiple returns.** Add nested
  return shapes, declaration and assignment patterns, wildcard targets, and
  parallel assignment literals. These are syntax, not first-class tuple values;
  multi-return calls cannot initialize one binding. See the
  [technical design](internals/tuple-destructuring-plan.md) and
  [current reference](reference/concepts/tuple-assignment.md).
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
  - [ ] **Remaining typed leaves (T3–T5).** Add owned resource leaves and move
    tracking (T3), resource cleanup and wildcard disposal during parallel
    reassignment (T4), and scoped view leaves with escape checks (T5).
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
- [ ] **Extension functions.** Allow functions declared outside a type to
  be called with receiver syntax such as `value.transform()`. Start with
  concrete receiver types and resolve calls at compile time. Define how imports
  and name conflicts interact with module-qualified calls. Include generic
  receivers using the current generic type support where practical. Keep existing
  function forms available until equivalent extensions pass behavior and
  compatibility tests; only then consider retiring single-purpose forms.
- [ ] **Independently evictable arena-backed entries.** `arena.destroy(owner)`
  already closes an owned arena early and rejects reuse of its moved owner.
  Design a container that can hold independently owned entry arenas and release
  one on eviction. Define safe access to an entry's handles and views after
  eviction, including whether access uses scoped borrows or checked stable IDs.
  Keep cleanup correct on removal, replacement, and container teardown.
- [ ] **Function expressions and callable values.** Explore Kotlin-style
  anonymous functions and lambdas that can be assigned, passed, returned, and
  called. Define expression-body syntax, type inference, captures and closure
  storage, especially when captured values own arenas or have scoped lifetimes.
  Specify whether named functions can also be used as values and how calls
  interact with overloads, generics, and C99 lowering.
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

### Follow-up design candidates

These are unnumbered design candidates. None is accepted or planned for
delivery; both are deferred for later review with no delivery commitment. They
do not change numbered priorities or delivery order.

- [ ] **Implicit storage for snapshot results (`result[owned[T], Error]`).**
  **Not accepted; deferred for later review, with no delivery commitment.**
  Extend `read_dir`-like APIs so the arena argument may be omitted when the
  compiler can infer a safe lexical lifetime for the owned payload and error
  text, while keeping the explicit arena signature and behavior unchanged.
  Reuse automatic storage and cleanup scopes: result bindings, moves through
  `ok`/`err` patterns, and error messages remain valid while the inferred scope
  is live. Escape analysis must reject retaining payloads or error text past
  that scope, and returning the result from a function requires the explicit
  arena/`in` lifetime form (or a future caller-destination contract), not
  implicit promotion. Existing move rules apply to payloads: no copying,
  post-move use, or double cleanup. Start with recoverable snapshot APIs that
  return one owned payload plus a typed error, not mutable handles or streams.
  Trade-offs: less arena boilerplate versus lifetime-inference complexity,
  longer retention until scope exit, and migration guidance for callers that
  return results. Acceptance criteria: local `io.read_dir(path)` use succeeds
  on both success and error paths with readable error text; all escape and
  return cases are rejected before `cc` with span diagnostics; explicit arena
  calls are unchanged; moves and cleanup are verified across loops, matches,
  early exits, and nested scopes; tests and Stage 0–2 parity pass; reference,
  cookbook, example, and capability docs describe the new form.

- [ ] **Require closing explicitly opened resources.**
  **Not accepted; deferred for later review, with no delivery commitment.**
  Prefer compile-time errors when a closable handle acquired from
  `io.open_read`, `io.open_write`, or `io.open_append` (and equivalent future
  APIs) can reach any non-trapping normal exit without consumption by
  `io.stream_close`.
  Flow-sensitive definite-close analysis must prove every control-flow path
  through conditionals, loops, early returns, and `?` propagation closes or
  explicitly transfers the handle. Moving the handle to a new owner transfers
  the obligation; `io.stream_close` consumes it and its typed close result
  must still be bound, matched, returned, or propagated. Preserve scoped
  `stream` blocks unchanged: the compiler still closes them once on every exit
  with existing close-error precedence and result-use rules. Do not add
  implicit close for explicit handles in this slice, because close failures are
  recoverable values and hidden cleanup would obscure precedence and change
  behavior. On failure paths, read/write errors still leave closing required
  before returning the error; failed opens acquire no obligation, and traps or
  process exit sit outside the guarantee. Limit the check to typed handles;
  legacy integer file APIs and foreign resources need separate ownership
  contracts. Trade-offs: fewer resource leaks and missed close errors versus
  conservative diagnostics, explicit ownership-transfer contracts, and code
  churn for conditional acquisition. Acceptance criteria: every unconsumed
  path is rejected with file/line/caret diagnostics; close-on-all-paths,
  explicit transfer, nested scopes, and scoped close-error tests remain
  green; existing scoped cleanup semantics and tests are unchanged; migration
  guidance, reference, cookbook, and capability docs are updated; bootstrap
  and Stage 0–2 parity pass.

### Extensions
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
