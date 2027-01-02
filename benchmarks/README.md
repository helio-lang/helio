# Helio benchmarks

From the repository root, build Helio and run the benchmarks. The POSIX shell
launcher builds a C99 timer using the same `CC` setting as Helio.

```sh
make
sh benchmarks/run.sh
sh benchmarks/run.sh --runs 10
```

Pass `--compiler /path/to/helio` to compare compiler builds. Run both on the same
machine with the same `CC` and sample count.

| Workload | What it exercises | Expected checksum |
| --- | --- | ---: |
| `fibonacci.hlo` | Naive recursive Fibonacci at 33 | 3524578 |
| `array_updates.hlo` | One million bounds-checked updates to an array of structs | 563491624 |
| `mandelbrot.hlo` | Floating-point escape iterations over a 192 × 128 grid | 517027 |

The runner reports medians across the requested samples. **Emit C** measures
Helio's frontend and C emission; **C99** measures strict C compilation and
linking of that emitted unit. Each profile reports wall-clock milliseconds,
CPU milliseconds, peak resident memory in KiB, and CPU utilization (CPU time
divided by wall time). **End-to-end build** reports wall time for Helio's
`build` command; its child C compiler is intentionally profiled separately.
**Native run** starts the prebuilt executable after one untimed warm-up and
checks its output on every run. All measurements include process startup.

Peak RSS uses the platform's direct child-process accounting and is normalized
to KiB on macOS and Linux. CPU utilization can exceed 100% if a measured tool
uses multiple cores.

The runner uses `helio build` with its default C compiler flags, which currently
specify no optimization level. Results reflect the current Helio-to-C pipeline
and the selected C compiler. Executables are built in a temporary directory.

## CLBG kernels and scoreboard

`benchmarks/clbg/` contains correctness-gated Helio implementations of the
standard CLBG `fannkuch-redux` (`N=10`) and `mandelbrot` (`N=4000`, binary PBM
P4) kernels with independently authored matched C baselines. Optional Rust and
Zig ports of the same two kernels are tracked alongside them and can be checked
byte-for-byte against Helio with `sh benchmarks/clbg/verify-rust-zig.sh`; that
runner is not part of `make test` and requires optional toolchains. The existing
[`mandelbrot.hlo`](mandelbrot.hlo) checksum workload above is separate and is
preserved unchanged.

```sh
make
sh benchmarks/clbg.sh --verify-only
sh benchmarks/clbg.sh --runs 5 --c-flags '-O3 -march=x86-64-v3'
```

`benchmarks/clbg.sh` compiles Helio's emitted C and the matched C baseline with
identical strict C99 flags, runs default and explicit-`N` byte-parity and
invalid-CLI gates against expected SHA-256 values, and only then measures
median wall/CPU/RSS with [`timer.c`](timer.c). Mandelbrot always compiles both
sides with `-ffp-contract=off`. Recorded results, host/compiler flags, and
explicitly unmeasured kernels are in [`SCOREBOARD.md`](SCOREBOARD.md); contract
details are in [`clbg/README.md`](clbg/README.md).

## Self-compilation benchmark and profiling gate

`benchmarks/self-compile.sh` profiles the hosted compiler compiling its own
bundle (`build/compiler.hlo --bootstrap-compiler`). It reports medians over the
requested samples for:

- `emit-c` wall, CPU, peak RSS, and CPU utilization;
- `build` wall, CPU, peak RSS, and CPU utilization; and
- the `cc` invocation spawned by `build`, measured separately with the same
  `benchmarks/timer.c` through a temporary `$CC` wrapper.

Run a single compiler profile:

```sh
sh benchmarks/self-compile.sh --candidate ./helio --runs 5
```

Compare a reproducible baseline and candidate on the same host, toolchain, and
flags, and verify the bootstrap outputs:

```sh
sh benchmarks/self-compile.sh --baseline /path/to/baseline-helio \
    --candidate ./helio --runs 5 --verify
```

`--verify` captures compiler C between the two compilers, runs the complete
hosted suite with fixture C and diagnostic artifacts, captures the path and
qualified-math fixtures plus a malformed-source diagnostic, and compares the
results byte-for-byte. The harness still leaves the authoritative Stage 0–2
bootstrap check to `make bootstrap-check`.

Every run records the host OS/architecture, logical CPU count, `CC` path and
version, internal compiler build flags, public `build` flag policy, git
revision, bundle SHA-256, compiler binary SHA-256 values, and each compiler's
emitted-C line count, byte count, and SHA-256. Pass `--profile` to additionally
build an instrumented compiler from the emitted compiler C with
`-DHELIO_PROFILE` and repeat the phase/allocation attribution for the requested
`--runs` samples. The default compiler build does not define
`HELIO_PROFILE`, so normal emitted C, diagnostics, and timing include no
allocation instrumentation.

The tracked SH6 baseline is the pre-optimization compiler from revision
`6153dfe` built at the same checkout path with the original default compiler
flags (no `-O`; binary SHA-256
`b16f11300f13b12735436741326f4b30b966aeac63cbeeef07efa9cd0a0cc196`). To
recreate it without disturbing a working tree, add a worktree for that
revision and build with the current checkout's `HELIO_ROOT` so both compilers
embed the same root path and generated C spans:

```sh
root=$(pwd)
git worktree add /tmp/helio-baseline 6153dfe
make -C /tmp/helio-baseline ROOT_DEFINE="'-DHELIO_ROOT=\"$root\"'"
sh benchmarks/self-compile.sh --baseline /tmp/helio-baseline/helio \
    --candidate ./helio --runs 5 --verify
```

The compiler's internal `--bootstrap-compiler` build now passes `-O1`; public
`build` flags and generated C are unchanged. For a repeatable profile, emit
the compiler C and build it with `-pg` and `-no-pie` (gprof needs frame/static
addresses for useful attribution), then run `emit-c` and inspect `gprof`:

```sh
./helio emit-c build/compiler.hlo --bootstrap-compiler > /tmp/compiler.c
cc -std=c99 -O1 -pg -no-pie -I runtime -DHELIO_HOSTED \
    -DHELIO_ROOT="\"$PWD\"" -DHELIO_VERSION='"0.3.0-dev"' \
    -DHELIO_CODENAME='"Luna"' /tmp/compiler.c -o /tmp/helio-pg -lm
(cd /tmp && ./helio-pg emit-c "$OLDPWD/build/compiler.hlo" \
    --bootstrap-compiler > /dev/null)
gprof /tmp/helio-pg /tmp/gmon.out | head -60
```

Phase instrumentation is opt-in: `compiler/compile.hlo` records
loading/parsing (`compile_parse_source_record`/`compile_parse_modules` through
`compile_parse_math`), semantic checking/lowering (`sem_check_program`), C99
emission (`codegen_program`), and output extraction only when
`HELIO_PROFILE` is set in the environment. Allocation counters in
`runtime/helio_rt.h` and the existing narrow `runtime/helio_host.h` shim are
compiled only with `-DHELIO_PROFILE`; `benchmarks/self-compile.sh --profile`
builds that instrumented binary from the normal emitted compiler C and prints
median phase times plus retained/peak attribution. Instrumentation must not
change emitted C or diagnostics.

## Recorded SH6 baseline and candidate

Measurements on the same Linux x86_64 host (8 logical CPUs), `cc` GCC 15.2.0,
median of 5 samples via `benchmarks/self-compile.sh --runs 5 --verify` on the
compiler bundle (`68,524` emitted C lines / `3,280,502` bytes, SHA-256
`112faf0aa2ba0e33cd8b21c6b505f6927aa32a25593790e46049c178b65ef6aa`):

| Profile | Baseline (`-O0`, pre-SH6 source) | Candidate (SH6) | Change |
| --- | ---: | ---: | ---: |
| `emit-c` wall | 41,266.685 ms | 3,411.088 ms | 12.10x faster |
| `emit-c` CPU / peak RSS | 41,259.808 ms / 516,140 KiB | 3,409.901 ms / 515,176 KiB | — |
| `build` wall | 44,409.699 ms | 11,276.549 ms | 3.94x faster |
| `build` CPU / peak RSS | 44,403.662 ms / 516,064 KiB | 11,274.703 ms / 515,216 KiB | — |
| `build` child `cc` wall / CPU / RSS | 2,922.306 ms / 2,921.918 ms / 203,668 KiB | 8,112.974 ms / 8,111.637 ms / 298,756 KiB | measured separately |
| `emit-c` target | — | `<= 20,633.343 ms` | PASS |

`--verify` reported byte-identical compiler C and matching hosted fixture C,
diagnostics, and native behavior across baseline and candidate over the full
hosted suite (`620` cases). The baseline compiler binary was built from
revision `6153dfe` at the same checkout path with the original default flags
(SHA-256 `b16f11300f13b12735436741326f4b30b966aeac63cbeeef07efa9cd0a0cc196`).
The candidate's larger child `cc` time reflects the internal `-O1` compiler
build; its end-to-end build still improves substantially. See
`doc/features/workstreams/self-compilation-performance.md` for the SH6 verification record and
[ADR 0056](../doc/internals/decisions/0056-self-compilation-performance-policy.md)
for the policy rationale.

## SH7 self-compilation memory methodology and results

`benchmarks/self-compile.sh --baseline ... --candidate ... --runs 5 --verify
--profile` is the SH7 baseline/candidate gate. The same metrics are recorded as
the SH6 harness: median `emit-c`, `build`, and separate child `cc` wall/CPU/RSS
over repeated same-host, same-toolchain, same-flags samples, plus phase and
allocation attribution for the instrumented candidate build. The attribution
labels are:

- `load_parse_ms`, `check_lower_ms`, `emit_c_ms`, `output_take_ms`: phase
  boundaries in the compiler driver;
- `global_total`, `frontend`, `codegen`, `source_buffers`,
  `emission_buffers`, `emission_output`, `frontend_other`, `codegen_other`:
  process-lifetime `h_allocate` string/buffer storage, split at the start of
  emission (source buffers and emission allocations are subsets where shown);
- `graph` (`arrays_allocated`, `current`, `used_ints`, `capacity_ints`,
  `grows`): model graph arrays, including old arena-retained growth copies;
- `handles` (`arrays_allocated`, `current`, `count`, `capacity`, `slots`,
  `grows`): model handle entries plus lookup index;
- `strings` (`table_arrays`, `current`, `entries`, `capacity`, `grows`,
  `copied_bytes`, `owned_copied_bytes`): string/span table arrays and text
  copies into the context arena;
- `arena` (`context_retained`, `context_peak`, `transient_peak`,
  `transient_total`, `transient_chunks`, `total_peak`, `other_context`):
  context-arena local storage versus lexical function/iteration text arenas,
  with cumulative transient churn reported separately from peak;
- `totals allocated_peak_approx`: global allocation total plus peak live arena
  chunk capacity, comparable to measured process RSS within libc overhead.

The SH7 pre-SH7 baseline compiler was built from revision `fb6d5fb` with the
pre-SH7 runtime headers at the same checkout path and the internal
`-std=c99 -Wall -Wextra -Werror -pedantic -O1 -DHELIO_HOSTED ...` flags
(binary SHA-256
`19038e5376c43fa01ee6168ee99bc6120aedff498ef88f7f98a35e3353f83eba`). To
recreate a pre-SH7 baseline without disturbing the working tree, use a
worktree at `fb6d5fb`, generate its bundle, emit its compiler C with Stage 0
built against the current checkout root, and compile that C with the
worktree's pre-SH7 runtime headers:

```sh
root=$(pwd)
git worktree add --detach /tmp/helio-sh7-baseline fb6d5fb
make -C /tmp/helio-sh7-baseline build/compiler.hlo
make -C /tmp/helio-sh7-baseline helio_stage0 \
    ROOT_DEFINE="'-DHELIO_ROOT=\"$root\"'"
(cd /tmp/helio-sh7-baseline && ./helio_stage0 emit-c build/compiler.hlo \
    --bootstrap-compiler) > /tmp/baseline-sh7.compiler.c
cc -std=c99 -Wall -Wextra -Werror -pedantic -O1 -DHELIO_HOSTED \
    -DHELIO_ROOT="\"$root\"" -DHELIO_VERSION='"0.3.0-dev"' \
    -DHELIO_CODENAME='"Luna"' -I /tmp/helio-sh7-baseline/runtime \
    /tmp/baseline-sh7.compiler.c -o /tmp/helio-pre-sh7 -lm
sh benchmarks/self-compile.sh --baseline /tmp/helio-pre-sh7 \
    --candidate ./helio --runs 5 --verify --profile
```

### Recorded SH7 measurements

Same-host record: Linux x86_64, 8 logical CPUs, `cc` GCC 15.2.0, revision
`fb6d5fb` (bundle SHA-256
`683fdad8a7905afa0415b98531c261b2e294ae4a98654df344ffb74761552c54`,
candidate binary SHA-256
`32b48b6a2a39bda8c3ec44d041133b135134aa4e5584973d3dece8fc98e3f9eb`,
emitted compiler C `68,638` lines / `3,285,900` bytes, SHA-256
`695c185359627434aba188ee98a2ac0677a22dda2e2129c6b95eed51e8b76d4b`), median
of 5 samples via `benchmarks/self-compile.sh --baseline /tmp/helio-pre-sh7
--candidate ./helio --runs 5 --verify --profile`:

| Profile | Pre-SH7 baseline | SH7 candidate | Change |
| --- | ---: | ---: | ---: |
| `emit-c` wall | 3,239.179 ms | 2,827.211 ms | 1.15x faster |
| `emit-c` CPU / peak RSS | 3,238.833 ms / 516,140 KiB | 2,826.823 ms / 165,528 KiB | -67.9% RSS |
| `build` wall | 11,320.463 ms | 10,688.004 ms | 1.06x faster |
| `build` CPU / peak RSS | 11,318.863 ms / 516,152 KiB | 10,685.505 ms / 298,840 KiB | -42.1% RSS |
| `build` child `cc` wall / CPU / RSS | 7,560.486 ms / 7,559.633 ms / 298,852 KiB | 8,225.898 ms / 8,223.622 ms / 298,840 KiB | separate process; same emitted C/flags |
| `emit-c` target | — | — | no SH7 memory target set |

The candidate `build` peak RSS is dominated by the child `cc` process
(298,840 KiB) while the compiler process peak is 165,528 KiB; the baseline
compiler process peak exceeded child `cc`. `--verify` reported byte-identical
compiler C and matching hosted fixture C, diagnostics, and native behavior
across baseline and candidate over the full hosted suite. The child `cc` wall
variation with identical emitted C and flags is same-host noise.

Pre-optimization attribution (instrumented build of the SH7 source before the
first optimization, same host/toolchain/flags, 7,672,368 global allocations):
`global_total=272,849,737` bytes (`frontend=251,008,276`, including
`source_buffers=567,607` and `frontend_other=250,440,669`; `codegen=21,841,461`,
including `emission_buffers=8,388,544`, `emission_output=3,285,900`, and
`codegen_other=10,167,017`). Context arena `context_retained=133,411,584`:
graph `arrays_allocated=100,745,152` (current `50,397,184`, used
`3,827,525` ints of `6,299,648` capacity, 10 grows), handles
`arrays_allocated=20,971,360` (current `10,485,792`, 185,249 entries,
262,144 capacity, 14 grows), string table `table_arrays=4,177,920` (current
`2,097,152`, 90,517 entries), copied strings 181,989 plus 7,335,163 retained
in-context owned-array copies, and 0.27 MiB transient arena peak
(`transient_total=476,024,832` cumulative across 116,160 freed chunks). That
attribution exposed the dominant cost: 7.3 million reads of model span text
went through a `view[string]` snapshot copy, producing 250.4 MB of
process-lifetime text copies across 7.3 million `h_result_copy` calls.

The first measured improvement changes the existing narrow host accessor
`h_compiler_model_span_text` to use the same validated direct string-table
lookup already used by `h_compiler_model_string_get` (`h_host_record_string`),
instead of routing through the Helio `view[string]` helper that inserts the
snapshot copy. Handle validation, zero/stale/wrong-kind checks, field-offset
and string-index bounds checks, and the host-shim allowlist are unchanged.
Post-change attribution: `global_total=29,035,233` bytes (367,043
allocations; `frontend=8,587,009`, `source_buffers=567,607`,
`frontend_other=8,019,402`; `codegen=20,448,224`, `emission_buffers=8,388,544`,
`emission_output=3,285,900`, `codegen_other=8,773,780`), context arena
retained 133,411,584 bytes (graph 100,745,152/50,397,184, handles
20,971,360/10,485,792, string table 4,177,920/2,097,152, copied bytes 181,989
+ owned-copy 7,196,017, other 139,146), transient peak 270,336 bytes,
`allocated_peak_approx=162,479,584` bytes; median phases:
`load_parse_ms=746`, `check_lower_ms=1450`, `emit_c_ms=408`,
`output_take_ms=2`. The pre-optimization phase medians were
`load_parse_ms=754`, `check_lower_ms=1705`, `emit_c_ms=391`,
`output_take_ms=2`.

Evidence-ranked residual candidates (not implemented in this first slice):

1. Adopted above: remove redundant model span-text snapshot copies
   (measured -351 MB RSS, faster `emit-c`/`build`).
2. Graph growth retention/capacity: 100.7 MB cumulative vs 50.4 MB current
   graph arrays with 65% unused capacity; estimated up to ~75 MB RSS reduction,
   but changing graph growth/storage crosses the model/host boundary and needs
   an explicit policy decision.
3. String/span owned-array write copies: 7.2 MB retained in context arena;
   medium safety/model change for ~7 MB.
4. Handle-table growth retention: 21.0 MB cumulative vs 10.5 MB current; small
   ~10 MB benefit.
5. Emission buffer growth retention (8.4 MB cumulative for 3.3 MB output) and
   residual codegen/frontend transient strings; medium risk, smaller benefit.
6. Transient function/iteration text arenas: only 0.27 MB peak (0.48 GB
   cumulative churn); not an RSS priority in this design.

No language features, diagnostic changes, fixture changes, seed-subset/host
shim relaxations, or bootstrap byte comparisons were made. The full gates are
recorded in `doc/features/workstreams/self-compilation-memory.md`.
