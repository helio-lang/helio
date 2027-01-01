#!/bin/sh
# Exercise the language server through real framed LSP stdio messages.
set -eu
compiler=${1:?compiler required}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-lsp.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p "$work/import" "$work/disk" "$work/cycle" "$work/ws1" "$work/ws2" "$work/compiler"
cp "$root/compiler/checker.hlo" "$work/compiler/checker.hlo"
cat > "$work/single.hlo" <<'HLO'
func main() { }
HLO
cat > "$work/import/main.hlo" <<'HLO'
import io;
import "./mod.hlo";
@uses console
func main() { io.println(mod.value()); }
HLO
cat > "$work/import/mod.hlo" <<'HLO'
pub func value() -> int { 7; }
HLO
cat > "$work/disk/main.hlo" <<'HLO'
import "./bad.hlo";
func main() { bad.value(); }
HLO
cat > "$work/disk/bad.hlo" <<'HLO'
pub func value() -> int { false; }
HLO
cat > "$work/cycle/a.hlo" <<'HLO'
import "./b.hlo";
func main() { b.value(); }
HLO
cat > "$work/cycle/b.hlo" <<'HLO'
import "./a.hlo";
pub func value() -> int { 1; }
HLO
cat > "$work/ws1/main.hlo" <<'HLO'
func main() { }
HLO
cat > "$work/ws2/main.hlo" <<'HLO'
func main() { }
HLO

cc=${CC:-cc}
"$cc" -std=c99 -Wall -Wextra -Werror -pedantic "$root/tests/lsp_client.c" -o "$work/lsp_client"
"$work/lsp_client" "$compiler" "$work"
