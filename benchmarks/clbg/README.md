# Helio CLBG kernels

Strict, single-threaded Helio implementations of two Computer Language
Benchmarks Game (CLBG) kernels, each paired with an independently written C
baseline implementing the same standard algorithm:

- [`fannkuch_redux.hlo`](fannkuch_redux.hlo) — pancake-flipping permutation
  checksum, default `N=10`.
- [`mandelbrot.hlo`](mandelbrot.hlo) — IEEE-754 escape-time PBM P4 bitmap,
  default `N=4000`.

Both are measured by [`benchmarks/clbg.sh`](../clbg.sh) and recorded in
[`benchmarks/SCOREBOARD.md`](../SCOREBOARD.md). These implementations are
straightforward reference kernels, not tuned CLBG leaderboard entries.

## Algorithms and baselines

The Helio sources and the C baselines in [`c/fannkuch_redux.c`](c/fannkuch_redux.c)
and [`c/mandelbrot.c`](c/mandelbrot.c) are independently authored
implementations of the standard CLBG algorithms. They use the same kernel
mathematics, input contract, output format, and compilation flags so
measurements compare compiled Helio output against a matched C implementation.

## CLI contract

Both Helio programs accept an optional decimal unsigned integer `N` as the
first argument; extra arguments are ignored. With no argument they use the
benchmark default (`10` for Fannkuch-redux, `4000` for Mandelbrot). Malformed or
out-of-range input writes an error to stderr and exits with status `2` without
writing stdout. The matched C baselines implement the same contract.

Helio has one signed 64-bit integer type (`int`, range
−9223372036854775808 through 9223372036854775807), while the C baselines use
`uint64_t` for non-negative values. The Helio programs therefore:

- accept `N` from `0` through `9223372036854775807`;
- reject negative values as invalid (`error: invalid N: ...`);
- reject values above the signed range as out of range
  (`error: N out of range: ...`);
- use checked signed arithmetic and allocation. A syntactically valid but
  impractically large `N` can trap on allocation failure or checked overflow
  instead of producing output. Benchmark and normal CLI inputs stay far below
  that limit.

`N=0` is accepted: Fannkuch-redux prints zero checksum/flips and Mandelbrot
prints the `P4\n0 0\n` header with no bitmap bytes.

## Expected outputs

The default stdout hashes gate the implementations:

| Kernel | Default `N` | Expected stdout SHA-256 | Output |
| --- | ---: | --- | --- |
| `fannkuch-redux` | `10` | `26f4debed9b9f8db7609e17f35756a3f72c1d85d40977a4377a1ef34ffc4d4c8` | ASCII checksum and `Pfannkuchen(N) = max_flips` |
| `mandelbrot` | `4000` | `d7c903ec07c9bbbb7747b58cd1f174d7ba88b61ad172fb306288bd0fe9140a07` | `P4\nN N\n` header plus `((N+7)>>3)*N` binary PBM bytes |

The Mandelbrot harness compiles **both** the matched C baseline and Helio's
emitted C with `-ffp-contract=off`. Without that flag, fused multiply-add
contraction can flip boundary pixel bits, so both sides use the same
floating-point contraction policy.

## Running the gates and benchmark

From the repository root, after `make`:

```sh
# Correctness gates only (no timing); also part of make test.
sh benchmarks/clbg.sh --verify-only

# Correctness gates followed by 5-sample medians with matched -O3 flags.
sh benchmarks/clbg.sh --runs 5

# Measure with an explicit x86-64-v3 code-generation target.
sh benchmarks/clbg.sh --runs 5 --c-flags '-O3 -march=x86-64-v3'
```

The harness builds Helio's emitted C with
`helio emit-c ...` and compiles it with the same strict C99 warning flags and
optimization flags as the matched C baseline, plus `-I runtime` and `-lm`. It
first checks the default stdout SHA-256, byte-for-byte parity between Helio and
C at default and explicit `N` (`0` and a reduced check `N`), and invalid CLI
behavior. Only after those gates pass does it run `benchmarks/timer.c` samples
and report median wall time, CPU time, peak RSS, and CPU utilization.

The harness accepts `--compiler PATH`, `--runs COUNT`, `--c-flags "FLAGS"`,
`--kernel all|fannkuch-redux|mandelbrot`, and `--verify-only`.
The default `--c-flags` is portable `-O3`; add a `-march` option explicitly
when reporting a target-specific result. The exact flags are printed and must
be recorded with any measurement.

## Notes and limits

- The existing [`benchmarks/mandelbrot.hlo`](../mandelbrot.hlo) is a separate
  192×128 checksum benchmark used by `benchmarks/run.sh`; it is intentionally
  preserved and is not the CLBG PBM kernel.
- The other standard CLBG kernels (`nbody`, `spectral-norm`, `binary-trees`)
  are not implemented here and are listed as unmeasured in the scoreboard.
- Results are for this repository's Helio emitted C and the matched C baseline
  on the recorded host, compiler, and flags.
