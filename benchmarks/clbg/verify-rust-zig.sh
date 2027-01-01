#!/bin/sh
# Optional verification for the tracked Rust and Zig CLBG kernels.
#
# Builds Helio's emitted C, Rust, and Zig binaries in a temporary directory,
# then checks byte-identical stdout at the default sizes and representative
# small N values. It does not run by default from make test and does not time
# the binaries. No build artifacts are written inside the repository.
set -eu

unset CLBG_N

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
root=$(CDPATH= cd -- "$script_dir/../.." && pwd -P)
compiler=${HELIO_COMPILER:-$root/helio}
rustc_bin=${RUSTC:-rustc}
zig_bin=${ZIG:-zig}
cc_bin=${CC:-cc}
cpu=${BENCH_CPU:-}

usage() {
    cat <<'EOF'
usage: sh benchmarks/clbg/verify-rust-zig.sh [options]

Options:
  --compiler PATH   Helio compiler (default: $HELIO_COMPILER or repo/helio)
  --rustc PATH      Rust compiler (default: $RUSTC or rustc on PATH)
  --zig PATH        Zig compiler (default: $ZIG or zig on PATH)
  --cc PATH         C compiler (default: $CC or cc on PATH)
  --cpu CPU         optional matched target: -march/-C target-cpu/-mcpu
  --help            print this help

The Helio side uses positional N arguments; the Rust and Zig sources read
CLBG_N from the environment. The runner unsets inherited CLBG_N for default
runs and sets it only for explicit Rust/Zig cases.
EOF
}

need_value() {
    if [ "$#" -lt 2 ]; then
        usage >&2
        exit 2
    fi
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --help|-h)
            usage
            exit 0
            ;;
        --compiler)
            need_value "$@"
            compiler=$2
            shift 2
            ;;
        --rustc)
            need_value "$@"
            rustc_bin=$2
            shift 2
            ;;
        --zig)
            need_value "$@"
            zig_bin=$2
            shift 2
            ;;
        --cc)
            need_value "$@"
            cc_bin=$2
            shift 2
            ;;
        --cpu)
            need_value "$@"
            cpu=$2
            shift 2
            ;;
        *)
            printf 'unknown option: %s\n' "$1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

case "$cpu" in
    *[!A-Za-z0-9_.+-]*)
        printf 'invalid --cpu value: %s\n' "$cpu" >&2
        exit 2
        ;;
esac

resolve_tool() {
    rt_label=$1
    rt_value=$2
    case "$rt_value" in
        */*)
            if [ -f "$rt_value" ] && [ -x "$rt_value" ]; then
                printf '%s\n' "$rt_value"
                return 0
            fi
            ;;
        *)
            if command -v "$rt_value" >/dev/null 2>&1; then
                command -v "$rt_value"
                return 0
            fi
            ;;
    esac
    printf 'required %s is not executable or not on PATH: %s\n' \
        "$rt_label" "$rt_value" >&2
    return 1
}

compiler=$(resolve_tool HELIO_COMPILER "$compiler") || exit 2
rustc_bin=$(resolve_tool RUSTC "$rustc_bin") || exit 2
zig_bin=$(resolve_tool ZIG "$zig_bin") || exit 2
cc_bin=$(resolve_tool CC "$cc_bin") || exit 2

fail() {
    printf 'Rust/Zig CLBG verification failure: %s\n' "$*" >&2
    exit 1
}

sha256_file() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{ print $1 }'
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{ print $1 }'
    else
        fail 'sha256sum or shasum is required'
    fi
}

work=$(mktemp -d "${TMPDIR:-/tmp}/helio-clbg-rust-zig.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

c_cpu_flag=
rust_cpu_flag=
zig_cpu_flag=
if [ -n "$cpu" ]; then
    c_cpu_flag=" -march=$cpu"
    rust_cpu_flag=" -C target-cpu=$cpu"
    zig_cpu=$(printf '%s' "$cpu" | tr '-' '_')
    zig_cpu_flag=" -mcpu=$zig_cpu"
fi

cc_version=$("$cc_bin" --version 2>/dev/null | sed -n '1p' || true)
rustc_version=$("$rustc_bin" --version 2>/dev/null | sed -n '1p' || true)
zig_version=$("$zig_bin" version 2>/dev/null | sed -n '1p' || true)
helio_version=$("$compiler" --version 2>/dev/null | sed -n '1p' || true)
[ -n "$cc_version" ] || fail "C compiler is not runnable: $cc_bin"
[ -n "$rustc_version" ] || fail "Rust compiler is not runnable: $rustc_bin (non-system installs may need LD_LIBRARY_PATH)"
[ -n "$zig_version" ] || fail "Zig compiler is not runnable: $zig_bin"
[ -n "$helio_version" ] || fail "Helio compiler is not runnable: $compiler"

printf 'helio: %s (%s)\n' "$compiler" "$helio_version"
printf 'cc: %s (%s)\n' "$cc_bin" "$cc_version"
printf 'rustc: %s (%s)\n' "$rustc_bin" "$rustc_version"
printf 'zig: %s (%s)\n' "$zig_bin" "$zig_version"

fannkuch_expected=26f4debed9b9f8db7609e17f35756a3f72c1d85d40977a4377a1ef34ffc4d4c8
mandelbrot_expected=d7c903ec07c9bbbb7747b58cd1f174d7ba88b61ad172fb306288bd0fe9140a07

build_kernel() {
    bk_name=$1
    if [ "$bk_name" = fannkuch ]; then
        bk_hlo="$script_dir/fannkuch_redux.hlo"
        bk_rust="$script_dir/rust/fannkuch.rs"
        bk_zig="$script_dir/zig/fannkuch.zig"
        bk_c_fp=
        bk_rust_fp=
    else
        bk_hlo="$script_dir/mandelbrot.hlo"
        bk_rust="$script_dir/rust/mandelbrot.rs"
        bk_zig="$script_dir/zig/mandelbrot.zig"
        bk_c_fp=" -ffp-contract=off"
        bk_rust_fp=" -C llvm-args=-fp-contract=off"
    fi

    "$compiler" emit-c "$bk_hlo" > "$work/$bk_name.helio.c" ||
        fail "$bk_name: Helio emit-c failed"
    [ -s "$work/$bk_name.helio.c" ] ||
        fail "$bk_name: Helio emitted empty C"

    # The flag variables are intentionally word-split; paths stay quoted.
    "$cc_bin" -std=c99 -Wall -Wextra -Werror -pedantic -O3 \
        $c_cpu_flag $bk_c_fp -I"$root/runtime" \
        "$work/$bk_name.helio.c" -o "$work/$bk_name-helio" -lm ||
        fail "$bk_name: strict C compilation of Helio emitted C failed"

    "$rustc_bin" --edition=2021 -C opt-level=3 \
        -C overflow-checks=yes -C debug-assertions=no \
        $rust_cpu_flag $bk_rust_fp "$bk_rust" -o "$work/$bk_name-rust" ||
        fail "$bk_name: Rust compilation failed"

    mkdir -p "$work/zig-global-cache" "$work/zig-local-cache"
    ZIG_GLOBAL_CACHE_DIR="$work/zig-global-cache" \
    ZIG_LOCAL_CACHE_DIR="$work/zig-local-cache" \
        "$zig_bin" build-exe "$bk_zig" -OReleaseSafe -lc \
        $zig_cpu_flag -femit-bin="$work/$bk_name-zig" ||
        fail "$bk_name: Zig compilation failed"

    printf 'built: %s flags: helio-c="-O3%s%s" rust="-C opt-level=3 -C overflow-checks=yes -C debug-assertions=no%s%s" zig="-OReleaseSafe%s"\n' \
        "$bk_name" "$c_cpu_flag" "$bk_c_fp" \
        "$rust_cpu_flag" "$bk_rust_fp" "$zig_cpu_flag"
}

run_helio_case() {
    rhc_bin=$1
    rhc_n=$2
    rhc_out=$3
    rhc_err=$4
    if [ "$rhc_n" = default ]; then
        (unset CLBG_N; "$rhc_bin") >"$rhc_out" 2>"$rhc_err"
    else
        (unset CLBG_N; "$rhc_bin" "$rhc_n") >"$rhc_out" 2>"$rhc_err"
    fi
}

run_env_case() {
    rec_bin=$1
    rec_n=$2
    rec_out=$3
    rec_err=$4
    if [ "$rec_n" = default ]; then
        (unset CLBG_N; "$rec_bin") >"$rec_out" 2>"$rec_err"
    else
        (CLBG_N=$rec_n; export CLBG_N; "$rec_bin") >"$rec_out" 2>"$rec_err"
    fi
}

validate_case() {
    vc_kernel=$1
    vc_label=$2
    vc_n=$3
    vc_expected=$4
    vc_prefix="$work/$vc_kernel-$vc_label"

    run_helio_case "$work/$vc_kernel-helio" "$vc_n" \
        "$vc_prefix-helio.out" "$vc_prefix-helio.err" ||
        fail "$vc_kernel $vc_label: Helio run failed"
    run_env_case "$work/$vc_kernel-rust" "$vc_n" \
        "$vc_prefix-rust.out" "$vc_prefix-rust.err" ||
        fail "$vc_kernel $vc_label: Rust run failed"
    run_env_case "$work/$vc_kernel-zig" "$vc_n" \
        "$vc_prefix-zig.out" "$vc_prefix-zig.err" ||
        fail "$vc_kernel $vc_label: Zig run failed"

    [ ! -s "$vc_prefix-helio.err" ] ||
        fail "$vc_kernel $vc_label: Helio wrote stderr"
    [ ! -s "$vc_prefix-rust.err" ] ||
        fail "$vc_kernel $vc_label: Rust wrote stderr"
    [ ! -s "$vc_prefix-zig.err" ] ||
        fail "$vc_kernel $vc_label: Zig wrote stderr"

    cmp -s "$vc_prefix-helio.out" "$vc_prefix-rust.out" ||
        fail "$vc_kernel $vc_label: stdout differs between Helio and Rust"
    cmp -s "$vc_prefix-helio.out" "$vc_prefix-zig.out" ||
        fail "$vc_kernel $vc_label: stdout differs between Helio and Zig"

    vc_actual=$(sha256_file "$vc_prefix-helio.out")
    if [ -n "$vc_expected" ] && [ "$vc_actual" != "$vc_expected" ]; then
        fail "$vc_kernel $vc_label: expected stdout SHA-256 $vc_expected, got $vc_actual"
    fi
    if [ "$vc_n" = default ]; then
        printf 'PASS parity: kernel=%s N=default sha256=%s\n' \
            "$vc_kernel" "$vc_actual"
    else
        printf 'PASS parity: kernel=%s N=%s sha256=%s\n' \
            "$vc_kernel" "$vc_n" "$vc_actual"
    fi
}

build_kernel fannkuch
validate_case fannkuch default default "$fannkuch_expected"
for n in 0 1 7; do
    validate_case fannkuch "n$n" "$n" ""
done

build_kernel mandelbrot
validate_case mandelbrot default default "$mandelbrot_expected"
for n in 0 7 13 17 200; do
    validate_case mandelbrot "n$n" "$n" ""
done

printf 'PASS: optional Rust/Zig CLBG byte-parity checks complete\n'
