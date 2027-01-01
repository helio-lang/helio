#!/bin/sh
# Correctness-gated CLBG kernels for Helio.
#
# Builds each Helio benchmark's emitted C99 and the matched C baseline with the
# same optimization flags, verifies stdout bytes against the expected SHA-256
# checksums, checks CLI edge cases, and only then measures both binaries with
# benchmarks/timer.c.
set -eu

benchmarks=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
root=$(CDPATH= cd -- "$benchmarks/.." && pwd -P)
compiler="$root/helio"
runs=5
c_flags=${HELIO_CLBG_CFLAGS:--O3}
kernel=all
verify_only=0

# Expected stdout hashes for the standard CLBG kernels.
fannkuch_n=10
fannkuch_scrub_n=7
fannkuch_sha256=26f4debed9b9f8db7609e17f35756a3f72c1d85d40977a4377a1ef34ffc4d4c8
mandelbrot_n=4000
mandelbrot_scrub_n=200
mandelbrot_sha256=d7c903ec07c9bbbb7747b58cd1f174d7ba88b61ad172fb306288bd0fe9140a07

usage() {
    printf '%s\n' 'usage: sh benchmarks/clbg.sh [--compiler PATH] [--runs COUNT] [--c-flags "FLAGS"] [--kernel all|fannkuch-redux|mandelbrot] [--verify-only]'
}

need_value() {
    if [ "$#" -lt 2 ]; then
        usage >&2
        exit 2
    fi
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --help)
            usage
            exit 0
            ;;
        --compiler)
            need_value "$@"
            compiler=$2
            shift 2
            ;;
        --runs)
            need_value "$@"
            runs=$2
            shift 2
            ;;
        --c-flags)
            need_value "$@"
            c_flags=$2
            shift 2
            ;;
        --kernel)
            need_value "$@"
            kernel=$2
            shift 2
            ;;
        --verify-only)
            verify_only=1
            shift
            ;;
        *)
            usage >&2
            exit 2
            ;;
    esac
done

case "$runs" in
    ''|*[!0-9]*) runs=0 ;;
esac
if ! [ "$runs" -gt 0 ] 2>/dev/null; then
    printf '%s\n' '--runs must be a positive integer' >&2
    exit 2
fi

case "$kernel" in
    all|fannkuch-redux|fannkuch_redux|mandelbrot) ;;
    *)
        printf '%s\n' '--kernel must be all, fannkuch-redux, or mandelbrot' >&2
        exit 2
        ;;
esac

case "$compiler" in
    /*) ;;
    *) compiler="$PWD/$compiler" ;;
esac
if [ ! -f "$compiler" ] || [ ! -x "$compiler" ]; then
    printf 'Compiler is not executable: %s. Run make first or pass --compiler.\n' "$compiler" >&2
    exit 2
fi

export LC_ALL=C
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-clbg.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

cc=${CC:-cc}

fail() {
    printf 'clbg benchmark failure: %s\n' "$*" >&2
    exit 1
}

sha256_file() {
    if command -v sha256sum > /dev/null 2>&1; then
        sha256sum "$1" | awk '{ print $1 }'
    elif command -v shasum > /dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{ print $1 }'
    else
        fail 'sha256sum or shasum is required'
    fi
}

median_column() (
    samples=$1
    column=$2
    awk -v n="$runs" -v column="$column" '
        { values[NR] = $column }
        END {
            for (i = 1; i <= NR; i++) {
                for (j = i + 1; j <= NR; j++) {
                    if (values[j] < values[i]) {
                        value = values[i]; values[i] = values[j]; values[j] = value
                    }
                }
            }
            low = values[int((n + 1) / 2)]
            high = values[int(n / 2) + 1]
            printf "%.3f", (low + high) / 2
        }
    ' "$samples"
)

"$cc" -std=c99 -Wall -Wextra -Werror -pedantic "$benchmarks/timer.c" -o "$work/timer"

revision=$(git -C "$root" rev-parse --short=12 HEAD 2>/dev/null || true)
if [ -z "$revision" ]; then revision=unknown; fi
cpu_count=$(getconf _NPROCESSORS_ONLN 2>/dev/null || true)
if [ -z "$cpu_count" ]; then cpu_count=unknown; fi
cpu_model=$(awk -F': ' '/model name/ { print $2; exit }' /proc/cpuinfo 2>/dev/null || true)
if [ -z "$cpu_model" ]; then cpu_model=$(uname -p 2>/dev/null || printf '%s' unknown); fi
cc_version=$("$cc" --version 2>/dev/null | sed -n '1p' || true)
if [ -z "$cc_version" ]; then cc_version=$cc; fi
helio_version=$("$compiler" --version 2>/dev/null | sed -n '1p' || true)
if [ -z "$helio_version" ]; then helio_version=unknown; fi

printf '%s %s | host=%s | CPUs=%s | revision=%s\n' \
    "$(uname -s)" "$(uname -m)" "$cpu_model" "$cpu_count" "$revision"
printf 'helio: %s (%s)\n' "$compiler" "$helio_version"
printf 'cc: %s (%s)\n' "$cc" "$cc_version"
if [ "$verify_only" -eq 1 ]; then
    printf 'mode: correctness gate only; samples would be %s\n' "$runs"
else
    printf 'measurement: median of %s samples per binary; %s\n' "$runs" \
        'Helio emitted C and matched C baseline use identical compiler/link flags'
fi

prepare() {
    name=$1
    source=$2
    c_source=$3
    flags=$4

    "$compiler" emit-c "$source" > "$work/$name.helio.c" ||
        fail "$name: Helio emit-c failed"
    [ -s "$work/$name.helio.c" ] || fail "$name: Helio emitted empty C"

    # The flag string is intentionally word-split; keep paths quoted.
    "$cc" -std=c99 -Wall -Wextra -Werror -pedantic $flags \
        -I"$root/runtime" "$work/$name.helio.c" -o "$work/$name-helio" -lm ||
        fail "$name: strict C compilation of Helio emitted C failed"
    "$cc" -std=c99 -Wall -Wextra -Werror -pedantic $flags \
        "$c_source" -o "$work/$name-c" -lm ||
        fail "$name: strict C compilation of matched baseline failed"

    printf 'build: %s flags="%s" emitted_c_bytes=%s emitted_c_sha256=%s\n' \
        "$name" "$flags" \
        "$(wc -c < "$work/$name.helio.c" | tr -d ' ')" \
        "$(sha256_file "$work/$name.helio.c")"
}

expect_sha256() {
    label=$1
    file=$2
    expected=$3
    actual=$(sha256_file "$file")
    [ "$actual" = "$expected" ] ||
        fail "$label: expected stdout SHA-256 $expected, got $actual"
    printf 'PASS gate: %s stdout sha256=%s\n' "$label" "$actual"
}

gate_default_and_parity() {
    name=$1
    expected_sha=$2
    scrub_n=$3

    "$work/$name-helio" > "$work/$name.helio.out" 2> "$work/$name.helio.err" ||
        fail "$name: Helio binary failed with default arguments"
    [ ! -s "$work/$name.helio.err" ] ||
        fail "$name: Helio binary wrote stderr with default arguments"
    "$work/$name-c" > "$work/$name.c.out" 2> "$work/$name.c.err" ||
        fail "$name: matched C baseline failed with default arguments"
    cmp -s "$work/$name.helio.out" "$work/$name.c.out" ||
        fail "$name: default stdout differs between Helio and C baseline"
    expect_sha256 "$name default N" "$work/$name.helio.out" "$expected_sha"
    [ "$(sha256_file "$work/$name.c.out")" = "$expected_sha" ] ||
        fail "$name: matched C baseline stdout does not match expected SHA-256"

    for n in 0 "$scrub_n"; do
        "$work/$name-helio" "$n" > "$work/$name.helio.out" 2> "$work/$name.helio.err" ||
            fail "$name: Helio binary failed for N=$n"
        [ ! -s "$work/$name.helio.err" ] ||
            fail "$name: Helio binary wrote stderr for N=$n"
        "$work/$name-c" "$n" > "$work/$name.c.out" 2> "$work/$name.c.err" ||
            fail "$name: matched C baseline failed for N=$n"
        cmp -s "$work/$name.helio.out" "$work/$name.c.out" ||
            fail "$name: stdout differs for explicit N=$n"
        printf 'PASS gate: %s explicit N=%s byte parity with matched C baseline (sha256=%s)\n' \
            "$name" "$n" "$(sha256_file "$work/$name.helio.out")"
    done

    check_invalid "$name" abc 'error: invalid N: abc'
    check_invalid "$name" -1 'error: invalid N: -1'
    check_invalid "$name" 9223372036854775808 \
        'error: N out of range: 9223372036854775808'
}

check_invalid() {
    name=$1
    value=$2
    expected_error=$3
    status=0
    "$work/$name-helio" "$value" > "$work/$name.invalid.out" \
        2> "$work/$name.invalid.err" || status=$?
    [ "$status" -eq 2 ] ||
        fail "$name: invalid argument '$value' exited $status, expected 2"
    [ ! -s "$work/$name.invalid.out" ] ||
        fail "$name: invalid argument '$value' wrote stdout"
    printf '%s\n' "$expected_error" > "$work/expected.err"
    cmp -s "$work/expected.err" "$work/$name.invalid.err" ||
        fail "$name: invalid argument '$value' stderr does not match expected diagnostic"
    printf 'PASS gate: %s invalid CLI %s exits 2 with expected stderr\n' "$name" "$value"
}

measure_workload() {
    name=$1
    expected_sha=$2
    helio_samples="$work/$name.helio.samples"
    c_samples="$work/$name.c.samples"
    : > "$helio_samples"
    : > "$c_samples"

    sample=0
    while [ "$sample" -lt "$runs" ]; do
        "$work/timer" "$work/$name.helio.timed.out" "$work/$name-helio" >> "$helio_samples" ||
            fail "$name: timed Helio run failed"
        [ "$(sha256_file "$work/$name.helio.timed.out")" = "$expected_sha" ] ||
            fail "$name: Helio output changed during timed sample $((sample + 1))"
        "$work/timer" "$work/$name.c.timed.out" "$work/$name-c" >> "$c_samples" ||
            fail "$name: timed matched C run failed"
        [ "$(sha256_file "$work/$name.c.timed.out")" = "$expected_sha" ] ||
            fail "$name: matched C output changed during timed sample $((sample + 1))"
        sample=$((sample + 1))
    done

    hw=$(median_column "$helio_samples" 1)
    hc=$(median_column "$helio_samples" 2)
    hr=$(median_column "$helio_samples" 3)
    hu=$(median_column "$helio_samples" 4)
    cw=$(median_column "$c_samples" 1)
    ccpu=$(median_column "$c_samples" 2)
    cr=$(median_column "$c_samples" 3)
    cu=$(median_column "$c_samples" 4)
    speedup=$(awk -v c="$cw" -v h="$hw" 'BEGIN { printf "%.3f", (h > 0 ? c / h : 0) }')

    printf 'RESULT %s flags="%s"\n' "$name" "$3"
    printf '  Helio emitted C: wall=%s ms cpu=%s ms rss=%s KiB cpu%%=%s\n' \
        "$hw" "$hc" "$hr" "$hu"
    printf '  matched C:       wall=%s ms cpu=%s ms rss=%s KiB cpu%%=%s\n' \
        "$cw" "$ccpu" "$cr" "$cu"
    printf '  C/Helio wall ratio: %s (values above 1.0 mean Helio emitted C was faster on this host)\n' \
        "$speedup"
}

maybe_fannkuch() {
    [ "$kernel" = all ] || [ "$kernel" = fannkuch-redux ] || [ "$kernel" = fannkuch_redux ] || return 0
    flags="$c_flags"
    prepare fannkuch-redux "$benchmarks/clbg/fannkuch_redux.hlo" \
        "$benchmarks/clbg/c/fannkuch_redux.c" "$flags"
    printf 'default: N=%s; explicit checks: N=0 and N=%s\n' "$fannkuch_n" "$fannkuch_scrub_n"
    gate_default_and_parity fannkuch-redux "$fannkuch_sha256" "$fannkuch_scrub_n"
    if [ "$verify_only" -eq 0 ]; then
        measure_workload fannkuch-redux "$fannkuch_sha256" "$flags"
    fi
}

maybe_mandelbrot() {
    [ "$kernel" = all ] || [ "$kernel" = mandelbrot ] || return 0
    # IEEE-754 boundary pixels require disabling fused multiply-add contraction
    # for both implementations so they produce identical output.
    flags="$c_flags -ffp-contract=off"
    prepare mandelbrot "$benchmarks/clbg/mandelbrot.hlo" \
        "$benchmarks/clbg/c/mandelbrot.c" "$flags"
    printf 'default: N=%s; explicit checks: N=0 and N=%s\n' "$mandelbrot_n" "$mandelbrot_scrub_n"
    gate_default_and_parity mandelbrot "$mandelbrot_sha256" "$mandelbrot_scrub_n"
    if [ "$verify_only" -eq 0 ]; then
        measure_workload mandelbrot "$mandelbrot_sha256" "$flags"
    fi
}

maybe_fannkuch
maybe_mandelbrot

if [ "$verify_only" -eq 1 ]; then
    printf 'PASS: CLBG correctness gates complete (no timing requested)\n'
else
    printf 'PASS: CLBG correctness gates and timing complete\n'
fi
