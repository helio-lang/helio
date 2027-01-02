#!/bin/sh
# M3 typed set contract: supported keys, insertion order, hashing/collisions,
# copy-on-insert ownership, independent snapshots, arenas, move checks,
# diagnostics, and reuse of the M2 HMap storage model.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/sets.hlo" <<'HLO'
import set;
import io;

enum Color { red, green, blue }

func build_set() -> set[string] {
    var s: set[string] = set.new();
    set.add(s, "alpha" + "1");
    set.add(s, "beta" + "2");
    s;
}

func set_size[K](s: set[K]) -> int {
    set.len(s);
}

func make_arena_set(memory: arena) -> set[string] in memory {
    var s: set[string] = set.new(memory);
    set.add(s, "one");
    s;
}

@uses console
func main() {
    var numbers: set[int] = set.new();
    io.println(set.add(numbers, 2));
    io.println(set.add(numbers, 1));
    io.println(set.add(numbers, 2));
    io.println(set.len(numbers));
    io.println(numbers.len);
    io.println(set.contains(numbers, 1));
    io.println(set.contains(numbers, 9));
    val number_items = set.items(numbers);
    for item in number_items { io.println(item); }
    io.println(set.remove(numbers, 2));
    io.println(set.remove(numbers, 2));
    set.add(numbers, 2);
    for item in set.items(numbers) { io.println(item); }
    set.clear(numbers);
    io.println(set.len(numbers));
    set.add(numbers, 5);
    for item in set.items(numbers) { io.println(item); }

    var colors: set[Color] = set.new();
    set.add(colors, Color.blue);
    set.add(colors, Color.red);
    set.add(colors, Color.blue);
    for item in set.items(colors) {
        match item { Color.blue { io.println("blue"); } Color.red { io.println("red"); } Color.green { io.println("green"); } }
    }
    var flags: set[bool] = set.new();
    set.add(flags, false);
    set.add(flags, true);
    set.add(flags, false);
    for item in set.items(flags) {
        if item { io.println("T"); } else { io.println("F"); }
    }

    var texts: set[string] = set.new();
    set.add(texts, "");
    set.add(texts, "a\0b");
    set.add(texts, "a\0b");
    io.println(set.contains(texts, "a\0b"));
    io.println(set.contains(texts, ""));
    val text_items = set.items(texts);
    io.println(text_items[0].len);
    io.println(text_items[1].len);
    arena scratch {
        val key = "temp" + "key";
        set.add(texts, key);
    }
    io.println(set.contains(texts, "tempkey"));
    io.println(set.remove(texts, "tempkey"));

    var records = build_set();
    val items_before = set.items(records);
    val values_before = set.values(records);
    val array_before = set.to_array(records);
    io.println(items_before[0]);
    io.println(items_before[1]);
    io.println(values_before[1]);
    io.println(array_before[0]);
    set.add(records, "gamma" + "3");
    set.remove(records, "beta2");
    set.clear(records);
    io.println(items_before[0]);
    io.println(items_before[1]);
    io.println(set.len(records));

    val copied = build_set();
    io.println(set.items(copied)[1]);

    var sizes: set[int] = set.new();
    for i in 0..40 {
        set.add(sizes, (i * 17) % 40);
    }
    io.println(set.len(sizes));
    for i in 0..40 {
        if !set.contains(sizes, i) { io.println("missing $i"); }
    }
    val size_items = set.items(sizes);
    io.println(size_items[0]);
    io.println(size_items[7]);
    io.println(size_items[39]);
    set.remove(sizes, 5);
    set.remove(sizes, 17);
    set.add(sizes, 5);
    io.println(set.len(sizes));
    io.println(set.items(sizes)[35]);
    io.println(set.items(sizes)[38]);

    arena first {
        val held = make_arena_set(first);
        io.println(set.len(held));
        val held_items = set.items(held, first);
        io.println(held_items[0]);
    }
    arena second {
        arena inner {
            var nested: set[string] = set.new(inner);
            set.add(nested, "k" + "1");
            val saved = set.items(nested, second);
            io.println(saved[0]);
        }
    }

    var explicit: set[string] = set.new[string]();
    set.add(explicit, "x");
    io.println(set_size(explicit));

    var generic_numbers: set[int] = set.new();
    set.add(generic_numbers, 7);
    io.println(set_size(generic_numbers));

    for i in 0..2 {
        var loop_set: set[string] = set.new();
        set.add(loop_set, "k$i");
        val loop_items = set.items(loop_set);
        io.println(loop_items[0]);
    }
}
HLO

"$compiler" emit-c "$work/sets.hlo" > "$work/sets.c"
grep -F 'h_map_new' "$work/sets.c" > /dev/null
grep -F 'h_map_set' "$work/sets.c" > /dev/null
grep -F 'h_map_contains' "$work/sets.c" > /dev/null
grep -F 'h_map_snapshot_alloc' "$work/sets.c" > /dev/null
if grep -F 'h_host_' "$work/sets.c" > /dev/null; then
    printf 'set lowering used an internal host bridge\n' >&2
    exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/sets.c" -o "$work/sets" -lm
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/sets.c" > "$artifacts/sets.raw"
fi
"$work/sets" > "$work/out"
cat > "$work/expected" <<'EXPECTED'
true
true
false
2
2
true
false
2
1
true
false
1
2
0
5
blue
red
F
T
true
true
0
3
true
true
alpha1
beta2
beta2
alpha1
alpha1
beta2
0
beta2
40
0
39
23
39
29
5
1
one
k1
1
1
k0
k1
EXPECTED
cmp "$work/expected" "$work/out"

cat > "$work/set-runtime.c" <<'C'
#include "helio_rt.h"

int main(void) {
    HArena *arena = h_arena_init();
    HView set = h_set_new(arena, 1);
    char key_buffer[2] = {'k', 0};
    HString key = h_string(key_buffer, 1);
    HString equal_key = h_string("k", 1);
    if (!h_set_add(set, &key)) return 1;
    HMap *map = (HMap *)set.data;
    const char *stored_before = ((HString *)map->keys.data)[0].data;
    if (h_set_add(set, &equal_key)) return 2;
    if (((HString *)map->keys.data)[0].data != stored_before) return 3;
    if (!h_set_contains(set, &equal_key) || h_set_len(set) != 1) return 4;
    if (!h_set_remove(set, &key)) return 5;
    if (h_set_remove(set, &key)) return 6;
    if (h_set_len(set) != 0) return 7;
    HView numbers = h_set_new(arena, 0);
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_set_add(numbers, &number)) return 8;
    }
    if (h_set_len(numbers) != 200) return 9;
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_set_contains(numbers, &number)) return 10;
    }
    for (int64_t i = 0; i < 200; i++) {
        int64_t number = i * 37;
        if (!h_set_remove(numbers, &number)) return 11;
    }
    if (h_set_len(numbers) != 0) return 12;
    h_set_clear(numbers);
    h_arena_destroy(arena);
    return 0;
}
C
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
    "$work/set-runtime.c" -o "$work/set-runtime" -lm
"$work/set-runtime"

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
        sed "s|$work/|<fixture>/|g" "$work/bad.err" > "$artifacts/sets-rejection-$rejections.raw"
    fi
}
reject 'func main() { set.new(); }' "unknown module 'set'"
reject 'import set; func main() { new(); }' "undefined function 'new'"
reject 'import set; func main() { set.missing(); }' "unknown export 'missing'"
reject 'import set; func main() { val s: set[float] = set.new(); }' 'map key type must be int, bool, string, or enum, got float'
reject 'import set; struct P { x: int } func main() { val s: set[P] = set.new(); }' 'map key type must be int, bool, string, or enum, got P'
reject 'import set; func main() { val s: set[[int; 2]] = set.new(); }' 'map key type must be int, bool, string, or enum, got [int; 2]'
reject 'import set; func main() { val s: set[option[int]] = set.new(); }' 'map key type must be int, bool, string, or enum, got option[int]'
reject 'import set; import array; func main() { val xs = array.alloc(1, 0); val s: set[owned[int]] = set.new(); }' 'map key type must be int, bool, string, or enum, got owned[int]'
reject 'import set; import array; func main() { val xs = array.alloc(1, 0); val s: set[view[int]] = set.new(); }' 'map key type must be int, bool, string, or enum, got view[int]'
reject 'import set; import buffer; func main() { val b = buffer.new(); val s: set[owned[buffer]] = set.new(); }' 'map key type must be int, bool, string, or enum, got owned[buffer]'
reject 'import set; import arena; func main() { val owner = arena.new(); val s: set[arena_owner] = set.new(); }' 'map key type must be int, bool, string, or enum, got arena_owner'
reject 'import set; import io; func main() { val s: set[io.Stream] = set.new(); }' 'map key type must be int, bool, string, or enum, got Stream'
reject 'import set; func main() { val s: set[map[int, int]] = set.new(); }' "map key type must be int, bool, string, or enum, got map[int, int]"
reject 'import set; func main() { set.new(); }' 'set.new requires an expected set type or explicit type arguments'
reject 'import set; func main() { val s: set[int] = set.new[int, string](); }' 'set.new expects one type argument'
reject 'import set; func main() { val s: set[int] = set.new(1); }' 'set.new requires an arena argument'
reject 'import set; func main() { val s: set[int] = set.new(); set.add(s); }' 'set.add expects a set and key'
reject 'import set; func main() { val s: set[int] = set.new(); set.contains(s); }' 'set lookup or removal expects a set and key'
reject 'import set; func main() { val s: set[int] = set.new(); set.get(s, 1); }' "unknown export 'get'"
reject 'import set; func main() { var s: set[int] = set.new(); set.add(s, 1.5); }' 'type mismatch: expected int, got float'
reject 'import set; func main() { val s: set[int] = set.new(); val x = set.contains(s, true); }' 'type mismatch: expected int, got bool'
reject 'import set; func main() { val s: set[int] = set.new(); set.add(s, 1); }' 'set mutation requires a var binding'
reject 'import set; func main() { val s: set[int] = set.new(); set.remove(s, 1); }' 'set mutation requires a var binding'
reject 'import set; func main() { val s: set[int] = set.new(); set.clear(s); }' 'set mutation requires a var binding'
reject 'import set; func main() { var s: set[int] = set.new(); set.add(s); }' 'set.add expects a set and key'
reject 'import set; func main() { var s: set[int] = set.new(); set.add(s, 1, 2); }' 'set.add expects a set and key'
reject 'import set; func main() { var s: set[int] = set.new(); set.add(s, key: 1); }' 'set.add accepts only positional arguments'
reject 'import set; func main() { var s: set[int] = set.new(); set.clear(s, 1); }' 'set.clear expects one positional argument'
reject 'import set; func main() { var s: set[int] = set.new(); set.items(s, 1); }' 'set snapshot requires an arena argument'
reject 'import set; func main() { var s: set[int] = set.new(); s[0]; }' 'indexing is not supported on sets; use set.contains'
reject 'import set; import array; func main() { val s: set[int] = set.new(); array.slice(s); }' 'array.slice(source) requires an owned array or view'
reject 'import set; import array; func main() { var s: set[int] = set.new(); array.push(s, 1); }' 'expected an owned typed array'
reject 'import set; import io; @uses console func main() { var s: set[int] = set.new(); for x in s { io.println(x); } }' 'for iteration requires a fixed array, owned array, or view'
reject 'import set; func take(s: set[int]) -> int { set.len(s); } func main() { val s: set[int] = set.new(); take(s); set.len(s); }' 'use of moved owned handle'
reject 'import set; func main() { var s: set[int] = set.new(); arena inner { val p: set[int] = set.new(inner); s = p; } }' 'scoped value would escape its arena'
reject 'import set; func move(s: set[int]) -> int { set.len(s); } func main() { var s: set[int] = set.new(); set.add(s, move(s)); }' 'set moved during operation'
reject 'import set; import map; func main() { var s: set[int] = set.new(); map.len(s); }' 'expected a map, got set[int]'
reject 'import set; import map; func main() { var m: map[int, int] = map.new(); set.len(m); }' 'expected a set, got map[int, int]'

printf 'PASS: typed sets enforce key rules, insertion order, ownership, snapshots, and diagnostics\n'
