#!/bin/sh
# Check qualified process calls and reject removed global aliases.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cat > "$work/process.hlo" <<'HLO'
import text;
import io;
import process;
func argument(index: int) -> string { process.arg_at(index); }
func main() {
    if process.arg_count() > 0 {
        val mode = process.arg_at(0);
        if mode == "exit" {
            match text.parse_int(process.arg_at(1)) {
                some(code) { process.exit_code(code); }
                none { process.exit_code(99); }
            }
            io.println("unreachable");
            return;
        }
        if mode == "negative" { io.println(process.arg_at(-1)); return; }
        if mode == "past-end" { io.println(process.arg_at(process.arg_count())); return; }
    }
    io.println(process.arg_count());
    for i in 0..process.arg_count() { io.println("[${argument(i)}]"); }
}
HLO
for spelling in process; do
    "$compiler" emit-c "$work/$spelling.hlo" > "$work/$spelling.c"
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/$spelling.c" -o "$work/$spelling" -lm
    "$work/$spelling" > "$work/out" 2> "$work/err"
    printf '0\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    [ ! -s "$work/err" ]
    "$work/$spelling" '' 'two words' '-flag' last > "$work/out" 2> "$work/err"
    printf '4\n[]\n[two words]\n[-flag]\n[last]\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    [ ! -s "$work/err" ]
    for pair in 0:0 7:7 256:0 257:1 -1:255 -257:255; do
        status=0
        "$work/$spelling" exit "${pair%:*}" > "$work/out" 2> "$work/err" || status=$?
        [ "$status" -eq "${pair#*:}" ] && [ ! -s "$work/out" ] && [ ! -s "$work/err" ]
    done
    for mode in negative past-end; do
        status=0
        "$work/$spelling" "$mode" > "$work/out" 2> "$work/err" || status=$?
        [ "$status" -eq 1 ] && [ ! -s "$work/out" ]
        printf 'argument index out of bounds\n' > "$work/expected"
        cmp "$work/expected" "$work/err"
    done
    "$compiler" run "$work/$spelling.hlo" > "$work/out" 2> "$work/err"
    printf '0\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    [ ! -s "$work/err" ]
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/$spelling.c" > "$artifacts/process-$spelling.raw"
    fi
done
cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"
rejections=0
reject() {
    rejections=$((rejections + 1))
    printf '%s\n' "$1" > "$work/bad.hlo"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$work/bad.hlo" -o "$work/bad" > "$work/out" 2> "$work/err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/bad" ]
    grep -F "$2" "$work/err" > /dev/null
    grep '\^' "$work/err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/process-rejection-$rejections.raw"
    fi
}
reject 'func main() { process.arg_count(); }' "unknown module 'process'"
reject 'func main() { arg_count(); }' "undefined function 'arg_count'"
reject 'import process; func main() { arg_count(); }' "undefined function 'arg_count'"
reject 'import process; import process; func main() {}' 'duplicate import'
reject 'import process; func main() { process.println(1); }' "unknown export 'println'"
reject 'import process; func main() { process.arg_count(1); }' 'wrong argument count'
reject 'import process; func main() { process.arg_at(); }' 'wrong argument count'
reject 'import process; func main() { process.exit_code(); }' 'wrong argument count'
reject 'import process; func main() { process.arg_at(1.0); }' 'type mismatch: expected int, got float'
reject 'import process; func main() { process.exit_code(true); }' 'type mismatch: expected int, got bool'
reject 'import process; func main() { process.arg_at(index: 0); }' "unknown parameter 'index'"
reject 'import process; func main() -> int { process.exit_code(0); }' 'type mismatch: expected int, got void'
if [ "${HELIO_BOOTSTRAP_SEED:-0}" != 1 ]; then
    mkdir "$work/local"
    printf 'pub func value() -> int { 7; }\n' > "$work/local/process.hlo"
    reject 'import "./local/process.hlo"; func main() { process.arg_count(); }' "unknown export 'arg_count'"
    reject 'import process; import "./local/process.hlo"; func main() {}' "ambiguous module name 'process'"
    reject 'import "./local/process.hlo"; import process; func main() {}' "ambiguous module name 'process'"
fi
printf 'PASS: qualified process, removed aliases, arguments, exit status, diagnostics\n'
