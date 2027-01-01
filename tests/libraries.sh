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
@uses console
func label() -> string {
    io.println("receiver once");
    "Q";
}
@uses console
func main() {
    io.println(read("42"));
    match "3". /* receiver spacing */ parse_int() { some(n) { io.println(n); } none {} }
    val text = "2.5";
    match text.parse_float { some(n) { io.println(n); } none {} }
    match "AB".byte(1) { some(value) { io.println(value); } none {} }
    match "Hello".slice(1, 4) { some(part) { io.println(part); } none {} }
    match text.byte(0) { some(value) { io.println(value); } none {} }
    match text.slice(0, 3) { some(part) { io.println(part); } none {} }
    match label().byte(0) { some(value) { io.println(value); } none {} }
}
HLO
"$compiler" run "$work/receivers.hlo" > "$work/out"
printf '42\n3\n2.5\n66\nell\n50\n2.5\nreceiver once\n81\n' > "$work/expected"
cmp "$work/expected" "$work/out"
cat > "$work/qualified-receivers.hlo" <<'HLO'
import array;
import io;
import text;
@uses console
func array_receiver() {
    val array = "ABC";
    match array.slice(0, 2) { some(part) { io.println(part); } none {} }
}
@uses console
func main() {
    match text.byte("AB", 0) { some(value) { io.println(value); } none {} }
    match text.slice("Hello", 1, 4) { some(part) { io.println(part); } none {} }
    val text = "42";
    match text.parse_int() { some(value) { io.println(value); } none {} }
    match text.parse_int("7") { some(value) { io.println(value); } none {} }
    match text.byte(0) { some(value) { io.println(value); } none {} }
    match text.slice(0, 2) { some(part) { io.println(part); } none {} }
    array_receiver();
    var values = array.alloc(2, 1);
    val view = array.slice(values, 0, 1);
    io.println(view[0]);
}
HLO
"$compiler" run "$work/qualified-receivers.hlo" > "$work/out"
printf '65\nell\n42\n7\n52\n42\nAB\n1\n' > "$work/expected"
cmp "$work/expected" "$work/out"
cat > "$work/array-named-receiver.hlo" <<'HLO'
import io;
@uses console
func main() {
    val array = "ABC";
    match array.slice(0, 2) { some(s) { io.println(s); } none {} }
}
HLO
"$compiler" run "$work/array-named-receiver.hlo" > "$work/out"
printf 'AB\n' > "$work/expected"
cmp "$work/expected" "$work/out"
cat > "$work/zero-argument-receivers.hlo" <<'HLO'
import array;
import buffer;
import io;

struct Fields { capacity: int, sqrt: int, abs: int, pop: int, len: int }

@uses console
func next_float() -> float {
    io.println("source once");
    2.25;
}
@uses console
func next_text() -> string {
    io.println("text once");
    "17";
}
@uses console
func make_buffer() -> owned[buffer] {
    io.println("buffer once");
    val created = buffer.new();
    buffer.append(created, "xy");
    created;
}
func shadow_math() -> bool {
    val math = 9.0;
    math.sqrt == 3.0 && math.sqrt() == 3.0;
}
func shadow_text() -> int {
    val text = "42";
    val a = match text.parse_int { some(n) { n; } none { 0; } };
    val b = match text.parse_int() { some(n) { n; } none { 0; } };
    a + b;
}
@uses console
func main() {
    val text = "42";
    match text.parse_int { some(n) { io.println(n); } none { io.println(-1); } }
    match "42".parse_int() { some(n) { io.println(n); } none { io.println(-1); } }
    match "3.5".parse_float { some(n) { io.println(n); } none { io.println(-1.0); } }
    match "3.5".parse_float() { some(n) { io.println(n); } none { io.println(-1.0); } }
    match next_text().parse_int { some(n) { io.println(n); } none { io.println(-1); } }
    val fields = Fields { capacity: 11, sqrt: 12, abs: 13, pop: 14, len: 15 };
    io.println(fields.capacity);
    io.println(fields.sqrt);
    io.println(fields.abs);
    io.println(fields.pop);
    io.println(fields.len);
    var xs = array.alloc(2, 5);
    io.println(xs.capacity);
    io.println(xs.capacity());
    io.println(xs.pop);
    io.println(xs.pop());
    io.println(xs.len);
    var grown = array.alloc(0, 0);
    array.push(grown, 7);
    io.println(grown.capacity);
    io.println(grown.pop);
    io.println(grown.len);
    val b = buffer.new();
    buffer.append(b, "hello");
    io.println(b.len);
    io.println(b.len());
    io.println(b.capacity == b.capacity() && b.capacity >= b.len);
    io.println(b.string);
    buffer.clear(b);
    io.println(b.len);
    buffer.push(b, 65);
    io.println(b.pop);
    buffer.push(b, 66);
    io.println(b.pop());
    buffer.append(b, "z");
    io.println(b.string());
    io.println(b.len);
    io.println((1.9).to_int);
    io.println(7.to_float / 2.0);
    io.println((-7).abs);
    io.println((-7).abs());
    io.println((-7.0).abs);
    io.println(9.isqrt);
    io.println(next_float().sqrt);
    io.println((-2.5).abs);
    io.println(2.3.floor);
    io.println(2.3.ceil);
    io.println(2.6.round);
    io.println(0.0.sin);
    io.println(0.0.cos);
    io.println(make_buffer().len);
    io.println(shadow_math());
    io.println(shadow_text());
}
HLO
"$compiler" run "$work/zero-argument-receivers.hlo" > "$work/out"
printf '42\n42\n3.5\n3.5\ntext once\n17\n11\n12\n13\n14\n15\n2\n2\n5\n5\n0\n1\n7\n0\n5\n5\ntrue\nhello\n0\n65\n66\nz\n1\n1\n3.5\n7\n7\n7\n3\nsource once\n1.5\n2.5\n2\n3\n3\n0\n1\nbuffer once\n2\ntrue\n84\n' > "$work/expected"
cmp "$work/expected" "$work/out"
cat > "$work/zero-argument-receiver-moves.hlo" <<'HLO'
import array;
import buffer;
import io;

func consume_buffer(value: owned[buffer]) -> owned[buffer] {
    buffer.len(value);
    val fresh = buffer.new();
    buffer.append(fresh, "xy");
    fresh;
}
func consume_byte(value: owned[buffer]) -> owned[buffer] {
    buffer.len(value);
    val fresh = buffer.new();
    buffer.push(fresh, 65);
    fresh;
}
func consume_array(value: owned[int]) -> owned[int] {
    array.alloc(value.len, 5);
}
func consume_len(value: owned[buffer]) -> int {
    value.len - 7;
}

@uses console
func main() {
    val bytes = buffer.new();
    buffer.append(bytes, "old");
    io.println(consume_buffer(bytes).len);

    val sized = buffer.new();
    buffer.append(sized, "abc");
    io.println(consume_buffer(sized).capacity >= 2);

    val text = buffer.new();
    buffer.append(text, "tail");
    io.println(consume_buffer(text).string);

    val byte = buffer.new();
    buffer.append(byte, "seed");
    io.println(consume_byte(byte).pop);

    val parenthesized = buffer.new();
    buffer.append(parenthesized, "seed");
    io.println(consume_byte(parenthesized).pop());

    val values = array.alloc(2, 5);
    io.println(consume_array(values).capacity);

    val count = buffer.new();
    io.println(consume_len(count).abs);
}
HLO
"$compiler" run "$work/zero-argument-receiver-moves.hlo" > "$work/out"
printf '2\ntrue\nxy\n65\n65\n2\n7\n' > "$work/expected"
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
for name in print println eprint eprintln read_line read_file write_file file_open_read file_open_write file_open_append file_read_line file_write file_close open_read open_write open_append stream_read_line stream_write stream_close exists is_file is_directory read_dir create_dir create_dir_all remove_file remove_dir rename arg_count arg_at exit_code env arena_new arena_destroy relocate alloc slice byte array_push array_pop array_capacity buffer_new buffer_with_capacity buffer_len buffer_capacity buffer_clear buffer_pop buffer_push buffer_append buffer_string text_byte text_slice new destroy push pop capacity with_capacity len clear append string parse_int parse_float int float to_int to_float sqrt floor ceil round sin cos pow fabs abs_int min_int max_int clamp_int gcd lcm isqrt clamp_float; do
    reject "func main() { $name(); }" "undefined function '$name'"
    reject "import arena; import array; import buffer; import text; import io; import process; import math; func main() { $name(); }" "undefined function '$name'"
done
for module in arena array buffer text math; do
    case "$module" in
        arena) name=new ;; array) name=alloc ;; buffer) name=new ;;
        text) name=parse_int ;; math) name=to_int ;;
    esac
    reject "func main() { $module.$name(); }" "unknown module '$module'"
    reject "import $module; func main() { $module.missing(); }" "unknown export 'missing'"
done
reject 'import math; func main() { val value = PI; }' "undefined binding 'PI'"
reject 'import math; func main() { val value = E; }' "undefined binding 'E'"
reject 'import math; func main() { math.to_int(1); }' 'type mismatch: expected float, got int'
reject 'import math; func main() { math.to_float(1.0); }' 'type mismatch: expected int, got float'
for pair in arena:arena_new arena:arena_destroy array:array_push array:array_pop array:array_capacity buffer:buffer_new buffer:buffer_with_capacity buffer:buffer_len buffer:buffer_capacity buffer:buffer_clear buffer:buffer_pop buffer:buffer_push buffer:buffer_append buffer:buffer_string text:text_byte text:text_slice; do
    module=${pair%:*}
    old=${pair#*:}
    reject "import $module; func main() { $module.$old(); }" "unknown export '$old'"
done
reject 'import text; func main() { text.parse_int(); }' 'wrong argument count'
reject 'import arena; func main() { val owner = arena.new(); arena.destroy(owner); arena.destroy(owner); }' 'use of moved arena owner'
reject 'func main() { "A".byte; }' "unknown field 'byte'"
reject 'func main() { "A".slice; }' "unknown field 'slice'"
reject 'func main() { "A".byte(); }' 'wrong argument count'
reject 'func main() { "A".slice(0); }' 'wrong argument count'
reject 'func main() { "A".byte("x"); }' 'type mismatch: expected int, got string'
reject 'func main() { "A".slice(0, "x"); }' 'type mismatch: expected int, got string'
reject 'func main() { 1.byte(0); }' 'type mismatch: expected string, got int'
reject 'func main() { true.slice(0, 1); }' 'type mismatch: expected string, got bool'
reject 'func main() { val array = "A"; array.slice(0); }' 'wrong argument count'
reject 'func main() { val array = 1; array.slice(0, 2); }' 'type mismatch: expected string, got int'
reject 'func main() { 1.sqrt; }' 'type mismatch: expected float, got int'
reject 'func main() { "A".sqrt(); }' 'type mismatch: expected float, got string'
reject 'func main() { 1.0.isqrt; }' 'type mismatch: expected int, got float'
reject 'func main() { true.to_int; }' 'type mismatch: expected float, got bool'
reject 'func main() { val xs = [1, 2]; xs.capacity; }' 'expected an owned typed array'
reject 'func main() { val x = 1; x.pop; }' 'expected an owned typed array'
reject 'func main() { val x = 1; x.len(); }' "unknown field 'len'"
reject 'func main() { val x = 1; x.string; }' "unknown field 'string'"
reject 'import array; func main() { val xs = array.alloc(1, 1); xs.pop(2); }' 'expected array.push(array, value), array.pop(array) or array.capacity(array)'
reject 'import array; func main() { val xs = array.alloc(1, 1); xs.pop; }' 'array mutation requires a var binding'
reject 'func main() { "A".parse_int(1); }' 'parsing extension takes no arguments'
reject 'import buffer; import io; func take(value: owned[buffer]) -> int { value.len; } func main() { val b = buffer.new(); io.println(take(b).abs); io.println(b.len); }' 'use of moved owned handle'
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
@uses console
func main() { io.println(math.to_float(helper.converted())); }
HLO
    "$compiler" run "$work/main.hlo" > "$work/out"
    printf '4\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
    reject 'import "./helper.hlo"; func main() { text.parse_int("1"); }' "unknown module 'text'"
    reject 'import "./helper.hlo"; func main() { math.to_int(1.0); }' "unknown module 'math'"
    reject 'import "./helper.hlo"; func main() { val pi = math.PI; }' "unknown module 'math'"
    cat > "$work/byte_tools.hlo" <<'HLO'
pub func byte(value: int) -> int { value + 5; }
HLO
    cat > "$work/byte_module.hlo" <<'HLO'
import io;
import "./byte_tools.hlo";
@uses console
func main() { io.println(byte_tools.byte(1)); }
HLO
    "$compiler" run "$work/byte_module.hlo" > "$work/out"
    printf '6\n' > "$work/expected"
    cmp "$work/expected" "$work/out"
printf 'PASS: qualified libraries, removed global aliases, conversions, parsing receivers\n'
