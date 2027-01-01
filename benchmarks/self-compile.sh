#!/bin/sh
# Reproducible hosted self-compilation benchmark and comparison gate.
#
# Profiles `emit-c build/compiler.hlo --bootstrap-compiler` and the matching
# `build` (including its child `cc` work) using the default compiler flags
# selected by each compiler binary.  Optionally verifies that the baseline and
# candidate compilers emit identical compiler C, hosted fixture C, diagnostics,
# and native-behavior outputs, and that both pass the shared hosted suite.
set -eu

benchmarks=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
root=$(CDPATH= cd -- "$benchmarks/.." && pwd -P)
bundle_rel="build/compiler.hlo"
bundle="$root/$bundle_rel"
baseline=
candidate="$root/helio"
runs=5
verify=0
profile=0
outdir=

usage() {
    printf 'usage: sh benchmarks/self-compile.sh [--baseline PATH] [--candidate PATH] [--compiler PATH] [--runs COUNT] [--verify] [--profile] [--output DIR]\n'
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
        --baseline)
            need_value "$@"
            baseline=$2
            shift 2
            ;;
        --candidate|--compiler)
            need_value "$@"
            candidate=$2
            shift 2
            ;;
        --runs)
            need_value "$@"
            runs=$2
            shift 2
            ;;
        --verify)
            verify=1
            shift
            ;;
        --profile)
            profile=1
            shift
            ;;
        --output)
            need_value "$@"
            outdir=$2
            shift 2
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

absolute_path() {
    case "$1" in
        /*) printf '%s' "$1" ;;
        *) printf '%s/%s' "$PWD" "$1" ;;
    esac
}

candidate=$(absolute_path "$candidate")
if [ -n "$baseline" ]; then
    baseline=$(absolute_path "$baseline")
fi

for compiler in "$candidate" ${baseline:+"$baseline"}; do
    if [ ! -f "$compiler" ] || [ ! -x "$compiler" ]; then
        printf 'Compiler is not executable: %s. Run make first or pass --baseline/--candidate.\n' "$compiler" >&2
        exit 2
    fi
done
if [ ! -f "$bundle" ]; then
    printf 'Missing %s; run make first.\n' "$bundle" >&2
    exit 2
fi

case "$outdir" in
    '') ;;
    /*) mkdir -p "$outdir" ;;
    *) outdir="$PWD/$outdir"; mkdir -p "$outdir" ;;
esac

export LC_ALL=C
cc=${CC:-cc}
cd "$root"

work=$(mktemp -d "${TMPDIR:-/tmp}/helio-self-compile.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

fail() {
    printf 'self-compile check failure: %s\n' "$*" >&2
    exit 1
}

"$cc" -std=c99 -Wall -Wextra -Werror -pedantic "$benchmarks/timer.c" -o "$work/timer"

# The compiler spawns $CC with its internal compiler-build arguments.  Wrap
# that invocation with timer.c so child cc wall/CPU/RSS are recorded separately
# from the compiler's own emit-c and build measurements.
cat > "$work/cc-wrap" <<EOF
#!/bin/sh
exec "$work/timer" /dev/null "$cc" "\$@" >> "\${HELIO_CC_LOG:?}"
EOF
chmod +x "$work/cc-wrap"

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

hash_file() {
    if command -v sha256sum > /dev/null 2>&1; then
        sha256sum "$1" | awk '{ print $1 }'
    elif command -v shasum > /dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{ print $1 }'
    else
        cksum "$1" | awk '{ print $1 "-" $2 }'
    fi
}

version_value() {
    sed -n 's/^#define HELIO_VERSION "\([^"]*\)"$/\1/p' "$root/stage0/version.h"
}

codename_value() {
    sed -n 's/^#define HELIO_CODENAME "\([^"]*\)"$/\1/p' "$root/stage0/version.h"
}

build_profile_binary() {
    prefix=$1
    compiler_c="$work/$prefix.compiler.c"
    profile_bin="$work/$prefix.profile"
    version=$(version_value)
    codename=$(codename_value)
    "$cc" -std=c99 -Wall -Wextra -Werror -pedantic -O1 \
        -DHELIO_HOSTED -DHELIO_PROFILE \
        -DHELIO_ROOT="\"$root\"" \
        -DHELIO_VERSION="\"$version\"" \
        -DHELIO_CODENAME="\"$codename\"" \
        -Iruntime "$compiler_c" -o "$profile_bin" -lm
}

profile_attribution() {
    prefix=$1
    profile_bin="$work/$prefix.profile"
    report="$work/$prefix.profile.report"
    raw="$work/$prefix.profile.raw"
    : > "$raw"
    sample=0
    while [ "$sample" -lt "$runs" ]; do
        HELIO_PROFILE=1 "$profile_bin" emit-c "$bundle_rel" --bootstrap-compiler \
            > /dev/null 2>> "$raw"
        sample=$((sample + 1))
    done
    awk -v runs="$runs" '
        function median(key, n,    i, j, t, v, low, high) {
            for (i = 1; i <= n; i++) v[i] = values[key SUBSEP i]
            for (i = 1; i <= n; i++) {
                for (j = i + 1; j <= n; j++) {
                    if (v[j] < v[i]) { t = v[i]; v[i] = v[j]; v[j] = t }
                }
            }
            low = v[int((n + 1) / 2)]
            high = v[int(n / 2) + 1]
            return (low + high) / 2
        }
        /^helio-profile: phase / {
            split($0, parts, " ")
            split(parts[3], kv, "=")
            counts[kv[1]]++
            values[kv[1] SUBSEP counts[kv[1]]] = kv[2] + 0
            next
        }
        /^helio-profile: / {
            if (!seen[$0]++) print
        }
        END {
            split("load_parse_ms check_lower_ms emit_c_ms output_take_ms", order, " ")
            for (i = 1; i <= 4; i++) {
                key = order[i]
                if (counts[key] > 0)
                    printf "helio-profile: phase %s=%.1f\n", key, median(key, counts[key])
            }
        }
    ' "$raw" > "$report"
}

profile() (
    label=$1
    compiler=$2
    prefix=$3
    emit_samples="$work/$prefix.emit.samples"
    build_samples="$work/$prefix.build.samples"
    cc_samples="$work/$prefix.cc.samples"
    : > "$emit_samples"
    : > "$build_samples"
    : > "$cc_samples"
    sample=0
    while [ "$sample" -lt "$runs" ]; do
        "$work/timer" /dev/null "$compiler" emit-c "$bundle_rel" --bootstrap-compiler \
            >> "$emit_samples"
        : > "$work/$prefix.cc.last"
        rm -f "$work/$prefix.out"
        CC="$work/cc-wrap" HELIO_CC_LOG="$work/$prefix.cc.last" \
            "$work/timer" /dev/null "$compiler" build "$bundle_rel" \
            -o "$work/$prefix.out" --bootstrap-compiler >> "$build_samples"
        count=$(wc -l < "$work/$prefix.cc.last" | tr -d ' ')
        [ "$count" -eq 1 ] ||
            fail "$label build invoked child cc $count times; expected one"
        cat "$work/$prefix.cc.last" >> "$cc_samples"
        rm -f "$work/$prefix.out"
        sample=$((sample + 1))
    done

    emit_metrics=$(printf '%s %s %s %s' \
        "$(median_column "$emit_samples" 1)" \
        "$(median_column "$emit_samples" 2)" \
        "$(median_column "$emit_samples" 3)" \
        "$(median_column "$emit_samples" 4)")
    build_metrics=$(printf '%s %s %s %s' \
        "$(median_column "$build_samples" 1)" \
        "$(median_column "$build_samples" 2)" \
        "$(median_column "$build_samples" 3)" \
        "$(median_column "$build_samples" 4)")
    cc_metrics=$(printf '%s %s %s %s' \
        "$(median_column "$cc_samples" 1)" \
        "$(median_column "$cc_samples" 2)" \
        "$(median_column "$cc_samples" 3)" \
        "$(median_column "$cc_samples" 4)")
    printf '%s\n%s\n%s\n' "$emit_metrics" "$build_metrics" "$cc_metrics" \
        > "$work/$prefix.metrics"
)

print_profile() {
    label=$1
    compiler=$2
    prefix=$3
    {
        IFS= read -r emit
        IFS= read -r build
        IFS= read -r cc
    } < "$work/$prefix.metrics"
    set -- $emit
    ew=$1; ec=$2; er=$3; eu=$4
    set -- $build
    bw=$1; bc=$2; br=$3; bu=$4
    set -- $cc
    cw=$1; cc_cpu=$2; cr=$3; cu=$4
    printf '%s (%s)\n' "$label" "$compiler"
    printf '  emit-c: wall=%s ms  cpu=%s ms  rss=%s KiB  cpu%%=%s\n' \
        "$ew" "$ec" "$er" "$eu"
    printf '  build:  wall=%s ms  cpu=%s ms  rss=%s KiB  cpu%%=%s\n' \
        "$bw" "$bc" "$br" "$bu"
    printf '  child cc: wall=%s ms  cpu=%s ms  rss=%s KiB  cpu%%=%s\n' \
        "$cw" "$cc_cpu" "$cr" "$cu"
}

capture_checks() (
    prefix=$1
    compiler=$2
    compiler_c="$work/$prefix.compiler.c"
    "$compiler" emit-c "$bundle_rel" --bootstrap-compiler > "$compiler_c"
    [ -s "$compiler_c" ] || fail "$prefix emitted empty compiler C"
    if [ "$verify" -eq 1 ]; then
        sh tests/host-shim.sh "$root" "$compiler_c" > "$work/$prefix.host-shim.log"
        mkdir -p "$work/$prefix.corpus"
        sh tests/suite.sh "$compiler" "$work/$prefix.corpus" > "$work/$prefix.suite.log"
        "$compiler" emit-c doc/examples/io/path_parts.hlo > "$work/$prefix.path.c"
        "$compiler" run doc/examples/io/path_parts.hlo > "$work/$prefix.path.stdout"
        printf 'reports/2026/summary.txt\nreports/2026\nsummary.txt\nsummary\n.txt\nfalse\n' \
            > "$work/path.expected"
        cmp "$work/path.expected" "$work/$prefix.path.stdout"
        cat > "$work/qualified-math.hlo" <<'PROGRAM'
import io;
import math;
func main() { io.println(math.sqrt(81.0)); io.println(math.gcd(42, 18)); io.println(math.PI > 3.0); }
PROGRAM
        "$compiler" emit-c "$work/qualified-math.hlo" > "$work/$prefix.math.c"
        "$compiler" run "$work/qualified-math.hlo" > "$work/$prefix.math.stdout"
        printf '9\n6\ntrue\n' > "$work/math.expected"
        cmp "$work/math.expected" "$work/$prefix.math.stdout"
        printf 'func main() { val x = ; }\n' > "$work/malformed.hlo"
        if "$compiler" emit-c "$work/malformed.hlo" > "$work/$prefix.malformed.c" \
            2> "$work/$prefix.malformed.err"; then
            fail "$prefix compiled malformed source"
        fi
        grep -q 'malformed.hlo:1:23: error: expected expression' "$work/$prefix.malformed.err" ||
            fail "$prefix malformed diagnostic changed"
    fi
)

if [ -n "$baseline" ]; then
    profile baseline "$baseline" baseline
    profile candidate "$candidate" candidate
else
    profile candidate "$candidate" candidate
fi

capture_checks candidate "$candidate"
if [ -n "$baseline" ]; then
    capture_checks baseline "$baseline"
fi

if [ "$profile" -eq 1 ]; then
    build_profile_binary candidate
    profile_attribution candidate
fi

revision=$(git -C "$root" rev-parse HEAD 2>/dev/null || true)
if [ -z "$revision" ]; then revision=unknown; fi
cpu_count=$(getconf _NPROCESSORS_ONLN 2>/dev/null || true)
if [ -z "$cpu_count" ]; then cpu_count=unknown; fi
cc_version=$("$cc" --version 2>/dev/null | sed -n '1p' || true)
if [ -z "$cc_version" ]; then cc_version=$cc; fi

printf '%s %s | CC=%s (%s) | CPUs=%s | revision=%s | median of %s samples | %s\n' \
    "$(uname -s)" "$(uname -m)" "$cc" "$cc_version" "$cpu_count" "$revision" "$runs" \
    "same-host baseline-vs-candidate comparison"
printf 'flags: internal=-std=c99 -Wall -Wextra -Werror -pedantic -O1 -DHELIO_HOSTED; public build=default; profile=-DHELIO_PROFILE\n'
printf 'bundle: %s sha256=%s\n' "$bundle_rel" "$(hash_file "$bundle")"
printf 'candidate binary: %s sha256=%s\n' "$candidate" "$(hash_file "$candidate")"
if [ -n "$baseline" ]; then
    printf 'baseline binary: %s sha256=%s\n' "$baseline" "$(hash_file "$baseline")"
fi
printf 'candidate emitted C: lines=%s bytes=%s sha256=%s\n' \
    "$(wc -l < "$work/candidate.compiler.c" | tr -d ' ')" \
    "$(wc -c < "$work/candidate.compiler.c" | tr -d ' ')" \
    "$(hash_file "$work/candidate.compiler.c")"
if [ -n "$baseline" ]; then
    printf 'baseline emitted C: lines=%s bytes=%s sha256=%s\n' \
        "$(wc -l < "$work/baseline.compiler.c" | tr -d ' ')" \
        "$(wc -c < "$work/baseline.compiler.c" | tr -d ' ')" \
        "$(hash_file "$work/baseline.compiler.c")"
fi
print_profile candidate "$candidate" candidate
if [ -n "$baseline" ]; then
    print_profile baseline "$baseline" baseline
fi
if [ "$profile" -eq 1 ]; then
    printf 'profile attribution (instrumented candidate emitted C, %s samples, emit-c):\n' "$runs"
    sed 's/^/  /' "$work/candidate.profile.report"
fi

if [ -n "$baseline" ]; then
    cmp "$work/baseline.compiler.c" "$work/candidate.compiler.c" ||
        fail "baseline and candidate emitted different compiler C"
    printf 'PASS: compiler C byte-identical between baseline and candidate (%s lines, %s bytes)\n' \
        "$(wc -l < "$work/candidate.compiler.c" | tr -d ' ')" \
        "$(wc -c < "$work/candidate.compiler.c" | tr -d ' ')"

    if [ "$verify" -eq 1 ]; then
        cmp "$work/baseline.suite.log" "$work/candidate.suite.log" ||
            fail "hosted suite results differ between baseline and candidate"
        diff -r "$work/baseline.corpus" "$work/candidate.corpus" > /dev/null ||
            fail "hosted fixture C or diagnostics differ between baseline and candidate"
        cmp "$work/baseline.path.c" "$work/candidate.path.c" ||
            fail "path fixture C differs between baseline and candidate"
        cmp "$work/baseline.path.stdout" "$work/candidate.path.stdout" ||
            fail "path fixture native behavior differs between baseline and candidate"
        cmp "$work/baseline.math.c" "$work/candidate.math.c" ||
            fail "math fixture C differs between baseline and candidate"
        cmp "$work/baseline.math.stdout" "$work/candidate.math.stdout" ||
            fail "math fixture native behavior differs between baseline and candidate"
        cmp "$work/baseline.malformed.err" "$work/candidate.malformed.err" ||
            fail "malformed-source diagnostic differs between baseline and candidate"
        printf 'PASS: hosted fixture C, diagnostics, and native behavior match across baseline and candidate (full hosted suite)\n'
    fi

    base_emit=$(awk 'NR == 1 { print $1 }' "$work/baseline.metrics")
    cand_emit=$(awk 'NR == 1 { print $1 }' "$work/candidate.metrics")
    base_build=$(awk 'NR == 2 { print $1 }' "$work/baseline.metrics")
    cand_build=$(awk 'NR == 2 { print $1 }' "$work/candidate.metrics")
    base_rss=$(awk 'NR == 1 { print $3 }' "$work/baseline.metrics")
    cand_rss=$(awk 'NR == 1 { print $3 }' "$work/candidate.metrics")
    base_emit_cpu=$(awk 'NR == 1 { print $2 }' "$work/baseline.metrics")
    cand_emit_cpu=$(awk 'NR == 1 { print $2 }' "$work/candidate.metrics")
    base_build_cpu=$(awk 'NR == 2 { print $2 }' "$work/baseline.metrics")
    cand_build_cpu=$(awk 'NR == 2 { print $2 }' "$work/candidate.metrics")
    base_build_rss=$(awk 'NR == 2 { print $3 }' "$work/baseline.metrics")
    cand_build_rss=$(awk 'NR == 2 { print $3 }' "$work/candidate.metrics")
    base_cc=$(awk 'NR == 3 { print $1 " " $2 " " $3 }' "$work/baseline.metrics")
    cand_cc=$(awk 'NR == 3 { print $1 " " $2 " " $3 }' "$work/candidate.metrics")
    awk -v base="$base_emit" -v cand="$cand_emit" -v brss="$base_rss" -v crss="$cand_rss" 'BEGIN {
        speedup = cand > 0 ? base / cand : 0
        rss_change = brss > 0 ? (crss - brss) * 100.0 / brss : 0
        printf "comparison: emit-c speedup=%.2fx (aspirational 2.00x target: %s, peak RSS %s -> %s KiB, %.1f%% change)\n",
            speedup, (speedup >= 2.0) ? "PASS" : "NOT MET", brss, crss, rss_change
    }'
    awk -v bw="$base_emit" -v cw="$cand_emit" -v bc="$base_emit_cpu" -v cc="$cand_emit_cpu" 'BEGIN {
        printf "comparison: emit-c wall %s -> %s ms, CPU %s -> %s ms\n", bw, cw, bc, cc
    }'
    awk -v base="$base_build" -v cand="$cand_build" -v brss="$base_build_rss" -v crss="$cand_build_rss" 'BEGIN {
        speedup = cand > 0 ? base / cand : 0
        rss_change = brss > 0 ? (crss - brss) * 100.0 / brss : 0
        printf "comparison: build speedup=%.2fx (child cc tracked separately, peak RSS %s -> %s KiB, %.1f%% change)\n",
            speedup, brss, crss, rss_change
    }'
    awk -v bw="$base_build" -v cw="$cand_build" -v bc="$base_build_cpu" -v cc="$cand_build_cpu" 'BEGIN {
        printf "comparison: build wall %s -> %s ms, CPU %s -> %s ms\n", bw, cw, bc, cc
    }'
    printf 'comparison: child cc baseline wall/cpu/rss %s -> candidate %s (separate process)\n' \
        "$base_cc" "$cand_cc"
fi

if [ -n "$outdir" ]; then
    cp "$work/candidate.compiler.c" "$outdir/candidate.compiler.c"
    cp "$work/candidate.metrics" "$outdir/candidate.metrics"
    if [ -n "$baseline" ]; then
        cp "$work/baseline.compiler.c" "$outdir/baseline.compiler.c"
        cp "$work/baseline.metrics" "$outdir/baseline.metrics"
    fi
    if [ "$verify" -eq 1 ]; then
        cp "$work/candidate.suite.log" "$outdir/candidate.suite.log"
        cp -R "$work/candidate.corpus" "$outdir/candidate.corpus"
        cp "$work/candidate.path.c" "$outdir/candidate.path.c"
        cp "$work/candidate.path.stdout" "$outdir/candidate.path.stdout"
        cp "$work/candidate.math.c" "$outdir/candidate.math.c"
        cp "$work/candidate.math.stdout" "$outdir/candidate.math.stdout"
        cp "$work/candidate.malformed.err" "$outdir/candidate.malformed.err"
        if [ -n "$baseline" ]; then
            cp "$work/baseline.suite.log" "$outdir/baseline.suite.log"
            cp -R "$work/baseline.corpus" "$outdir/baseline.corpus"
        fi
    fi
    if [ "$profile" -eq 1 ]; then
        cp "$work/candidate.profile.report" "$outdir/candidate.profile.report"
    fi
fi
