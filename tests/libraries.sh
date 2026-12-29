#!/bin/sh
# Qualified API migration, removed aliases, and unchanged receiver syntax.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
"$compiler" emit-c "$root/doc/examples/memory/qualified-libraries.hlo" > "$work/libraries.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/libraries.c" -o "$work/libraries" -lm
"$work/libraries" > "$work/out"
printf 'Value: 7\n42\n' > "$work/expected"
cmp "$work/expected" "$work/out"
if [ -n "$artifacts" ]; then cp "$work/libraries.c" "$artifacts/qualified-libraries.raw"; fi
cat > "$work/receivers.hlo" <<'HLO'
import io;
func read(text: string) -> int {
    match text.parse_int() { some(n) { n; } none { -1; } };
}
func main() {
    io.println(read("42"));
    match "3". /* receiver spacing */ parse_int() { some(n) { io.println(n); } none {} }
    val text = "2.5";
    match text.parse_float { some(n) { io.println(n); } none {} }
}
HLO
"$compiler" run "$work/receivers.hlo" > "$work/out"
printf '42\n3\n2.5\n' > "$work/expected"
cmp "$work/expected" "$work/out"
cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"
reject() {
    printf '%s\n' "$1" > "$work/bad.hlo"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$work/bad.hlo" -o "$work/bad" > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/bad" ]
    grep -F "$2" "$work/err" > /dev/null
    grep -E 'bad.hlo:[0-9]+:[0-9]+: error:' "$work/err" > /dev/null
    grep '\^' "$work/err" > /dev/null
}
for name in print println eprint eprintln read_line read_file write_file file_open_read file_open_write file_open_append file_read_line file_write file_close arg_count arg_at exit_code arena_new arena_destroy relocate alloc slice array_push array_pop array_capacity buffer_new buffer_with_capacity buffer_len buffer_capacity buffer_clear buffer_pop buffer_push buffer_append buffer_string text_byte text_slice parse_int parse_float int float to_int to_float sqrt floor ceil round sin cos pow fabs abs_int min_int max_int clamp_int gcd lcm isqrt clamp_float; do
    reject "func main() { $name(); }" "undefined function '$name'"
    reject "import arena; import array; import buffer; import text; import io; import process; import math; func main() { $name(); }" "undefined function '$name'"
done
for module in arena array buffer text math; do
    case "$module" in
        arena) name=arena_new ;; array) name=alloc ;; buffer) name=buffer_new ;;
        text) name=parse_int ;; math) name=to_int ;;
    esac
    reject "func main() { $module.$name(); }" "unknown module '$module'"
    reject "import $module; func main() { $module.missing(); }" "unknown export 'missing'"
done
reject 'import math; func main() { val value = PI; }' "undefined binding 'PI'"
reject 'import math; func main() { val value = E; }' "undefined binding 'E'"
reject 'import math; func main() { math.to_int(1); }' 'type mismatch: expected float, got int'
reject 'import math; func main() { math.to_float(1.0); }' 'type mismatch: expected int, got float'
reject 'import text; func main() { text.parse_int(); }' 'wrong argument count'
reject 'import arena; func main() { val owner = arena.arena_new(); arena.arena_destroy(owner); arena.arena_destroy(owner); }' 'use of moved arena owner'
if [ "${HELIO_BOOTSTRAP_SEED:-0}" != 1 ]; then
    cat > "$work/helper.hlo" <<'HLO'
import math;
import text;
pub func converted() -> int {
    match text.parse_float("4.9") {
        some(value) { math.to_int(value); }
        none { 0; }
    };
}
HLO
    cat > "$work/main.hlo" <<'HLO'
import "./helper.hlo";
import io;
import math;
func main() { io.println(math.to_float(helper.converted())); }
HLO
    "$compiler" run "$work/main.hlo" > "$work/out"
    printf '4\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    reject 'import "./helper.hlo"; func main() { text.parse_int("1"); }' "unknown module 'text'"
    reject 'import "./helper.hlo"; func main() { math.to_int(1.0); }' "unknown module 'math'"
    reject 'import "./helper.hlo"; func main() { val pi = math.PI; }' "unknown module 'math'"
fi
printf 'PASS: qualified libraries, removed global aliases, conversions, parsing receivers\n'
