/* Bootstrap-only compilation path for Stage 0.
   The seed compiles one root compilation unit plus the bundled standard
   library modules needed by the compiler bundle.  Local source modules,
   overlays, check/LSP services, and public CLI policy are outside the
   bootstrap seed subset and live only in the hosted compiler. */
#include "helio.h"

#include <limits.h>

#ifndef HELIO_ROOT
#error HELIO_ROOT must be the absolute path to the Helio checkout
#endif

static void io_error(const char *path, const char *message) {
    h_fail(format("%s:1:1: error: %s\n\n^", path, message));
}

static bool seed_bundled_module(Span path) {
    return is(path, "arena") || is(path, "array") || is(path, "buffer") ||
           is(path, "io") || is(path, "process") || is(path, "text");
}

static HString load_source_raw(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) io_error(path, "cannot open source file");
    Buffer source = {0};
    char chunk[8192];
    size_t count;
    while ((count = fread(chunk, 1, sizeof(chunk), file)) != 0) {
        const char *nul = memchr(chunk, '\0', count);
        if (nul) {
            size_t prefix = (size_t)(nul - chunk);
            h_buffer_push(&source, chunk, prefix);
            if (fclose(file) != 0) io_error(path, "cannot read source file");
            io_error(path, "NUL byte in source");
        }
        h_buffer_push(&source, chunk, count);
    }
    if (ferror(file) || fclose(file) != 0) io_error(path, "cannot read source file");
    h_buffer_reserve(&source, 1);
    source.data[source.len] = '\0';
    return h_string(source.data ? source.data : "", source.len);
}

static bool valid_module_alias(const char *name) {
    if (!((*name >= 'a' && *name <= 'z') || (*name >= 'A' && *name <= 'Z') || *name == '_'))
        return false;
    for (const char *p = name + 1; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '_')) return false;
    return true;
}

static char *module_path(Program *p, Import *entry) {
    Span path = record_get_import_path(entry);
    if (!seed_bundled_module(path)) {
        error(p, path, "import '%.*s' is outside the bootstrap seed subset",
              (int)path.len, path.data);
    }
    return format("%s/%.*s.hlo", HELIO_ROOT "/stdlib", (int)path.len, path.data);
}

static Module *load_module(Program *p, Import *entry) {
    char *path = module_path(p, entry);
    Span entry_path = record_get_import_path(entry);
    for (Import *other = record_get_imports(p); other; other = record_get_next(other))
        if (other != entry && record_get_owner(other) == record_get_owner(entry) &&
            record_get_module(other) &&
            strcmp(record_get_path(record_get_module(other)), path) == 0)
            error(p, entry_path, "duplicate import");
    for (Module *module = record_get_modules(p); module; module = record_get_next(module))
        if (strcmp(record_get_path(module), path) == 0) return module;
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    size_t alias_len = strlen(base) - 4;
    char *alias = allocate(alias_len + 1);
    memcpy(alias, base, alias_len);
    if (!valid_module_alias(alias)) error(p, entry_path, "invalid module basename");
    for (Module *module = record_get_modules(p); module; module = record_get_next(module)) {
        if (module_for_source(p, record_get_input(p)) == module) continue;
        if (strcmp(record_get_alias(module), alias) == 0)
            error(p, entry_path, "ambiguous module name '%s'", alias);
    }
    HString text = load_source_raw(path);
    Module *module = record_new_record(REC_MODULE);
    record_set_path(module, path);
    record_set_alias(module, alias);
    record_set_source(module, record_new_source(path, text));
    record_set_next(module, record_get_modules(p));
    record_set_modules(p, module);
    record_set_trusted_library(module, true);
    if (record_get_io_error_type(p) && strcmp(path, HELIO_ROOT "/stdlib/io.hlo") == 0) {
        Type *error = record_get_io_error_type(p);
        record_set_module(error, module);
        record_set_declared(error, false);
        record_set_public(error, false);
        record_set_fields(error, NULL);
        Type *metadata = record_get_file_metadata_type(p);
        record_set_module(metadata, module);
        record_set_declared(metadata, false);
        record_set_public(metadata, false);
        record_set_fields(metadata, NULL);
        Type *stream = record_get_stream_type(p);
        record_set_module(stream, module);
        record_set_declared(stream, true);
        record_set_public(stream, true);
    }
    if (record_get_process_error_type(p) && strcmp(path, HELIO_ROOT "/stdlib/process.hlo") == 0) {
        Type *error = record_get_process_error_type(p);
        record_set_module(error, module);
        record_set_declared(error, false);
        record_set_public(error, false);
        record_set_fields(error, NULL);
        Type *status = record_get_process_status_type(p);
        record_set_module(status, module);
        record_set_declared(status, false);
        record_set_public(status, false);
        record_set_fields(status, NULL);
    }
    return module;
}

void load_import_module(Program *p, Import *entry) {
    record_set_module(entry, load_module(p, entry));
}

void native_begin(Program *p, Span name) {
    Module *module = module_for_source(p, name.source);
    if (!module || !record_get_trusted_library(module))
        error(p, name, "native declarations are restricted to bundled libraries");
    record_set_native_decl(p, true);
}

static Function *find_builtin_declaration(Program *p, Module *module, Span name) {
    Function *fallback = NULL;
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate)) {
        if (!record_get_native(candidate) || record_get_math_private(candidate) ||
            record_get_module(candidate) || !same(function_export_name(candidate), name)) continue;
        if (record_get_builtin_module(candidate)) {
            if (strcmp(record_get_builtin_module(candidate), record_get_alias(module)) == 0)
                return candidate;
        } else if (!fallback) {
            fallback = candidate;
        }
    }
    return fallback;
}

void native_declaration(Program *p, Span name, Field *params, Type *result,
                        unsigned uses, unsigned provides) {
    Module *module = module_for_source(p, name.source);
    if (uses != 0)
        error(p, name, "native declarations use @provides, not @uses");
    if (provides != 0 && (!module || !record_get_trusted_library(module)))
        error(p, name, "effect providers are restricted to bundled standard library sources");
    Function *function = find_builtin_declaration(p, module, name);
    if (!function || !record_get_native(function) || record_get_math_private(function) ||
        record_get_module(function))
        error(p, name, "unknown or duplicate native binding '%.*s'", (int)name.len, name.data);
    Field *actual = params, *expected = record_get_params(function);
    while (actual && expected) {
        if (record_get_type(actual) != record_get_type(expected) ||
            record_get_default_value(actual))
            error(p, record_get_name(actual), "native signature does not match builtin '%.*s'",
                  (int)name.len, name.data);
        actual = record_get_next(actual);
        expected = record_get_next(expected);
    }
    if (actual || expected || result != record_get_result(function))
        error(p, name, "native signature does not match builtin '%.*s'", (int)name.len, name.data);
    unsigned expected_effects = (unsigned)record_get_effect_provides(function);
    if (provides != expected_effects) {
        if (expected_effects != 0 && provides == 0)
            error(p, name, "native binding '%.*s' must declare '@provides %s'",
                  (int)name.len, name.data, effect_list_text(expected_effects));
        if (expected_effects == 0)
            error(p, name, "native binding '%.*s' cannot declare '@provides %s'",
                  (int)name.len, name.data, effect_list_text(provides));
        error(p, name, "native binding '%.*s' must declare '@provides %s', not '@provides %s'",
              (int)name.len, name.data, effect_list_text(expected_effects),
              effect_list_text(provides));
    }
    record_set_effect_uses(function, 0);
    record_set_effect_provides(function, (int64_t)expected_effects);
    record_set_module(function, module);
    record_set_public(function, true);
    record_set_native_decl(p, false);
}

static void visit_imports(Program *p, Module *module) {
    if (record_get_state(module) == 1) return;
    record_set_state(module, 1);
    for (Import *entry = record_get_imports(p); entry; entry = record_get_next(entry))
        if (record_get_module(entry) && module_for_source(p, record_get_owner(entry)) == module) {
            if (record_get_state(record_get_module(entry)) == 1)
                error(p, record_get_import_path(entry), "import cycle detected");
            visit_imports(p, record_get_module(entry));
        }
    record_set_state(module, 2);
}

static void parse_modules(Program *p) {
    Module *root = module_for_source(p, record_get_input(p));
    record_set_state(root, -1);
    for (;;) {
        Import *next = NULL;
        for (Import *entry = record_get_imports(p); entry; entry = record_get_next(entry))
            if (record_get_module(entry) && record_get_state(record_get_module(entry)) == 0) {
                next = entry;
                break;
            }
        if (!next) break;
        Module *module = record_get_module(next);
        record_set_state(module, -1);
        parse(p, record_get_source(module));
    }
    record_set_state(root, 0);
    for (Module *module = record_get_modules(p); module; module = record_get_next(module))
        if (record_get_state(module) == -1) record_set_state(module, 0);
    visit_imports(p, root);
}

HString helio_emit_source(HString path, bool internal) {
    const char *filename = h_path(path);
    Program *program = record_new_record(REC_PROGRAM);
    record_set_internal(program, internal);
    HString text = load_source_raw(filename);
    Source *input = record_new_source(filename, text);
    record_set_input(program, input);
    init_program(program);
    parse(program, input);
    parse_modules(program);
    check(program);
    Buffer output = {0};
    generate(program, &output);
    return h_string(output.data, output.len);
}
