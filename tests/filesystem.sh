#!/bin/sh
# Recoverable filesystem queries, directory operations, ownership and diagnostics.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat > "$work/filesystem.hlo" <<'HLO'
import array;
import io;
import process;

func describe(error: io.IoError) -> string {
    "${error.operation}/${error.kind}/${error.message.len > 0}";
}

@uses console, filesystem, process
func main() {
    val root = process.arg_at(0);

    match io.create_dir_all(root + "/alpha/nested") {
        ok(flag) { io.println("create-all $flag"); }
        err(error) { io.println("create-all ${describe(error)}"); }
    }
    match io.create_dir_all(root + "/alpha") {
        ok(flag) { io.println("create-all-existing $flag"); }
        err(error) { io.println("create-all-existing ${describe(error)}"); }
    }
    match io.create_dir(root + "/alpha") {
        ok(flag) { io.println("create-existing $flag"); }
        err(error) { io.println("create-existing ${describe(error)}"); }
    }
    match io.create_dir(root + "/missing/child") {
        ok(flag) { io.println("create-missing $flag"); }
        err(error) { io.println("create-missing ${describe(error)}"); }
    }
    match io.write_file_result(root + "/file", "x") {
        ok(count) { io.println("file-write $count"); }
        err(error) { io.println("file-write ${describe(error)}"); }
    }
    match io.create_dir_all(root + "/file") {
        ok(flag) { io.println("create-all-file $flag"); }
        err(error) { io.println("create-all-file ${describe(error)}"); }
    }
    match io.create_dir(root + "/file") {
        ok(flag) { io.println("create-file $flag"); }
        err(error) { io.println("create-file ${describe(error)}"); }
    }
    match io.create_dir(root + "/file/child") {
        ok(flag) { io.println("create-below-file $flag"); }
        err(error) { io.println("create-below-file ${describe(error)}"); }
    }
    match io.create_dir_all(root + "/file/child") {
        ok(flag) { io.println("create-all-below-file $flag"); }
        err(error) { io.println("create-all-below-file ${describe(error)}"); }
    }

    match io.exists(root + "/alpha") { ok(v) { io.println("exists-dir $v"); } err(e) { io.println(describe(e)); } }
    match io.is_directory(root + "/alpha") { ok(v) { io.println("is-dir $v"); } err(e) { io.println(describe(e)); } }
    match io.is_file(root + "/alpha") { ok(v) { io.println("file-as-file $v"); } err(e) { io.println(describe(e)); } }
    match io.exists(root + "/file") { ok(v) { io.println("exists-file $v"); } err(e) { io.println(describe(e)); } }
    match io.is_file(root + "/file") { ok(v) { io.println("is-file $v"); } err(e) { io.println(describe(e)); } }
    match io.is_directory(root + "/file") { ok(v) { io.println("file-as-dir $v"); } err(e) { io.println(describe(e)); } }
    match io.exists(root + "/missing") { ok(v) { io.println("exists-missing $v"); } err(e) { io.println(describe(e)); } }
    match io.is_file(root + "/missing") { ok(v) { io.println("is-file-missing $v"); } err(e) { io.println(describe(e)); } }
    match io.is_directory(root + "/missing") { ok(v) { io.println("is-dir-missing $v"); } err(e) { io.println(describe(e)); } }
    match io.exists("bad\0path") { ok(v) { io.println("bad-query $v"); } err(e) { io.println("bad-query ${describe(e)}"); } }

    io.write_file(root + "/zeta.txt", "z");
    io.write_file(root + "/alpha/notes.txt", "n");
    io.write_file(root + "/alpha/nested/deep.txt", "d");

    arena listing {
        match io.read_dir(root, listing) {
            ok(entries) {
                io.println("entries ${entries.len}");
                for name in entries { io.println("entry $name"); }
                var more = entries;
                array.push(more, "extra");
                io.println("grown ${more.len} ${more[3]}");
                io.println("popped ${array.pop(more)} ${more.len}");
            }
            err(error) { io.println("read ${describe(error)}"); }
        }
    }
    arena listing {
        match io.read_dir(root + "/alpha", listing) {
            ok(entries) {
                io.println("nested ${entries.len}");
                for name in entries { io.println("nested-entry $name"); }
            }
            err(error) { io.println("read-nested ${describe(error)}"); }
        }
    }
    arena listing {
        match io.read_dir(root + "/file", listing) {
            ok(entries) { io.println("read-file unexpected"); }
            err(error) { io.println("read-file ${describe(error)}"); }
        }
    }
    arena listing {
        match io.read_dir(root + "/missing", listing) {
            ok(entries) { io.println("read-missing unexpected"); }
            err(error) { io.println("read-missing ${describe(error)}"); }
        }
    }
    arena listing {
        match io.read_dir("bad\0path", listing) {
            ok(entries) { io.println("read-bad unexpected"); }
            err(error) { io.println("read-bad ${describe(error)}"); }
        }
    }

    match io.rename(root + "/zeta.txt", root + "/renamed.txt") {
        ok(flag) { io.println("rename $flag"); }
        err(error) { io.println("rename ${describe(error)}"); }
    }
    match io.exists(root + "/zeta.txt") { ok(v) { io.println("old-exists $v"); } err(e) { io.println(describe(e)); } }
    match io.exists(root + "/renamed.txt") { ok(v) { io.println("new-exists $v"); } err(e) { io.println(describe(e)); } }
    match io.rename(root + "/missing", root + "/other") {
        ok(flag) { io.println("rename-missing $flag"); }
        err(error) { io.println("rename-missing ${describe(error)}"); }
    }
    match io.rename("bad\0from", root + "/other") {
        ok(flag) { io.println("rename-bad $flag"); }
        err(error) { io.println("rename-bad ${describe(error)}"); }
    }

    match io.remove_file(root + "/alpha") {
        ok(flag) { io.println("remove-file-dir $flag"); }
        err(error) { io.println("remove-file-dir ${describe(error)}"); }
    }
    match io.remove_file(root + "/missing") {
        ok(flag) { io.println("remove-file-missing $flag"); }
        err(error) { io.println("remove-file-missing ${describe(error)}"); }
    }
    match io.remove_dir(root + "/alpha") {
        ok(flag) { io.println("remove-dir-nonempty $flag"); }
        err(error) { io.println("remove-dir-nonempty ${describe(error)}"); }
    }
    match io.remove_dir(root + "/file") {
        ok(flag) { io.println("remove-dir-file $flag"); }
        err(error) { io.println("remove-dir-file ${describe(error)}"); }
    }
    match io.remove_dir(root + "/missing") {
        ok(flag) { io.println("remove-dir-missing $flag"); }
        err(error) { io.println("remove-dir-missing ${describe(error)}"); }
    }

    match io.remove_file(root + "/renamed.txt") { ok(v) { io.println("remove $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_file(root + "/file") { ok(v) { io.println("remove-file $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_file(root + "/alpha/notes.txt") { ok(v) { io.println("remove-notes $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_file(root + "/alpha/nested/deep.txt") { ok(v) { io.println("remove-deep $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_dir(root + "/alpha/nested") { ok(v) { io.println("remove-nested $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_dir(root + "/alpha") { ok(v) { io.println("remove-alpha $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_dir(root) { ok(v) { io.println("remove-root $v"); } err(e) { io.println(describe(e)); } }
    match io.remove_dir(root) { ok(v) { io.println("remove-again $v"); } err(e) { io.println("remove-again ${describe(e)}"); } }
}
HLO
"$compiler" emit-c "$work/filesystem.hlo" > "$work/filesystem.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/filesystem.c" -o "$work/filesystem" -lm
mkdir "$work/tree"
"$work/filesystem" "$work/tree" > "$work/out" 2> "$work/err"
cat > "$work/expected" <<'EOF'
create-all true
create-all-existing true
create-existing create_dir/already_exists/true
create-missing create_dir/not_found/true
file-write 1
create-all-file create_dir/not_directory/true
create-file create_dir/already_exists/true
create-below-file create_dir/not_directory/true
create-all-below-file create_dir/not_directory/true
exists-dir true
is-dir true
file-as-file false
exists-file true
is-file true
file-as-dir false
exists-missing false
is-file-missing false
is-dir-missing false
bad-query path/invalid_path/true
entries 3
entry alpha
entry file
entry zeta.txt
grown 4 extra
popped extra 3
nested 2
nested-entry nested
nested-entry notes.txt
read-file open/not_directory/true
read-missing open/not_found/true
read-bad path/invalid_path/true
rename true
old-exists false
new-exists true
rename-missing rename/not_found/true
rename-bad path/invalid_path/true
remove-file-dir remove_file/is_directory/true
remove-file-missing remove_file/not_found/true
remove-dir-nonempty remove_dir/not_empty/true
remove-dir-file remove_dir/not_directory/true
remove-dir-missing remove_dir/not_found/true
remove true
remove-file true
remove-notes true
remove-deep true
remove-nested true
remove-alpha true
remove-root true
remove-again remove_dir/not_found/true
EOF
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/filesystem.c" > "$artifacts/filesystem.raw"
fi

cat > "$work/ownership.hlo" <<'HLO'
import array;
import io;
import process;

@uses filesystem
func list_direct(path: string, memory: arena) -> result[owned[string], io.IoError] in memory {
    io.read_dir(path, memory);
}

@uses filesystem
func list_try(path: string, memory: arena) -> result[owned[string], io.IoError] in memory {
    val entries = io.read_dir(path, memory)?;
    ok(entries);
}

@uses filesystem
func list_match(path: string, memory: arena) -> result[owned[string], io.IoError] in memory {
    match io.read_dir(path, memory) {
        ok(entries) { return ok(entries); }
        err(error) { return err(error); }
    }
}

@uses console, filesystem, process
func main() {
    val root = process.arg_at(0);
    match io.create_dir_all(root + "/nested") {
        ok(_) {}
        err(error) { io.println("create ${error.operation}/${error.kind}"); }
    }
    io.write_file(root + "/b.txt", "b");
    io.write_file(root + "/a.txt", "a");
    arena memory {
        match list_direct(root, memory) {
            ok(entries) {
                io.println("direct ${entries.len}");
                for name in entries { io.println("direct-entry $name"); }
            }
            err(error) { io.println("direct ${error.operation}/${error.kind}"); }
        }
    }
    arena memory {
        match list_try(root, memory) {
            ok(entries) {
                io.println("try ${entries.len}");
                var more = entries;
                array.push(more, "extra");
                io.println("try-grown ${more.len} ${more[3]}");
            }
            err(error) { io.println("try ${error.operation}/${error.kind}"); }
        }
    }
    arena memory {
        match list_match(root, memory) {
            ok(entries) { io.println("match ${entries.len}"); }
            err(error) { io.println("match ${error.operation}/${error.kind}"); }
        }
    }
    arena memory {
        match list_try(root + "/missing", memory) {
            ok(entries) { io.println("missing unexpected"); }
            err(error) { io.println("missing ${error.operation}/${error.kind}/${error.message.len > 0}"); }
        }
    }
    io.remove_file(root + "/a.txt");
    io.remove_file(root + "/b.txt");
    io.remove_dir(root + "/nested");
    io.remove_dir(root);
}
HLO
"$compiler" emit-c "$work/ownership.hlo" > "$work/ownership.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/ownership.c" -o "$work/ownership" -lm
mkdir "$work/owned"
"$work/ownership" "$work/owned" > "$work/out" 2> "$work/err"
cat > "$work/expected" <<'EOF'
direct 3
direct-entry a.txt
direct-entry b.txt
direct-entry nested
try 3
try-grown 4 extra
match 3
missing open/not_found/true
EOF
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/ownership.c" > "$artifacts/filesystem-ownership.raw"
fi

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
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/filesystem-rejection-$rejections.raw"
    fi
}
reject 'func main() { io.exists("x"); }' "unknown module 'io'"
reject 'import io; func main() { exists("x"); }' "undefined function 'exists'"
reject 'import io; func main() { read_dir("x"); }' "undefined function 'read_dir'"
reject 'import io; func main() { io.exists(); }' 'wrong argument count'
reject 'import io; func main() { io.exists(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.is_file(); }' 'wrong argument count'
reject 'import io; func main() { io.is_directory(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.read_dir("x"); }' 'wrong argument count'
reject 'import io; func main() { arena m { io.read_dir("x", m, m); } }' 'wrong argument count'
reject 'import io; func main() { io.read_dir("x", 1); }' 'type mismatch: expected arena, got int'
reject 'import io; func main() { io.create_dir(); }' 'wrong argument count'
reject 'import io; func main() { io.create_dir_all(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.remove_file(1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.remove_dir(); }' 'wrong argument count'
reject 'import io; func main() { io.rename("a"); }' 'wrong argument count'
reject 'import io; func main() { io.rename("a", 1); }' 'type mismatch: expected string, got int'
reject 'import io; func main() { io.exists("x"); }' "call to 'io.exists' uses undeclared effect 'filesystem'; add '@uses filesystem' to 'main'"
reject 'import io; func main() { arena m { io.read_dir("x", m); } }' "call to 'io.read_dir' uses undeclared effect 'filesystem'; add '@uses filesystem' to 'main'"
reject 'import io; func main() { io.create_dir("x"); }' "call to 'io.create_dir' uses undeclared effect 'filesystem'; add '@uses filesystem' to 'main'"
reject 'import io; func main() { io.rename("a", "b"); }' "call to 'io.rename' uses undeclared effect 'filesystem'; add '@uses filesystem' to 'main'"
reject 'import io; @uses filesystem func leak() -> result[owned[string], io.IoError] { arena m { io.read_dir("/", m); } } func main() {}' 'cannot return a scoped value'
reject 'import array; import io; @uses filesystem func main() { var saved = array.alloc(1, ""); arena inner { match io.read_dir("/", inner) { ok(entries) { saved = entries; } err(error) {} } } }' 'scoped value would escape its arena'
reject 'import io; @uses filesystem func main() { arena m { val listing = io.read_dir("/", m); match listing { ok(entries) {} err(error) {} } val again = listing; } }' "use of moved tagged value 'listing'"
cat > "$work/moved.hlo" <<'HLO'
import io;

@uses filesystem
func main() {
    arena m {
        match io.read_dir("/", m) {
            ok(entries) {
                val moved = entries;
                val again = entries;
            }
            err(error) {}
        }
    }
}
HLO
status=0
CC="$work/forbidden-cc" "$compiler" build "$work/moved.hlo" -o "$work/bad" > "$work/out" 2> "$work/err" || status=$?
[ "$status" -eq 1 ] && [ ! -s "$work/out" ] && [ ! -e "$work/bad" ]
grep -F "use of moved owned handle 'entries'" "$work/err" > /dev/null
grep '\^' "$work/err" > /dev/null
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/filesystem-rejection-moved.raw"
fi

printf 'PASS: filesystem queries, directory operations, ownership, effects and diagnostics\n'
