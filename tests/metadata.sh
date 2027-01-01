#!/bin/sh
# File metadata, richer I/O errors, effect contracts and diagnostics.
set -eu
compiler=${1:?compiler required}
artifacts=${2:-}
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

printf 'hello' > "$work/file.txt"
: > "$work/empty.txt"
mkdir "$work/directory"
chmod 0640 "$work/file.txt"
ln -s loop "$work/loop"

cat > "$work/metadata.hlo" <<'HLO'
import io;
import process;

func describe(error: io.IoError) -> string {
    "${error.operation}/${error.kind}/${error.code != 0}/${error.message.len > 0}";
}

func kind(info: io.FileMetadata) -> string {
    if info.is_file { return "file"; }
    if info.is_directory { return "directory"; }
    "other";
}

@uses filesystem
func fetch(path: string) -> result[io.FileMetadata, io.IoError] {
    io.metadata(path);
}

@uses console, filesystem, process
func main() {
    val root = process.arg_at(0);

    match io.metadata(root + "/file.txt") {
        ok(info) {
            io.println("file ${kind(info)} ${info.size}");
            io.println("file perms ${info.permissions}");
            io.println("file times ${info.modified_time_ms > 0} ${info.accessed_time_ms > 0} ${info.changed_time_ms > 0}");
        }
        err(error) { io.println("file unexpected ${describe(error)}"); }
    }
    match fetch(root + "/empty.txt") {
        ok(info) { io.println("empty ${kind(info)} ${info.size}"); }
        err(error) { io.println("empty unexpected ${describe(error)}"); }
    }
    match fetch(root + "/directory") {
        ok(info) {
            io.println("dir ${kind(info)} ${info.is_file} ${info.is_directory} ${info.permissions >= 0}");
        }
        err(error) { io.println("dir unexpected ${describe(error)}"); }
    }
    match fetch(root + "/missing") {
        ok(info) { io.println("missing unexpected"); }
        err(error) { io.println("missing ${describe(error)}"); }
    }
    match io.metadata("bad\0path") {
        ok(info) { io.println("bad unexpected"); }
        err(error) { io.println("bad ${describe(error)}"); }
    }
    match io.metadata(root + "/file.txt/child") {
        ok(info) { io.println("below-file unexpected"); }
        err(error) { io.println("below-file ${describe(error)}"); }
    }
    match io.metadata(root + "/loop") {
        ok(info) { io.println("loop unexpected"); }
        err(error) { io.println("loop ${describe(error)}"); }
    }

    match io.read_file_result(root + "/missing") {
        ok(text) { io.println("read unexpected"); }
        err(error) { io.println("read ${describe(error)}"); }
    }
    match io.write_file_result("bad\0path", "x") {
        ok(count) { io.println("write unexpected"); }
        err(error) { io.println("write ${describe(error)}"); }
    }
    match io.write_file_result(root + "/directory", "x") {
        ok(count) { io.println("write-dir unexpected"); }
        err(error) { io.println("write-dir ${describe(error)}"); }
    }
    arena memory {
        match io.read_dir(root + "/missing", memory) {
            ok(entries) { io.println("read-dir unexpected"); }
            err(error) { io.println("read-dir ${describe(error)}"); }
        }
    }
    match io.create_dir(root + "/directory") {
        ok(flag) { io.println("create-dir unexpected"); }
        err(error) { io.println("create-dir ${describe(error)}"); }
    }
    match io.rename(root + "/missing", root + "/other") {
        ok(flag) { io.println("rename unexpected"); }
        err(error) { io.println("rename ${describe(error)}"); }
    }
    match io.remove_file(root + "/missing") {
        ok(flag) { io.println("remove unexpected"); }
        err(error) { io.println("remove ${describe(error)}"); }
    }
    match io.exists(root + "/loop") {
        ok(flag) { io.println("loop-exists unexpected"); }
        err(error) { io.println("loop-exists ${describe(error)}"); }
    }
    val missing = stream read root + "/missing" as input { };
    match missing {
        ok(flag) { io.println("stream unexpected"); }
        err(error) { io.println("stream ${describe(error)}"); }
    }
    val bad = stream read "bad\0path" as input { };
    match bad {
        ok(flag) { io.println("stream-bad unexpected"); }
        err(error) { io.println("stream-bad ${describe(error)}"); }
    }
}
HLO
"$compiler" emit-c "$work/metadata.hlo" > "$work/metadata.c"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" "$work/metadata.c" -o "$work/metadata" -lm
# Strict C99 on Darwin hides st_*timespec unless _DARWIN_C_SOURCE is defined
# before system headers.  On non-Apple hosts, exercise the Apple branch with a
# wrapper that mirrors that conditional member exposure.
printf '#include "helio_rt.h"\nint main(void) { return 0; }\n' > "$work/darwin-probe.c"
if [ "$(uname -s)" = Darwin ]; then
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I"$root/runtime" \
        "$work/darwin-probe.c" -o "$work/darwin-probe" -lm
else
    mkdir -p "$work/darwin-fake/sys"
    cat > "$work/darwin-fake/sys/stat.h" <<'HDR'
#pragma GCC system_header
#ifndef HELIO_TEST_FAKE_SYS_STAT_H
#define HELIO_TEST_FAKE_SYS_STAT_H
#include_next <sys/stat.h>
#if defined(__APPLE__) && defined(_DARWIN_C_SOURCE)
#define st_atimespec st_atim
#define st_mtimespec st_mtim
#define st_ctimespec st_ctim
#endif
#endif
HDR
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -D__APPLE__ \
        -I"$root/runtime" -I"$work/darwin-fake" \
        "$work/darwin-probe.c" -o "$work/darwin-probe" -lm
fi
"$work/metadata" "$work" > "$work/out" 2> "$work/err"
cat > "$work/expected" <<'EOF'
file file 5
file perms 416
file times true true true
empty file 0
dir directory false true true
missing stat/not_found/true/true
bad path/invalid_path/false/true
below-file stat/not_directory/true/true
loop stat/symlink_loop/true/true
read open/not_found/true/true
write path/invalid_path/false/true
write-dir open/is_directory/true/true
read-dir open/not_found/true/true
create-dir create_dir/already_exists/true/true
rename rename/not_found/true/true
remove remove_file/not_found/true/true
loop-exists stat/symlink_loop/true/true
stream open/not_found/true/true
stream-bad path/invalid_path/false/true
EOF
cmp "$work/expected" "$work/out"
[ ! -s "$work/err" ]
if [ -n "$artifacts" ]; then
    sed "s|$work/|<fixture>/|g" "$work/metadata.c" > "$artifacts/metadata.raw"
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
        sed "s|$work/|<fixture>/|g" "$work/err" > "$artifacts/metadata-rejection-$rejections.raw"
    fi
}
reject 'import io; func f(path: string) { io.metadata(path); } func main() {}' "call to 'io.metadata' uses undeclared effect 'filesystem'; add '@uses filesystem' to 'f'"
reject 'import io; @uses console func main() { io.metadata("x"); }' "call to 'io.metadata' uses undeclared effect 'filesystem'; change '@uses console' on 'main' to '@uses console, filesystem'"
reject 'import io; @uses filesystem func main() { io.metadata(); }' 'wrong argument count'
reject 'import io; @uses filesystem func main() { io.metadata(1); }' 'type mismatch: expected string, got int'
reject 'import io; @uses filesystem func main() { match io.metadata("x") { ok(info) { info.missing; } err(error) {} } }' "unknown field 'missing'"
printf 'PASS: file metadata, richer errors, effects and diagnostics\n'
