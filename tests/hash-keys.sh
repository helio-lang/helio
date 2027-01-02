#!/bin/sh
# M1 map-key hashing contract: supported key types, equality/hash consistency,
# deterministic values, non-retention, and compile-time rejection.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/hash-keys.hlo" <<'HLO'
import hash;
import io;

enum Mode { read, write }

func key_hash[T](value: T) -> int {
    hash.key(value);
}

@uses console
func next_key() -> int {
    io.println("key once");
    42;
}

@uses console
func main() {
    io.println(hash.key(0));
    io.println(hash.key(42));
    io.println(hash.key(-1));
    io.println(hash.key(int.min_value));
    io.println(hash.key(true));
    io.println(hash.key(false));
    io.println(hash.key(""));
    io.println(hash.key("a"));
    io.println(hash.key("hello"));
    io.println(hash.key("a\0b"));
    io.println(hash.key(Mode.read));
    io.println(hash.key(Mode.write));
    io.println(hash.key(42) == hash.key(21 + 21));
    io.println(hash.key("hello") == hash.key("hel" + "lo"));
    io.println(hash.key("a\0b") == hash.key("a\0b"));
    io.println(hash.key(Mode.write) == key_hash(Mode.write));
    io.println(key_hash("hello") == hash.key("hello"));
    io.println(key_hash(true) == hash.key(true));
    val text = "hello";
    val hashed = hash.key(text);
    io.println(text == "hello");
    io.println(hashed == hash.key("hel" + "lo"));
    var saved = 0;
    arena scratch {
        val temporary = "tem" + "p";
        saved = hash.key(temporary);
    }
    io.println(saved == hash.key("temp"));
    io.println(hash.key(next_key()));
}
HLO

"$compiler" emit-c "$work/hash-keys.hlo" > "$work/hash-keys.c"
grep -F 'h_hash_key_string' "$work/hash-keys.c" > /dev/null
grep -F 'h_hash_key_int' "$work/hash-keys.c" > /dev/null
if grep -F 'h_host_getenv' "$work/hash-keys.c" > /dev/null; then
    printf 'hash.key lowered through an internal host bridge\n' >&2
    exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/hash-keys.c" -o "$work/hash-keys" -lm
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/hash-keys.c" > "$artifacts/hash-keys.raw"
fi

cat > "$work/hash-bits.c" <<'C'
#include "helio_rt.h"

int main(void) {
    const uint64_t bits[] = {
        UINT64_C(0),
        (uint64_t)INT64_MAX,
        (uint64_t)INT64_MAX + UINT64_C(1),
        UINT64_MAX,
        UINT64_C(0x8000000000000001),
        UINT64_C(0xfffffffffffffffe)
    };
    const int64_t expected[] = {
        0,
        INT64_MAX,
        INT64_MIN,
        -1,
        INT64_MIN + 1,
        -2
    };
    for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++) {
        if (h_hash_key_from_bits(bits[i]) != expected[i]) return 1;
    }
    return 0;
}
C
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/hash-bits.c" -o "$work/hash-bits" -lm
"$work/hash-bits"

"$work/hash-keys" > "$work/out"
cat > "$work/expected" <<'EXPECTED'
-2152535657050944081
-4767286540954276203
-1956407806741107680
5196802822362493915
-7995527694508729151
-2152535657050944081
-4359066618775142608
6857225946766476583
-871183994072931072
6406621618667805217
-2152535657050944081
-7995527694508729151
true
true
true
true
true
true
true
true
true
key once
-4767286540954276203
EXPECTED
cmp "$work/expected" "$work/out"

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
    grep -E 'bad-[0-9]+\.hlo:[0-9]+:[0-9]+: error:' "$work/bad.err" > /dev/null
    grep '\^' "$work/bad.err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/bad.err" > "$artifacts/hash-key-rejection-$rejections.raw"
    fi
}
reject 'import hash; func main() { hash.key(); }' 'hash.key expects one positional argument'
reject 'import hash; func main() { hash.key(1, 2); }' 'hash.key expects one positional argument'
reject 'import hash; func main() { hash.key(value: 1); }' 'hash.key expects one positional argument'
reject 'import hash; func main() { hash.key(1.5); }' 'map key type must be int, bool, string, or enum, got float'
reject 'import hash; struct Point { x: int } func main() { hash.key(Point { x: 1 }); }' 'map key type must be int, bool, string, or enum, got Point'
reject 'import hash; func main() { hash.key([1, 2]); }' 'map key type must be int, bool, string, or enum, got [int; 2]'
reject 'import hash; func main() { val value: option[int] = some(1); hash.key(value); }' 'map key type must be int, bool, string, or enum, got option[int]'
reject 'import array; import hash; func main() { val xs = array.alloc(1, 0); hash.key(xs); }' 'map key type must be int, bool, string, or enum, got owned[int]'
reject 'import array; import hash; func main() { val xs = array.alloc(1, 0); hash.key(array.slice(xs)); }' 'map key type must be int, bool, string, or enum, got view[int]'
reject 'import buffer; import hash; func main() { val bytes = buffer.new(); hash.key(bytes); }' 'map key type must be int, bool, string, or enum, got owned[buffer]'
reject 'import arena; import hash; func main() { val owner = arena.new(); hash.key(owner); }' 'map key type must be int, bool, string, or enum, got arena_owner'
reject 'import hash; func h[T](value: T) -> int { hash.key(value); } func main() { h(1.5); }' 'map key type must be int, bool, string, or enum, got float'
reject 'import hash; func h[T](value: T) -> int { hash.key(value); } func main() { h([1, 2]); }' 'map key type must be int, bool, string, or enum, got [int; 2]'
reject 'func main() { hash.key(1); }' "unknown module 'hash'"
reject 'import hash; func main() { key(1); }' "undefined function 'key'"

printf 'PASS: hash.key enforces key types, equality consistency, deterministic hashing, and non-retention\n'
