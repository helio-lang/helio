# ADR 0056: Self-compilation performance policy

**Status:** Accepted. Completes SH6. Builds on
[ADR 0055](0055-bootstrap-seed-subset-and-hosted-fixpoint.md).

## Context

After SH5 the hosted compiler is a correct Stage 1–2 fixpoint, but its
self-compilation is slow. On the default checkout, `emit-c build/compiler.hlo
--bootstrap-compiler` took about 39 s and self-`build` about 42 s including
child `cc`, with about 503 MiB peak RSS. Stage 0 and the hosted compiler both
invoked `cc` without an optimization level for internal compiler builds.

Profiling the emitted compiler C with `gcc -O1 -pg -no-pie` identified three
material costs:

1. The compiler binary itself was built at `-O0`, while `cc -O1` and `cc -O2`
   compile the same generated C with identical compiler output.
2. `model_handles_hash` mixed monotonically increasing record offsets with
   `record / 8 + kind * 131` before linear probing. At self-compilation scale
   this produced a single long probing cluster (hundreds of millions of probe
   steps for about 184,000 records) in the open-addressed handle index.
3. `lex_kind` linearly scanned all 35 token labels for every identifier and
   pair, including repeated constant label lookups in `lex_next`, and every
   parser token comparison re-ran that scan.

The bootstrap contract from SH5 is unchanged: Stage 0–2 compiler C must be
byte-identical; hosted Stages 1–2 must agree on fixture C, diagnostics, and
native behavior through the full suite and `tests/host-shim.sh`; the Stage 0
seed subset and narrow host-shim allowlists must not be relaxed. Public `build`
flags and generated C must remain unchanged.

## Decision

- Add `benchmarks/self-compile.sh` as the tracked self-compilation benchmark
  and verification gate. It measures median wall, CPU, peak RSS, and CPU
  utilization for `emit-c` and `build` on `build/compiler.hlo
  --bootstrap-compiler`, plus child `cc` wall/CPU/RSS separately through a
  `$CC` wrapper built on `benchmarks/timer.c`. With `--verify` it checks
  byte-identical compiler C, the complete hosted suite corpus (fixture C and
  diagnostics), and path/math/malformed native behavior and diagnostics across
  a supplied baseline and candidate compiler on the same host, toolchain, and
  flags.
- Evaluate compiler build profiles with the tracked harness and add an
  internal-only `-O1` for compiler-build invocations:
  `--bootstrap-compiler` in `stage0/driver.c` and the hosted internal path in
  `compiler/compile.hlo`. Public `build`, `run`, `emit-c`, and generated C are
  unchanged. `-O2` remains slower end-to-end for self-build because its C
  compile cost grows faster than its remaining emit gain; `-O1` is the
  measured policy.
- Scatter model handle hashing in `compiler/model.hlo` with a bounded
  overflow-safe odd-multiplier hash over the low bits of the record offset.
  Keep the handle table layout, token encoding, deduplication, growth, and
  every zero/wrong-kind/invalid/stale validation check intact; only slot
  placement changes.
- Replace `lex_kind`'s linear label array scan with length-first dispatch over
  the same token numbers and seed ABI, and remove repeated constant `lex_kind`
  calls from `lex_next`. Preserve every existing token kind, diagnostic, and
  source span.
- Evaluate residual model field-access validation and layout lookup after the
  changes. It remains visible in the profile, but consolidating it would
  change the reviewed narrow host/model accessor boundary or generated model
  API, so it is recorded as a future option rather than mixed into this
  measured slice. No safety check, generated-C fixture shape, runtime allowlist,
  or bootstrap byte comparison is weakened.

## Consequences

- On the tracked 5-sample Linux x86_64/GCC 15.2.0 run, median self-compilation
  `emit-c` fell from 41,266.685 ms to 3,411.088 ms (12.10x, target PASS) and
  median self-`build` fell from 44,409.699 ms to 11,276.549 ms (3.94x;
  child `cc` rose from 2,922.306 ms to 8,112.974 ms for `-O1`). Peak RSS stayed
  effectively flat around 504 MiB because the compiler graph and string tables
  dominate memory rather than the handle index.
- The benchmark harness records the baseline/candidate methodology and guards
  byte-identical output across the bootstrap oracle inputs. The authoritative
  full bootstrap gate remains `make bootstrap-check`.
- Rebuilding the specified pre-SH6 baseline requires the baseline compiler
  checkout (`6153dfe` before this decision's compiler changes) built with the
  same `HELIO_ROOT` path; the recorded results state the baseline binary hash,
  host, compiler, and flags.
