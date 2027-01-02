#!/bin/sh
# A local module can share a stdlib basename and export, but both cannot
# occupy the same namespace in one program.
set -eu
compiler=${1:?compiler required}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/local"
cat > "$work/forbidden-cc" <<'SHIM'
#!/bin/sh
exit 90
SHIM
chmod +x "$work/forbidden-cc"

for pair in arena:new array:push buffer:new io:println hash:key map:new set:new \
    math:gcd path:join process:arg_count text:parse_int; do
    module=${pair%:*}
    export_name=${pair#*:}
    printf 'pub func %s() -> int { 7; }\n' "$export_name" > "$work/local/$module.hlo"

    for order in bundled-first local-first; do
        if [ "$order" = bundled-first ]; then
            printf 'import %s; import "./local/%s.hlo";\n' "$module" "$module"
        else
            printf 'import "./local/%s.hlo"; import %s;\n' "$module" "$module"
        fi > "$work/main.hlo"
        printf 'func main() { %s.%s(); }\n' "$module" "$export_name" >> "$work/main.hlo"
        status=0
        CC="$work/forbidden-cc" "$compiler" build "$work/main.hlo" -o "$work/output" \
            > "$work/out" 2> "$work/err" || status=$?
        if [ "$status" -ne 1 ] || [ -s "$work/out" ] || [ -e "$work/output" ] ||
            ! grep -F "ambiguous module name '$module'" "$work/err" > /dev/null ||
            ! grep '\^' "$work/err" > /dev/null; then
            cat "$work/err" >&2
            echo "expected ambiguity for $module ($order)" >&2
            exit 1
        fi
    done
done
printf 'PASS: standard and local module name conflicts in both import orders\n'
