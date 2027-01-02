# Self-compilation memory workstream

Part of the [Helio feature checklist](../../features.md). This completed
workstream record is also indexed from [completed milestones](../completed.md).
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
