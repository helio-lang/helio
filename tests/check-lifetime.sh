#!/bin/sh
# Exercise request-local check lifetimes across repeated in-process checks.
set -eu
compiler=${1:?compiler required}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/helio-check-lifetime.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

printf 'func main() { }\n' > "$work/good.hlo"
printf 'func main() { if 3 { } }\n' > "$work/bad.hlo"
printf 'import "./module.hlo";\nfunc main() { module.value(); }\n' > "$work/imported.hlo"
printf 'pub func value() -> int { 7; }\n' > "$work/module.hlo"

{
    sed -n '/^import /p' "$root"/compiler/*.hlo | sort -u
    for file in "$root"/compiler/*.hlo; do
        [ "$file" = "$root/compiler/driver.hlo" ] && continue
        sed '/^import /d' "$file"
    done
    cat <<'PROGRAM'
@uses console
func lifetime_churn(seed: int) {
    arena temp {
        var i = 0;
        for i < 128 {
            val pad = "round $seed churn $i padding padding padding padding padding padding";
            if pad == "" { io.println(pad); }
            i += 1;
        }
    }
}

func lifetime_find_source(records: view[CheckRecord], wanted: string) -> int {
    for i in 0..records.len {
        if records[i].kind == 1 && records[i].path == wanted { return i; }
    }
    -1;
}

func lifetime_check_source(records: view[CheckRecord], wanted: string, text: string) -> bool {
    val index = lifetime_find_source(records, wanted);
    if index < 0 { return false; }
    records[index].kind == 1 && records[index].status == 0 &&
        records[index].path == wanted && records[index].text == text;
}

@uses console, filesystem, process
func main() -> int {
    val work = host_getenv("TEST_WORK");
    val good = work + "/good.hlo";
    val bad = work + "/bad.hlo";
    val imported = work + "/imported.hlo";
    val module = work + "/module.hlo";
    val missing = work + "/missing.hlo";
    val good_text = "func main() { }\n";
    val imported_text = "import \"./module.hlo\";\nfunc main() { module.value(); }\n";
    val module_text = "pub func value() -> int { 7; }\n";
    val diagnostic = "type mismatch: expected bool, got int";
    var failures = 0;
    arena outer {
        var empty = array.alloc(outer, 0, document_empty());
        for round in 0..32 {
            arena scratch {
                val good_records = check_request(scratch, good, array.slice(empty), true);
                if good_records[0].kind != 0 || good_records[0].status != 0 {
                    failures += 1;
                }
                if !lifetime_check_source(array.slice(good_records), good, good_text) {
                    failures += 1;
                }

                val imported_records = check_request(scratch, imported, array.slice(empty), true);
                if imported_records[0].status != 0 ||
                   !lifetime_check_source(array.slice(imported_records), imported, imported_text) ||
                   !lifetime_check_source(array.slice(imported_records), module, module_text) {
                    failures += 1;
                }

                val bad_records = check_request(scratch, bad, array.slice(empty), true);
                val bad_outcome = bad_records[0];
                if bad_records[0].kind != 0 || bad_outcome.status != 1 ||
                   bad_outcome.path != bad || bad_outcome.message != diagnostic ||
                   bad_outcome.rendered != bad + ":1:18: error: " + diagnostic + "\n" +
                       "func main() { if 3 { } }\n                 ^" {
                    failures += 1;
                }

                val host_records = check_request(scratch, missing, array.slice(empty), true);
                val host_outcome = host_records[0];
                if host_outcome.kind != 0 || host_outcome.status != 2 ||
                   host_outcome.host_message != missing + ":1:1: error: cannot open source file\n\n^" {
                    failures += 1;
                }

                lifetime_churn(round);

                if !lifetime_check_source(array.slice(good_records), good, good_text) ||
                   !lifetime_check_source(array.slice(imported_records), imported, imported_text) ||
                   !lifetime_check_source(array.slice(imported_records), module, module_text) ||
                   bad_outcome.path != bad || bad_outcome.message != diagnostic ||
                   bad_outcome.rendered != bad + ":1:18: error: " + diagnostic + "\n" +
                       "func main() { if 3 { } }\n                 ^" ||
                   host_outcome.host_message != missing + ":1:1: error: cannot open source file\n\n^" {
                    failures += 1;
                }
            }
        }
    }
    if failures != 0 {
        io.eprintln("check lifetime failures: $failures");
        return 1;
    }
    return 0;
}
PROGRAM
} > "$work/lifetime.hlo"

"$compiler" build "$work/lifetime.hlo" -o "$work/lifetime" --bootstrap-compiler
TEST_WORK="$work" "$work/lifetime"
printf 'PASS: repeated checks preserve diagnostics and source records after cleanup\n'
