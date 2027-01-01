# Helio CLBG kernel scoreboard

This scoreboard tracks correctness-gated CLBG kernel measurements for Helio.
Rows without a recorded run are explicitly **unmeasured** and must not be read
as zero or inferred from another implementation. The values below compare
Helio's **emitted C** against the matched **C baseline** compiled with identical
flags; they are not tuned CLBG leaderboard results.

## Recorded measurement

- **Date:** 2027-01-01
- **Host:** Linux x86_64, Intel(R) Core(TM) i5-8300H CPU @ 2.30GHz, 8 logical
  CPUs, kernel `7.0.0-48-generic`
- **Helio:** `Helio 0.3.16-dev (Luna)`, repository base revision
  `3db327102872` with uncommitted CG1 backend changes
- **C compiler:** `cc` — `cc (Ubuntu 15.2.0-16ubuntu1) 15.2.0`
- **Compile/link flags for both sides:**
  - Fannkuch-redux: `-std=c99 -Wall -Wextra -Werror -pedantic -O3 -march=x86-64-v3 -I runtime ... -lm`
  - Mandelbrot: `-std=c99 -Wall -Wextra -Werror -pedantic -O3 -march=x86-64-v3 -ffp-contract=off -I runtime ... -lm`
- **Samples:** median of 5 timed runs per binary; correctness gates passed
  before timing.
- **Command:**

  ```sh
  make
  sh benchmarks/clbg.sh --compiler ./helio --runs 5 --c-flags '-O3 -march=x86-64-v3'
  ```

| Kernel | Default `N` | Status | Helio emitted C (median wall / CPU / peak RSS) | Matched C baseline (median wall / CPU / peak RSS) | C/Helio wall |
| --- | ---: | --- | --- | --- | ---: |
| `fannkuch-redux` | 10 | **measured** | 240.638 ms / 240.554 ms / 1524 KiB | 171.191 ms / 171.089 ms / 1652 KiB | 0.711 |
| `mandelbrot` | 4000 | **measured** | 1200.706 ms / 1200.526 ms / 5492 KiB | 1189.095 ms / 1188.813 ms / 3572 KiB | 0.990 |
| `nbody` | — | **unmeasured** (not implemented) | — | — | — |
| `spectral-norm` | — | **unmeasured** (not implemented) | — | — | — |
| `binary-trees` | — | **unmeasured** (not implemented) | — | — | — |

`C/Helio wall` is matched-C median wall divided by Helio-emitted-C median wall,
using the convention that values above `1.0` mean the Helio side was faster on
this host. On this run the matched C baseline was effectively tied on
Mandelbrot (C/Helio wall 0.990) and faster on Fannkuch-redux. This is one host
and one sample set, not a statistical significance claim.

### Correctness gate evidence for this run

| Kernel | Default stdout SHA-256 | Other checks |
| --- | --- | --- |
| `fannkuch-redux` | `26f4debed9b9f8db7609e17f35756a3f72c1d85d40977a4377a1ef34ffc4d4c8` | byte parity with C at `N=0` and `N=7`; invalid CLI exits 2 |
| `mandelbrot` | `d7c903ec07c9bbbb7747b58cd1f174d7ba88b61ad172fb306288bd0fe9140a07` | binary PBM P4 byte parity with C at `N=0` and `N=200`; invalid CLI exits 2; `-ffp-contract=off` on both sides |

Emitted C hashes from this run:
`fannkuch_redux.hlo` emitted 18,338 bytes with SHA-256
`a88dfe99cb33faf6adf8b1996ce5591f57f2a4874ad2e4a5a8364afe056eacf5`;
`mandelbrot.hlo` emitted 12,673 bytes with SHA-256
`6ea715b4a28219ef7fc4a3b8f0e75b8ea9b853c3e934206e07d1ecf00dddc625`.

## Same-machine Helio / Rust / Zig comparison

This is a separate measurement from the matched-C comparison above. It uses
different runtime/toolchain combinations and a 12-run protocol, so its ratios
must not be combined or compared directly with the matched-C ratios.

- **Date:** 2027-01-01
- **Host:** Linux x86_64, Intel(R) Core(TM) i5-8300H CPU @ 2.30GHz; timed
  processes pinned to logical core 0
- **Helio side:** Helio-emitted C compiled with Clang 19.1.7, `-O3
  -march=x86-64-v3`; Mandelbrot additionally used `-ffp-contract=off`
- **Rust side:** Rust 1.93.1, `opt-level=3`, `target-cpu=x86-64-v3`,
  `overflow-checks=yes`
- **Zig side:** Zig 0.17.1, `ReleaseSafe`, `-mcpu=x86_64_v3 -lc`
- **Samples:** median of 12 timed runs per binary per kernel; the six
  permutations of `helio rust zig` were rotated twice to reduce ordering bias
- **Correctness:** all three implementations produced byte-identical output at
  the default sizes (`N=10` for Fannkuch-redux, `N=4000` for Mandelbrot) and at
  `N=7`; the default stdout hashes matched the correctness-gate hashes above

| Kernel | Default `N` | Helio emitted C median wall | Rust median wall | Zig median wall | Rust/Helio wall | Zig/Helio wall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `fannkuch-redux` | 10 | 250.538 ms | 242.293 ms | 223.248 ms | 0.967 | 0.891 |
| `mandelbrot` | 4000 | 1234.480 ms | 1263.246 ms | 1216.384 ms | 1.023 | 0.985 |

`Rust/Helio wall` is the Rust median wall time divided by the Helio-emitted-C
median wall time; `Zig/Helio wall` is defined the same way. Using the same
direction convention as the C table, values above `1.0` mean the Helio side was
faster on this host, and values below `1.0` mean the Rust or Zig side was
faster. On this run Rust was faster on Fannkuch-redux and Helio was faster on
Mandelbrot. Zig was faster on both kernels. These are separately authored
equivalent implementations with some algorithm-level differences (for example,
work-array copying/reversal form and output buffering/formatting paths), so the
small differences are not a statistical significance claim.

The recheck passed `benchmarks/clbg/verify-rust-zig.sh --cpu x86-64-v3` with
the locally available toolchains. The raw samples (`samples.tsv`), measurement
script (`run.sh`) and temporary binaries are in `/tmp/helio-score-compare.Ks3mGk`
and are not tracked in this repository.
The measured Rust and Zig source implementations are now tracked as
[`clbg/rust/fannkuch.rs`](clbg/rust/fannkuch.rs),
[`clbg/zig/fannkuch.zig`](clbg/zig/fannkuch.zig),
[`clbg/rust/mandelbrot.rs`](clbg/rust/mandelbrot.rs), and
[`clbg/zig/mandelbrot.zig`](clbg/zig/mandelbrot.zig). The tracked Fannkuch-redux
ports add an explicit `N < 2` guard so `N=0` and `N=1` match the Helio/C
contract without changing the default-`N` algorithm or stdout. Exact build
flags, manual comparison commands, and the optional
[`clbg/verify-rust-zig.sh`](clbg/verify-rust-zig.sh) byte-parity runner are
documented in [`clbg/README.md`](clbg/README.md). The measurement script and raw
samples remain temporary artifacts, so reproducing this exact historical table
from the checkout alone is still not guaranteed. This remains one host and one
sample set, not a tuned benchmark leaderboard result.

## Updating the scoreboard

Measure with the [tracked runner](clbg.sh), record the full host/compiler/flags header,
and replace only rows actually measured on that run. Keep unmeasured kernels
explicitly marked; never copy values from another implementation or machine.
See [`benchmarks/clbg/README.md`](clbg/README.md) for the CLI contract and
correctness gate details, and [`benchmarks/README.md`](README.md) for general
benchmark methodology.
