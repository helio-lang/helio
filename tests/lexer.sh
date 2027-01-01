#!/bin/sh
# Focused hosted lexer/parser token-dispatch regression coverage.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
compiler=${1:-"$root/helio"}
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-lexer.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

cat > "$work/tokens.hlo" <<'PROGRAM'
import io;

enum Mode { on, off }

func step(value: int) -> int {
    var x = value;
    x += 1;
    x -= 2;
    if x <= 0 {
        x = -x;
    } else if x >= 10 || (x == 4 && x != 3) {
        x = x * 2;
    }
    for i in 0..3 {
        if i == 1 { continue; }
        if i == 2 { break; }
        x = x + i;
    }
    x;
}

@uses console
func main() {
    val valx = 1;
    val iff = 2;
    val inx = 3;
    val foreach = 4;
    val floaty = 5;
    val stringy = 6;
    val arena_value = 7;
    val structured = 8;
    val trueish = 9;
    val else1 = 10;
    val matched = 11;
    val streamer = 12;
    val enums = 13;
    val shifted = (1 << 4) >> 1;
    val mode = Mode.on;
    var total = valx + iff + inx + foreach + floaty + stringy +
        arena_value + structured + trueish + else1 + matched + streamer + enums;
    match mode {
        Mode.on { total += step(5); }
        Mode.off { total -= 1; }
    }
    arena scratch {
        val temporary = total + shifted;
        total = temporary;
    }
    io.println(total);
    io.println(shifted);
    io.println(total >= 0 && total != 0 || false);
}
PROGRAM

printf '107\n8\ntrue\n' > "$work/expected"
"$compiler" run "$work/tokens.hlo" > "$work/stdout"
cmp "$work/expected" "$work/stdout"

# Identifiers that merely contain or start with a keyword must stay identifiers,
# while string interpolation and escapes still delimit tokens correctly.
cat > "$work/boundaries.hlo" <<'PROGRAM'
import io;

@uses console
func main() {
    val value = 7;
    val valueOf = 3;
    io.println("value=$value literal=\$value");
    io.println(valueOf);
}
PROGRAM
printf 'value=7 literal=$value\n3\n' > "$work/expected-boundaries"
"$compiler" run "$work/boundaries.hlo" > "$work/stdout-boundaries"
cmp "$work/expected-boundaries" "$work/stdout-boundaries"

printf 'ok - focused lexer token dispatch and keyword boundaries\n'
