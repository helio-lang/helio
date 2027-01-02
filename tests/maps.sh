#!/bin/sh
# M2 typed map contract: supported keys, insertion order, hashing/collisions,
# copy-on-insert ownership, snapshots, arenas, move checks, diagnostics.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/maps.hlo" <<'HLO'
import map;
import io;

enum Color { red, green, blue }

struct Record {
    name: string,
    nums: [int; 2],
    note: option[string]
}

func build_map() -> map[string, Record] {
    var m: map[string, Record] = map.new();
    map.set(m, "alpha", Record {
        name: "A" + "1",
        nums: [1, 2],
        note: some("n" + "1")
    });
    map.set(m, "beta", Record {
        name: "B" + "2",
        nums: [3, 4],
        note: none()
    });
    m;
}

func copy_keys(m: map[string, Record]) -> owned[string] {
    map.keys(m);
}

func copy_values(m: map[string, Record]) -> owned[Record] {
    map.values(m);
}

func map_size[K, V](m: map[K, V]) -> int {
    map.len(m);
}

func make_arena_map(memory: arena) -> map[string, int] in memory {
    var m: map[string, int] = map.new(memory);
    map.set(m, "one", 1);
    m;
}

@uses console
func main() {
    var numbers: map[int, int] = map.new();
    io.println(map.set(numbers, 2, 20));
    io.println(map.set(numbers, 1, 10));
    io.println(map.set(numbers, 2, 22));
    io.println(map.len(numbers));
    io.println(numbers.len);
    io.println(map.contains(numbers, 1));
    io.println(map.contains(numbers, 9));
    match map.get(numbers, 2) { some(v) { io.println(v); } none { io.println(-1); } }
    match map.get(numbers, 9) { some(v) { io.println(v); } none { io.println(-1); } }
    for key in map.keys(numbers) { io.println(key); }
    for value in map.values(numbers) { io.println(value); }
    io.println(map.remove(numbers, 2));
    io.println(map.remove(numbers, 2));
    map.set(numbers, 2, 200);
    for key in map.keys(numbers) { io.println(key); }
    map.clear(numbers);
    io.println(map.len(numbers));
    map.set(numbers, 5, 50);
    for key in map.keys(numbers) { io.println(key); }

    var colors: map[Color, string] = map.new();
    map.set(colors, Color.blue, "B");
    map.set(colors, Color.red, "R");
    match map.get(colors, Color.blue) { some(v) { io.println(v); } none { io.println("-"); } }
    for key in map.keys(colors) {
        match key { Color.blue { io.println("blue"); } Color.red { io.println("red"); } Color.green { io.println("green"); } }
    }
    var flags: map[bool, string] = map.new();
    map.set(flags, false, "off");
    map.set(flags, true, "on");
    match map.get(flags, true) { some(v) { io.println(v); } none { io.println("-"); } }
    for key in map.keys(flags) {
        if key { io.println("T"); } else { io.println("F"); }
    }

    var texts: map[string, int] = map.new();
    map.set(texts, "", 0);
    map.set(texts, "a\0b", 1);
    map.set(texts, "a\0b", 2);
    match map.get(texts, "a\0b") { some(v) { io.println(v); } none { io.println(-1); } }
    match map.get(texts, "") { some(v) { io.println(v); } none { io.println(-1); } }
    io.println(map.keys(texts)[0].len);
    io.println(map.keys(texts)[1].len);
    arena scratch {
        val key = "temp" + "key";
        val value = "temp" + "value";
        map.set(texts, key, 7);
    }
    match map.get(texts, "tempkey") { some(v) { io.println(v); } none { io.println(-1); } }

    var records = build_map();
    val keys_before = map.keys(records);
    val values_before = map.values(records);
    io.println(keys_before[0]);
    io.println(keys_before[1]);
    io.println(values_before[0].name);
    io.println(values_before[0].nums[1]);
    match values_before[0].note { some(n) { io.println(n); } none { io.println("none"); } }
    io.println(values_before[1].name);
    match values_before[1].note { some(n) { io.println(n); } none { io.println("none"); } }
    map.set(records, "alpha", Record {
        name: "changed",
        nums: [9, 8],
        note: some("updated")
    });
    map.remove(records, "beta");
    map.clear(records);
    io.println(values_before[0].name);
    io.println(keys_before[0]);
    io.println(map.len(records));

    val copied_keys = copy_keys(build_map());
    val copied_values = copy_values(build_map());
    io.println(copied_keys[1]);
    io.println(copied_values[1].name);

    var sizes: map[int, int] = map.new();
    for i in 0..40 {
        map.set(sizes, (i * 17) % 40, i);
    }
    var total = 0;
    for value in map.values(sizes) { total += value; }
    io.println(total);
    io.println(map.len(sizes));
    for i in 0..40 {
        if !map.contains(sizes, i) { io.println("missing $i"); }
    }
    map.remove(sizes, 5);
    map.remove(sizes, 17);
    map.set(sizes, 5, 100);
    io.println(map.len(sizes));
    io.println(map.keys(sizes)[35]);
    io.println(map.keys(sizes)[38]);

    arena first {
        val held = make_arena_map(first);
        io.println(map.len(held));
        val held_keys = map.keys(held, first);
        io.println(held_keys[0]);
    }
    arena second {
        arena inner {
            var nested: map[string, string] = map.new(inner);
            map.set(nested, "k" + "1", "v" + "1");
            val saved = map.values(nested, second);
            io.println(saved[0]);
        }
    }

    var explicit: map[string, int] = map.new[string, int]();
    map.set(explicit, "x", 3);
    io.println(map_size(explicit));

    var generic_counts: map[bool, string] = map.new();
    map.set(generic_counts, true, "yes");
    io.println(map_size(generic_counts));

    for i in 0..2 {
        var loop_map: map[string, int] = map.new();
        map.set(loop_map, "k$i", i);
        val loop_keys = map.keys(loop_map);
        io.println(loop_keys[0]);
    }
}
HLO

"$compiler" emit-c "$work/maps.hlo" > "$work/maps.c"
grep -F 'h_map_new' "$work/maps.c" > /dev/null
grep -F 'h_map_set' "$work/maps.c" > /dev/null
grep -F 'h_map_get' "$work/maps.c" > /dev/null
grep -F 'h_map_snapshot_alloc' "$work/maps.c" > /dev/null
if grep -F 'h_host_' "$work/maps.c" > /dev/null; then
    printf 'map lowering used an internal host bridge\n' >&2
    exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/maps.c" -o "$work/maps" -lm
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/maps.c" > "$artifacts/maps.raw"
fi
"$work/maps" > "$work/out"
cat > "$work/expected" <<'EXPECTED'
true
true
false
2
2
true
false
22
-1
2
1
22
10
true
false
1
2
0
5
B
blue
red
on
F
T
2
0
0
3
7
alpha
beta
A1
2
n1
B2
none
A1
alpha
0
beta
B2
780
40
39
29
5
1
one
v1
1
1
k0
k1
EXPECTED
cmp "$work/expected" "$work/out"

cat > "$work/map-runtime.c" <<'C'
#include "helio_rt.h"

int main(void) {
    HArena *arena = h_arena_init();
    HView handle = h_map_new(arena, sizeof(int64_t), 1);
    char key_buffer[2] = {'k', 0};
    HString key = h_string(key_buffer, 1);
    HString equal_key = h_string("k", 1);
    int64_t value = 1;
    int64_t updated = 2;
    if (!h_map_set(handle, &key, &value)) return 1;
    HMap *map = (HMap *)handle.data;
    const char *stored_before = ((HString *)map->keys.data)[0].data;
    if (h_map_set(handle, &equal_key, &updated)) return 2;
    if (((HString *)map->keys.data)[0].data != stored_before) return 3;
    int64_t out = 0;
    if (!h_map_get(handle, &equal_key, &out) || out != 2) return 4;
    if (h_map_len(handle) != 1) return 5;
    if (!h_map_remove(handle, &key)) return 6;
    if (h_map_remove(handle, &key)) return 7;
    if (h_map_len(handle) != 0) return 8;
    HView numbers = h_map_new(arena, sizeof(int64_t), 0);
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_map_set(numbers, &number, &number)) return 9;
    }
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_map_contains(numbers, &number)) return 10;
        if (!h_map_get(numbers, &number, &out) || out != number) return 11;
    }
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_map_remove(numbers, &number)) return 12;
    }
    h_arena_destroy(arena);
    return 0;
}
C
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/map-runtime.c" -o "$work/map-runtime" -lm
"$work/map-runtime"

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
    [ "$status" -eq 1 ] && [ ! -s "$work/bad.out" ] && [ ! -e "$work/bad" ] || {
        printf 'rejection %s did not fail before cc\n' "$rejections" >&2
        cat "$work/bad.err" >&2
        exit 1
    }
    grep -F "$2" "$work/bad.err" > /dev/null || {
        printf 'rejection %s missing: %s\n' "$rejections" "$2" >&2
        cat "$work/bad.err" >&2
        exit 1
    }
    grep -E 'bad-[0-9]+\.hlo:[0-9]+:[0-9]+: error:' "$work/bad.err" > /dev/null
    grep '\^' "$work/bad.err" > /dev/null
    if [ -n "$artifacts" ]; then
        sed "s|$work/|<fixture>/|g" "$work/bad.err" > "$artifacts/maps-rejection-$rejections.raw"
    fi
}
reject 'func main() { map.new(); }' "unknown module 'map'"
reject 'import map; func main() { new(); }' "undefined function 'new'"
reject 'import map; func main() { map.missing(); }' "unknown export 'missing'"
reject 'import map; func main() { val m: map[float, int] = map.new(); }' 'map key type must be int, bool, string, or enum, got float'
reject 'import map; struct P { x: int } func main() { val m: map[P, int] = map.new(); }' 'map key type must be int, bool, string, or enum, got P'
reject 'import map; func main() { val m: map[[int; 2], int] = map.new(); }' 'map key type must be int, bool, string, or enum, got [int; 2]'
reject 'import map; func main() { val m: map[option[int], int] = map.new(); }' 'map key type must be int, bool, string, or enum, got option[int]'
reject 'import map; import array; func main() { val xs = array.alloc(1, 0); val m: map[owned[int], int] = map.new(); }' 'map key type must be int, bool, string, or enum, got owned[int]'
reject 'import map; import array; func main() { val xs = array.alloc(1, 0); val m: map[view[int], int] = map.new(); }' 'map key type must be int, bool, string, or enum, got view[int]'
reject 'import map; import buffer; func main() { val b = buffer.new(); val m: map[owned[buffer], int] = map.new(); }' 'map key type must be int, bool, string, or enum, got owned[buffer]'
reject 'import map; import arena; func main() { val owner = arena.new(); val m: map[arena_owner, int] = map.new(); }' 'map key type must be int, bool, string, or enum, got arena_owner'
reject 'import map; import io; func main() { val m: map[io.Stream, int] = map.new(); }' 'map key type must be int, bool, string, or enum, got Stream'
reject 'import map; func main() { val m: map[int, void] = map.new(); }' 'map value type must be a non-scoped value type, got void'
reject 'import map; import io; func main() { val m: map[int, io.Stream] = map.new(); }' 'map value type must be a non-scoped value type, got Stream'
reject 'import map; import array; func main() { val xs = array.alloc(1, 0); val m: map[int, owned[int]] = map.new(); }' 'map value type must be a non-scoped value type, got owned[int]'
reject 'import map; import array; func main() { val xs = array.alloc(1, 0); val m: map[int, view[int]] = map.new(); }' 'map value type must be a non-scoped value type, got view[int]'
reject 'import map; import arena; func main() { val owner = arena.new(); val m: map[int, arena_owner] = map.new(); }' 'map value type must be a non-scoped value type, got arena_owner'
reject 'import map; func main() { map.new(); }' 'map.new requires an expected map type or explicit type arguments'
reject 'import map; func main() { val m: map[int, int] = map.new[string](); }' 'map.new expects two type arguments'
reject 'import map; func main() { val m: map[int, int] = map.new(1); }' 'map.new requires an arena argument'
reject 'import map; func main() { val m: map[int, int] = map.new(); map.get(m); }' 'map lookup or removal expects a map and key'
reject 'import map; func main() { val m: map[int, int] = map.new(); map.get(m, 1.5); }' 'type mismatch: expected int, got float'
reject 'import map; func main() { val m: map[int, int] = map.new(); val x = map.get(m, true); }' 'type mismatch: expected int, got bool'
reject 'import map; func main() { val m: map[int, int] = map.new(); map.set(m, 1, 2); }' 'map mutation requires a var binding'
reject 'import map; func main() { val m: map[int, int] = map.new(); map.remove(m, 1); }' 'map mutation requires a var binding'
reject 'import map; func main() { val m: map[int, int] = map.new(); map.clear(m); }' 'map mutation requires a var binding'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.set(m, 1); }' 'map.set expects a map, key, and value'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.set(m, 1, true); }' 'type mismatch: expected int, got bool'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.set(m, key: 1, value: 2); }' 'map.set accepts only positional arguments'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.clear(m, 1); }' 'map.clear expects one positional argument'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.keys(m, 1); }' 'map snapshot requires an arena argument'
reject 'import map; func main() { var m: map[int, int] = map.new(); m[0]; }' 'indexing is not supported on maps; use map.get'
reject 'import map; import array; func main() { val m: map[int, int] = map.new(); array.slice(m); }' 'array.slice(source) requires an owned array or view'
reject 'import map; import array; func main() { var m: map[int, int] = map.new(); array.push(m, 1); }' 'expected an owned typed array'
reject 'import map; import io; @uses console func main() { var m: map[int, int] = map.new(); for x in m { io.println(x); } }' 'for iteration requires a fixed array, owned array, or view'
reject 'import map; func take(m: map[int, int]) -> int { map.len(m); } func main() { val m: map[int, int] = map.new(); take(m); map.len(m); }' 'use of moved owned handle'
reject 'import map; func main() { var m: map[int, int] = map.new(); arena inner { val p: map[int, int] = map.new(inner); m = p; } }' 'scoped value would escape its arena'
reject 'import map; func main() { var m: map[int, int] = map.new(); map.set(m, 1, map.get(m, 1)); }' 'type mismatch: expected int, got option[int]'
reject 'import map; func move(m: map[int, int]) -> int { map.len(m); } func main() { var m: map[int, int] = map.new(); map.set(m, 1, move(m)); }' 'map moved during operation'

printf 'PASS: typed maps enforce key/value rules, insertion order, ownership, snapshots, and diagnostics\n'
