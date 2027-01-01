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

Phase timing can be added locally in `compiler/compile.hlo` around
loading/parsing (`compile_parse_source_record`/`compile_parse_modules`),
checking (`sem_check_program`), and emissions (`codegen_program`), but profile
instrumentation is exploratory and must not change emitted C or diagnostics.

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
`doc/features.md` for the SH6 verification record and
[ADR 0056](../doc/internals/decisions/0056-self-compilation-performance-policy.md)
for the policy rationale.
