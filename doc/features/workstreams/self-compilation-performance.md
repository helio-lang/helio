# Self-compilation performance workstream

Part of the [Helio feature checklist](../../features.md). This completed
workstream record is also indexed from [completed milestones](../completed.md).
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
         recorded in [ADR 0056](../../internals/decisions/0056-self-compilation-performance-policy.md).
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
