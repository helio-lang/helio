#!/bin/sh
# Verify the correctness-gated CLBG benchmark sources and matched C baselines.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
compiler=${1:-"$root/helio"}
cc=${CC:-cc}

case "$compiler" in
    /*) ;;
    *) compiler="$PWD/$compiler" ;;
esac
if [ ! -f "$compiler" ] || [ ! -x "$compiler" ]; then
    printf 'Compiler is not executable: %s\n' "$compiler" >&2
    exit 2
fi

cd "$root"
CC="$cc" sh benchmarks/clbg.sh --compiler "$compiler" --verify-only
printf 'PASS: CLBG benchmark correctness and byte-parity gates\n'
