#!/bin/sh
# Public process.env lookup: managed copies, empty values, invalid names,
# effect diagnostics, and separation from the compiler-internal host bridge.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/process-env.hlo" <<'HLO'
import io;
import process;

@uses process
func lookup(name: string) -> option[string] {
    process.env(name);
}

@uses process
func present_length(name: string) -> int {
    val length = match process.env(name) {
        some(value) { value.len; }
        none { -1; }
    };
    length;
}

@uses console, process
func main() {
    val present = process.arg_at(0);
    val empty = process.arg_at(1);
    val unset = process.arg_at(2);

    match process.env(present) {
        some(value) { io.println("present=<$value>/${value.len}"); }
        none { io.println("present=none"); }
    }
    match process.env(empty) {
        some(value) { io.println("empty=<$value>/${value.len}"); }
        none { io.println("empty=none"); }
    }
    match process.env(unset) {
        some(value) { io.println("unset=<$value>"); }
        none { io.println("unset=none"); }
    }
    match process.env("") {
        some(_) { io.println("empty-name=some"); }
        none { io.println("empty-name=none"); }
    }
    match process.env("BAD=NAME") {
        some(_) { io.println("equals=some"); }
        none { io.println("equals=none"); }
    }
    match process.env("BAD\0NAME") {
        some(_) { io.println("nul=some"); }
        none { io.println("nul=none"); }
    }
    match lookup(present) {
        some(value) { io.println("returned=<$value>"); }
        none { io.println("returned=none"); }
    }
    io.println("nested=${present_length(present)}");
}
HLO

"$compiler" emit-c "$work/process-env.hlo" > "$work/process-env.c"
grep -F 'h_process_env' "$work/process-env.c" > /dev/null
if grep -F 'h_host_getenv' "$work/process-env.c" > /dev/null; then
    printf 'public process.env lowered through the compiler-internal host bridge\n' >&2
    exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/process-env.c" -o "$work/process-env" -lm
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/process-env.c" > "$artifacts/process-env.raw"
fi

(
    unset HELIO_ENV_UNSET
    HELIO_ENV_PRESENT='literal value=two'
    HELIO_ENV_EMPTY=''
    export HELIO_ENV_PRESENT HELIO_ENV_EMPTY
    "$work/process-env" "HELIO_ENV_PRESENT" "HELIO_ENV_EMPTY" "HELIO_ENV_UNSET"
) > "$work/out"
cat > "$work/expected" <<'EXPECTED'
present=<literal value=two>/17
empty=<>/0
unset=none
empty-name=none
equals=none
nul=none
returned=<literal value=two>
nested=17
EXPECTED
cmp "$work/expected" "$work/out"

cat > "$work/runtime-copy.c" <<'C'
#include "helio_rt.h"

int main(void) {
    const char *key = "HELIO_ENV_COPY_TEST";
    const char *empty_key = "HELIO_ENV_COPY_EMPTY";
    if (setenv(key, "before", 1) != 0) return 1;
    if (setenv(empty_key, "", 1) != 0) return 2;
    HArena *arena = h_arena_init();
    HCheckedString copied = h_process_env_in(arena, h_string(key, strlen(key)));
    if (!copied.ok || copied.value.len != 6 ||
        memcmp(copied.value.data, "before", 6) != 0) return 3;
    const char *live = getenv(key);
    if (!live || copied.value.data == live) return 4;
    if (setenv(key, "after!", 1) != 0) return 5;
    if (memcmp(copied.value.data, "before", 6) != 0) return 6;
    if (unsetenv(key) != 0) return 7;
    if (memcmp(copied.value.data, "before", 6) != 0) return 8;
    HCheckedString empty = h_process_env_in(arena, h_string(empty_key, strlen(empty_key)));
    if (!empty.ok || empty.value.len != 0) return 9;
    HCheckedString persistent = h_process_env(h_string("HELIO_ENV_COPY_EMPTY", 20));
    if (!persistent.ok || persistent.value.len != 0) return 10;
    if (h_process_env(h_string("", 0)).ok) return 11;
    if (h_process_env(h_string("A=B", 3)).ok) return 12;
    if (h_process_env(h_string("A\0B", 3)).ok) return 13;
    h_arena_destroy(arena);
    return 0;
}
C
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/runtime-copy.c" -o "$work/runtime-copy" -lm
"$work/runtime-copy"

cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"
rejections=0
reject() {
    rejections=$((rejections + 1))
    file="$work/bad-$rejections.hlo"
    printf '%s\n' "$1" > "$file"
    status=0
    CC="$work/forbidden-cc" "$compiler" build "$file" -o "$work/bad" > "$work/bad.out" 2> "$work/bad.err" || status=$?
    [ "$status" -eq 1 ] && [ ! -s "$work/bad.out" ] && [ ! -e "$work/bad" ]
    grep -F "$2" "$work/bad.err" > /dev/null
    grep '\^' "$work/bad.err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/bad.err" > "$artifacts/process-env-rejection-$rejections.raw"
    fi
}
reject 'import process; func main() { process.env("X"); }' "call to 'process.env' uses undeclared effect 'process'; add '@uses process' to 'main'"
reject 'import process; @uses process func main() { process.env(); }' 'wrong argument count'
reject 'import process; @uses process func main() { process.env("X", "Y"); }' 'wrong argument count'
reject 'import process; @uses process func main() { process.env(1); }' 'type mismatch: expected string, got int'
reject 'import process; @uses process func main() { process.env(name: "X"); }' "unknown parameter 'name'"

printf 'PASS: process.env copies values, handles empty and invalid names, and requires the process effect\n'
