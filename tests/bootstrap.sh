#!/bin/sh
set -eu
export LC_ALL=C

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-bootstrap.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

cd "$root"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iruntime \
    -DHELIO_RUNTIME_SHARED "-DHELIO_ROOT=\"$root\"" \
    stage0/common.c stage0/semantics.c stage0/check.c stage0/lsp.c stage0/seed_parser.c \
    stage0/checker.c stage0/codegen.c stage0/driver.c \
    -o "$work/helio_stage0" -lm

bundle="$work/compiler.hlo"
sed -n '/^import /p' compiler/*.hlo | sort -u > "$bundle"
sed '/^import /d' compiler/*.hlo >> "$bundle"

"$work/helio_stage0" build "$bundle" -o "$work/helio_stage1" --bootstrap-compiler
echo 'Built Stage 1 with Stage 0'
"$work/helio_stage1" build "$bundle" -o "$work/helio_stage2" --bootstrap-compiler
echo 'Built Stage 2 with Stage 1'

for stage in 0 1 2; do
    "$work/helio_stage$stage" emit-c "$bundle" --bootstrap-compiler > "$work/compiler.$stage.c"
    mkdir "$work/corpus.$stage"
    HELIO_BOOTSTRAP_SEED=1 sh tests/suite.sh "$work/helio_stage$stage" "$work/corpus.$stage" > "$work/suite.$stage"
    printf 'Stage %s ' "$stage"
    tail -n 1 "$work/suite.$stage"
done

cmp "$work/compiler.0.c" "$work/compiler.1.c"
cmp "$work/compiler.1.c" "$work/compiler.2.c"
cmp "$work/suite.0" "$work/suite.1"
cmp "$work/suite.1" "$work/suite.2"
diff -r "$work/corpus.0" "$work/corpus.1"
diff -r "$work/corpus.1" "$work/corpus.2"
for stage in 1 2; do
    "$work/helio_stage$stage" emit-c doc/examples/io/path_parts.hlo > "$work/path.$stage.c"
    "$work/helio_stage$stage" run doc/examples/io/path_parts.hlo > "$work/path.$stage.stdout"
done
cmp "$work/path.1.c" "$work/path.2.c"
cmp "$work/path.1.stdout" "$work/path.2.stdout"
printf 'reports/2026/summary.txt\nreports/2026\nsummary.txt\nsummary\n.txt\nfalse\n' > "$work/path.expected"
cmp "$work/path.expected" "$work/path.1.stdout"
cat > "$work/qualified-math.hlo" <<'PROGRAM'
import io;
import math;
func main() { io.println(math.sqrt(81.0)); io.println(math.gcd(42, 18)); io.println(math.PI > 3.0); }
PROGRAM
for stage in 1 2; do
    "$work/helio_stage$stage" emit-c "$work/qualified-math.hlo" > "$work/math.$stage.c"
    "$work/helio_stage$stage" run "$work/qualified-math.hlo" > "$work/math.$stage.stdout"
done
cmp "$work/math.1.c" "$work/math.2.c"
cmp "$work/math.1.stdout" "$work/math.2.stdout"
printf '9\n6\ntrue\n' > "$work/math.expected"
cmp "$work/math.expected" "$work/math.1.stdout"
echo 'PASS: compiler C, fixture C, diagnostics and native behavior agree across Stages 0–2'
echo 'PASS: qualified path and math imports agree across hosted Stages 1–2'
echo 'Hosted C retained: narrow runtime model-context marshalling, request-error guard, codegen output stream, and OS/process/stdio/time bindings only'
