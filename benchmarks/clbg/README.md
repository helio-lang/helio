# Helio CLBG kernels

Strict, single-threaded Helio implementations of two Computer Language
Benchmarks Game (CLBG) kernels, each paired with an independently written C
baseline implementing the same standard algorithm:

- [`fannkuch_redux.hlo`](fannkuch_redux.hlo) — pancake-flipping permutation
  checksum, default `N=10`.
- [`mandelbrot.hlo`](mandelbrot.hlo) — IEEE-754 escape-time PBM P4 bitmap,
  default `N=4000`.

Transparent Rust and Zig ports of the same two kernels are also tracked for
comparison:

- [`rust/fannkuch.rs`](rust/fannkuch.rs), [`zig/fannkuch.zig`](zig/fannkuch.zig)
- [`rust/mandelbrot.rs`](rust/mandelbrot.rs),
  [`zig/mandelbrot.zig`](zig/mandelbrot.zig)

Helio and C are measured by [`benchmarks/clbg.sh`](../clbg.sh) and recorded in
[`benchmarks/SCOREBOARD.md`](../SCOREBOARD.md). These implementations are
straightforward reference kernels, not tuned CLBG leaderboard entries. The
Rust and Zig sources are optional comparison ports; the default test suite
does not require either compiler.

## Algorithms and baselines

The Helio sources and the C baselines in [`c/fannkuch_redux.c`](c/fannkuch_redux.c)
and [`c/mandelbrot.c`](c/mandelbrot.c) are independently authored
implementations of the standard CLBG algorithms. They use the same kernel
mathematics, input contract, output format, and compilation flags so
measurements compare compiled Helio output against a matched C implementation.

The Rust and Zig sources preserve the measured kernels' input style: they read
the optional decimal `N` from the `CLBG_N` environment variable and use the same
defaults (`10` and `4000`) when it is unset. They are not a positional-CLI
implementation. The Fannkuch-redux ports include an explicit `N < 2` guard so
`CLBG_N=0` and `CLBG_N=1` produce the same stdout as Helio and C; the original
default `N=10` algorithm and output are unchanged. Mandelbrot keeps strict
floating-point behavior so non-byte-aligned widths and boundary pixels match
Helio's output byte for byte.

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

## Optional Rust and Zig builds and parity checks

The Rust and Zig sources are the historical measured kernels with the
Fannkuch-redux `N < 2` guard added for the shared small-`N` contract. Build
them with the exact flags below; all outputs stay in a temporary directory.
These commands use `cc`, `rustc`, and `zig` from `PATH`; point those names at
another toolchain when needed, and set `LD_LIBRARY_PATH` externally if a
non-system `rustc` needs its own libraries.

```sh
work=$(mktemp -d)
mkdir -p "$work/zig-global-cache" "$work/zig-local-cache"

# Fannkuch-redux
./helio emit-c benchmarks/clbg/fannkuch_redux.hlo > "$work/fannkuch.helio.c"
cc -std=c99 -Wall -Wextra -Werror -pedantic -O3 -I runtime \
    "$work/fannkuch.helio.c" -o "$work/fannkuch-helio" -lm
rustc --edition=2021 -C opt-level=3 -C overflow-checks=yes \
    -C debug-assertions=no benchmarks/clbg/rust/fannkuch.rs \
    -o "$work/fannkuch-rust"
ZIG_GLOBAL_CACHE_DIR="$work/zig-global-cache" \
ZIG_LOCAL_CACHE_DIR="$work/zig-local-cache" \
    zig build-exe benchmarks/clbg/zig/fannkuch.zig -OReleaseSafe -lc \
    -femit-bin="$work/fannkuch-zig"

# Mandelbrot (disable contraction on the C and Rust sides; Zig uses strict mode)
./helio emit-c benchmarks/clbg/mandelbrot.hlo > "$work/mandelbrot.helio.c"
cc -std=c99 -Wall -Wextra -Werror -pedantic -O3 -ffp-contract=off -I runtime \
    "$work/mandelbrot.helio.c" -o "$work/mandelbrot-helio" -lm
rustc --edition=2021 -C opt-level=3 -C overflow-checks=yes \
    -C debug-assertions=no -C llvm-args=-fp-contract=off \
    benchmarks/clbg/rust/mandelbrot.rs -o "$work/mandelbrot-rust"
ZIG_GLOBAL_CACHE_DIR="$work/zig-global-cache" \
ZIG_LOCAL_CACHE_DIR="$work/zig-local-cache" \
    zig build-exe benchmarks/clbg/zig/mandelbrot.zig -OReleaseSafe -lc \
    -femit-bin="$work/mandelbrot-zig"
```

To compare manually with Helio, unset `CLBG_N` for the default run and set it
only for the Rust/Zig binaries; pass the same `N` positionally to Helio:

```sh
(unset CLBG_N; "$work/fannkuch-helio") > "$work/fannkuch-helio.out"
(unset CLBG_N; "$work/fannkuch-rust") > "$work/fannkuch-rust.out"
(unset CLBG_N; "$work/fannkuch-zig") > "$work/fannkuch-zig.out"
cmp "$work/fannkuch-helio.out" "$work/fannkuch-rust.out"
cmp "$work/fannkuch-helio.out" "$work/fannkuch-zig.out"
sha256sum "$work/fannkuch-helio.out"
```

For explicit `N`, run `"$work/fannkuch-helio" "$n"` against
`CLBG_N="$n" "$work/fannkuch-rust"` and `CLBG_N="$n" "$work/fannkuch-zig"`,
then compare the stdout files. The same pattern applies to Mandelbrot. Use
`0`, `1`, `7` for Fannkuch-redux and `0`, `7`, `13`, `17`, `200` for
Mandelbrot; `7`, `13`, and `17` exercise non-byte-aligned PBM rows and `0`
exercises the header-only/empty case.

The optional verification runner performs all of those builds and byte-parity
checks without timing and cleans up its temporary directory:

```sh
sh benchmarks/clbg/verify-rust-zig.sh

# With alternative tools and optional matched target flags
CC=/path/to/cc RUSTC=/path/to/rustc ZIG=/path/to/zig \
    sh benchmarks/clbg/verify-rust-zig.sh --cpu x86-64-v3
```

It accepts `--compiler`, `--rustc`, `--zig`, `--cc`, and `--cpu`; it checks
empty stderr, default stdout SHA-256 hashes, and byte parity across Helio,
Rust, and Zig for the default and small `N` lists above. It is independent of
`make test` and `benchmarks/clbg.sh`.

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
