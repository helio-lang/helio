#!/bin/sh
# Focused regression check for opt-in SH7 phase attribution.
# Normal emitted C and diagnostics must stay unchanged; HELIO_PROFILE only adds
# phase timing lines on stderr.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
compiler=${1:-"$root/helio"}
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-profile.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

cat > "$work/unit.hlo" <<'PROGRAM'
func main() -> int {
    var total = 0;
    for i in 0..4 { total += i; }
    total;
}
PROGRAM

"$compiler" emit-c "$work/unit.hlo" > "$work/plain.c" 2> "$work/plain.err"
[ ! -s "$work/plain.err" ] || {
    printf 'unexpected stderr without HELIO_PROFILE:\n' >&2
    cat "$work/plain.err" >&2
    exit 1
}

HELIO_PROFILE= "$compiler" emit-c "$work/unit.hlo" > "$work/empty-env.c" 2> "$work/empty-env.err"
cmp "$work/plain.c" "$work/empty-env.c"
[ ! -s "$work/empty-env.err" ]

HELIO_PROFILE=1 "$compiler" emit-c "$work/unit.hlo" > "$work/profiled.c" 2> "$work/profiled.err"
cmp "$work/plain.c" "$work/profiled.c"
for phase in load_parse_ms check_lower_ms emit_c_ms output_take_ms; do
    grep -q "^helio-profile: phase ${phase}=" "$work/profiled.err" || {
        printf 'missing opt-in phase report: %s\n' "$phase" >&2
        cat "$work/profiled.err" >&2
        exit 1
    }
done

printf 'func main() { val x = ; }\n' > "$work/malformed.hlo"
plain_status=0
"$compiler" emit-c "$work/malformed.hlo" > "$work/plain-bad.c" 2> "$work/plain-bad.err" ||
    plain_status=$?
profile_status=0
HELIO_PROFILE=1 "$compiler" emit-c "$work/malformed.hlo" \
    > "$work/profile-bad.c" 2> "$work/profile-bad.err" || profile_status=$?
[ "$plain_status" -ne 0 ]
[ "$plain_status" -eq "$profile_status" ]
cmp "$work/plain-bad.c" "$work/profile-bad.c"
cmp "$work/plain-bad.err" "$work/profile-bad.err"

printf 'ok - opt-in phase attribution preserves emitted C and diagnostics\n'
