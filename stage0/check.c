/* Request-local checking, source overlays, and module loading. */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "helio_host.h"
#include "helio.h"

#include <limits.h>
#include <unistd.h>

#ifndef HELIO_ROOT
#error HELIO_ROOT must be the absolute path to the Helio checkout
#endif

static char *copy_bytes(const char *data, size_t length) {
    char *copy = malloc(length + 1);
    if (!copy) h_fail("out of memory");
    if (length) memcpy(copy, data, length);
    copy[length] = '\0';
    return copy;
}

static char *copy_text(const char *text) {
    return copy_bytes(text ? text : "", text ? strlen(text) : 0);
}

static void io_error(const char *path, const char *message) {
    h_fail(format("%s:1:1: error: %s\n\n^", path, message));
}

static void set_host_error(HelioCheckResult *result, const char *message) {
    result->status = 2;
    free(result->host_message);
    result->host_message = copy_text(message);
}

static void check_fail_hook(const char *message) {
    HelioErrorTrap *trap = h_active_error_trap;
    if (!trap) {
        fprintf(stderr, "%s\n", message);
        exit(1);
    }
    HelioCheckResult *result = trap->trap_result;
    free(result->host_message);
    result->host_message = copy_text(message);
    result->status = 2;
    trap->trap_kind = 2;
    longjmp(trap->env, 2);
}

static char *lexical_absolute(const char *path) {
    char absolute[PATH_MAX];
    if (path[0] == '/') {
        if (strlen(path) >= sizeof(absolute)) return NULL;
        memcpy(absolute, path, strlen(path) + 1);
    } else {
        char cwd[PATH_MAX];
        if (!getcwd(cwd, sizeof(cwd))) return NULL;
        int written = snprintf(absolute, sizeof(absolute), "%s/%s", cwd, path);
        if (written < 0 || (size_t)written >= sizeof(absolute)) return NULL;
    }

    size_t capacity = strlen(absolute) + 2;
    char *normalized = malloc(capacity);
    if (!normalized) h_fail("out of memory");
    size_t length = 1;
    normalized[0] = '/';
    normalized[1] = '\0';
    const char *cursor = absolute;
    while (*cursor) {
        while (*cursor == '/') cursor++;
        const char *start = cursor;
        while (*cursor && *cursor != '/') cursor++;
        size_t part = (size_t)(cursor - start);
        if (!part || (part == 1 && start[0] == '.')) continue;
        if (part == 2 && start[0] == '.' && start[1] == '.') {
            while (length > 1 && normalized[length - 1] == '/') length--;
            while (length > 1 && normalized[length - 1] != '/') length--;
            normalized[length] = '\0';
            continue;
        }
        if (length > 1) normalized[length++] = '/';
        memcpy(normalized + length, start, part);
        length += part;
        normalized[length] = '\0';
    }
    return normalized;
}

char *helio_canonical_path(const char *path) {
    if (!path || !*path) return NULL;
    char resolved[PATH_MAX];
    if (realpath(path, resolved)) return copy_text(resolved);

    /* An unsaved file may not exist yet. Resolve its existing parent so
       symlinked workspaces still share overlay and import identity. */
    const char *slash = strrchr(path, '/');
    if (slash && slash != path && slash[1]) {
        size_t dir_length = (size_t)(slash - path);
        char *directory = copy_bytes(path, dir_length);
        if (realpath(directory, resolved)) {
            size_t length = strlen(resolved) + 1 + strlen(slash + 1);
            char *joined = malloc(length + 1);
            if (!joined) {
                free(directory);
                h_fail("out of memory");
            }
            snprintf(joined, length + 1, "%s/%s", resolved, slash + 1);
            free(directory);
            char *normalized = lexical_absolute(joined);
            free(joined);
            return normalized;
        }
        free(directory);
    }
    return lexical_absolute(path);
}

static bool is_bundled_path(const char *path) {
    const char *prefix = HELIO_ROOT "/stdlib/";
    return strncmp(path, prefix, strlen(prefix)) == 0;
}

static const HelioOverlay *active_overlays;
static size_t active_overlay_count;

static const HelioOverlay *find_overlay(Program *program, const char *path) {
    (void)program;
    if (!active_overlay_count || is_bundled_path(path)) return NULL;
    char *canonical = helio_canonical_path(path);
    if (!canonical) return NULL;
    const HelioOverlay *found = NULL;
    for (size_t i = 0; i < active_overlay_count; i++) {
        if (strcmp(active_overlays[i].path, canonical) == 0) {
            found = &active_overlays[i];
            break;
        }
    }
    free(canonical);
    return found;
}

/* Load source bytes from an overlay or disk. A NUL byte truncates the
   logical source at its offset and reports has_nul so the caller can attach
   the diagnostic to the real Source. */
static HString load_source_raw(Program *program, const char *path, bool *has_nul,
                               size_t *nul_offset) {
    *has_nul = false;
    *nul_offset = 0;
    const HelioOverlay *overlay = find_overlay(program, path);
    if (overlay) {
        char *copy = allocate(overlay->length + 1);
        if (overlay->length) memcpy(copy, overlay->text, overlay->length);
        const char *nul = memchr(copy, '\0', overlay->length);
        if (nul) {
            *has_nul = true;
            *nul_offset = (size_t)(nul - copy);
            copy[*nul_offset] = '\0';
            return h_string(copy, *nul_offset);
        }
        return h_string(copy, overlay->length);
    }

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
            h_buffer_reserve(&source, 1);
            source.data[source.len] = '\0';
            *has_nul = true;
            *nul_offset = source.len;
            return h_string(source.data ? source.data : "", source.len);
        }
        h_buffer_push(&source, chunk, count);
    }
    if (ferror(file) || fclose(file) != 0) io_error(path, "cannot read source file");
    h_buffer_reserve(&source, 1);
    source.data[source.len] = '\0';
    return h_string(source.data ? source.data : "", source.len);
}

static void reject_nul(Program *program, const Source *source, size_t offset) {
    HString text = record_get_text(source);
    int line = 1, column = 1;
    for (size_t i = 0; i < offset; i++) {
        if (text.data[i] == '\n') {
            line++;
            column = 1;
        } else {
            column++;
        }
    }
    Span span = {.data = text.data + offset, .len = 0,
                 .line = line, .col = column, .source = source};
    error(program, span, "NUL byte in source");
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
    if (is(path, "arena") || is(path, "array") || is(path, "buffer") || is(path, "text"))
        return format("%s/%.*s.hlo", HELIO_ROOT "/stdlib", (int)path.len, path.data);
    if (is(path, "path")) return format("%s", HELIO_ROOT "/stdlib/path.hlo");
    if (is(path, "io")) return format("%s", HELIO_ROOT "/stdlib/io.hlo");
    if (is(path, "process")) return format("%s", HELIO_ROOT "/stdlib/process.hlo");
    if (path.len < 7 || path.data[0] != '"' || path.data[path.len - 1] != '"')
        error(p, path, "invalid import path");
    size_t len = path.len - 2;
    char *relative = allocate(len + 1);
    memcpy(relative, path.data + 1, len);
    if (!((len >= 2 && relative[0] == '.' && relative[1] == '/') ||
          (len >= 3 && relative[0] == '.' && relative[1] == '.' && relative[2] == '/')) ||
        len < 5 || strcmp(relative + len - 4, ".hlo") != 0)
        error(p, path, "module import must be a relative .hlo path");
    const char *owner = record_get_path(record_get_owner(entry));
    const char *slash = strrchr(owner, '/');
    char *joined = slash ? format("%.*s/%s", (int)(slash - owner), owner, relative) : relative;
    char resolved[PATH_MAX];
    if (realpath(joined, resolved)) return format("%s", resolved);
    char *canonical = helio_canonical_path(joined);
    if (canonical) {
        bool overlaid = find_overlay(p, canonical) != NULL;
        if (overlaid) {
            char *result = format("%s", canonical);
            free(canonical);
            return result;
        }
        free(canonical);
    }
    error(p, path, "cannot open imported source file");
    return NULL;
}

static Module *load_module(Program *p, Import *entry) {
    char *path = module_path(p, entry);
    Module *owner = module_for_source(p, record_get_owner(entry));
    Span entry_path = record_get_import_path(entry);
    for (Import *other = record_get_imports(p); other; other = record_get_next(other))
        if (other != entry && record_get_owner(other) == record_get_owner(entry) && record_get_module(other) &&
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
    if (strcmp(alias, "math") == 0 && record_get_math_import(p).data)
        error(p, entry_path, "ambiguous module name 'math'");
    for (Module *module = record_get_modules(p); module; module = record_get_next(module)) {
        if (module_for_source(p, record_get_input(p)) == module) continue;
        if (strcmp(record_get_alias(module), alias) == 0)
            error(p, entry_path, "ambiguous module name '%s'", alias);
    }
    bool has_nul = false;
    size_t nul_offset = 0;
    HString text = load_source_raw(p, path, &has_nul, &nul_offset);
    Module *module = record_new_record(REC_MODULE);
    record_set_path(module, path);
    record_set_alias(module, alias);
    record_set_source(module, record_new_source(path, text));
    record_set_next(module, record_get_modules(p));
    record_set_modules(p, module);
    if (record_get_io_error_type(p) && strcmp(path, HELIO_ROOT "/stdlib/io.hlo") == 0) {
        Type *error = record_get_io_error_type(p);
        record_set_module(error, module);
        record_set_declared(error, false);
        record_set_public(error, false);
        record_set_fields(error, NULL);
        Type *stream = record_get_stream_type(p);
        record_set_module(stream, module);
        record_set_declared(stream, true);
        record_set_public(stream, true);
    }
    (void)owner;
    if (has_nul) reject_nul(p, record_get_source(module), nul_offset);
    return module;
}

void load_import_module(Program *p, Import *entry) {
    record_set_module(entry, load_module(p,entry));
}

void native_begin(Program *p, Span name) {
    Module *module = module_for_source(p, name.source);
    const char *module_file = module ? record_get_path(module) : NULL;
    if (!module || (strcmp(module_file, HELIO_ROOT "/stdlib/io.hlo") != 0 &&
                    strcmp(module_file, HELIO_ROOT "/stdlib/process.hlo") != 0 &&
                    strcmp(module_file, HELIO_ROOT "/stdlib/arena.hlo") != 0 &&
                    strcmp(module_file, HELIO_ROOT "/stdlib/array.hlo") != 0 &&
                    strcmp(module_file, HELIO_ROOT "/stdlib/buffer.hlo") != 0 &&
                    strcmp(module_file, HELIO_ROOT "/stdlib/text.hlo") != 0))
        error(p, name, "native declarations are restricted to bundled libraries");
    record_set_native_decl(p, true);
}

#ifndef HELIO_HOSTED
static Function *find_builtin_declaration(Program *p, Module *module, Span name) {
    Function *fallback = NULL;
    for (Function *candidate = record_get_functions(p); candidate; candidate = record_get_next(candidate)) {
        if (!record_get_native(candidate) || record_get_math_private(candidate) || record_get_module(candidate) ||
            !same(function_export_name(candidate), name)) continue;
        if (record_get_builtin_module(candidate)) {
            if (strcmp(record_get_builtin_module(candidate), record_get_alias(module)) == 0) return candidate;
        } else if (!fallback) {
            fallback = candidate;
        }
    }
    return fallback;
}

#endif

#ifdef HELIO_HOSTED
static int64_t host_span_offset(Span span) {
    if (!span.source || span.line < 1 || span.col < 1) return 0;
    HString text = record_get_text(span.source);
    const char *base = text.data ? text.data : "";
    size_t at = 0;
    int line = 1;
    while (line < span.line && at < text.len) {
        if (base[at++] == '\n') line++;
    }
    if (line != span.line) return 0;
    size_t column = (size_t)(span.col - 1);
    if (column > text.len - at) return 0;
    return (int64_t)(at + column);
}
#endif

void native_declaration(Program *p, Span name, Field *params, Type *result) {
#ifdef HELIO_HOSTED
    h_f_sem_native_declaration_id(host_handle((void *)p, HANDLE_PROGRAM),
        name.source ? host_handle((void *)name.source, HANDLE_SOURCE) : 0,
        host_span_offset(name), (int64_t)name.len, name.line, name.col,
        params ? host_handle((void *)params, HANDLE_FIELD) : 0,
        result ? host_handle((void *)result, HANDLE_TYPE) : 0);
#else
    Module *module = module_for_source(p, name.source);
    Function *function = find_builtin_declaration(p, module, name);
    if (!function || !record_get_native(function) || record_get_math_private(function) || record_get_module(function))
        error(p, name, "unknown or duplicate native binding '%.*s'", (int)name.len, name.data);
    Field *actual = params, *expected = record_get_params(function);
    while (actual && expected) {
        if (record_get_type(actual) != record_get_type(expected) || record_get_default_value(actual))
            error(p, record_get_name(actual), "native signature does not match builtin '%.*s'", (int)name.len, name.data);
        actual = record_get_next(actual);
        expected = record_get_next(expected);
    }
    if (actual || expected || result != record_get_result(function))
        error(p, name, "native signature does not match builtin '%.*s'", (int)name.len, name.data);
    record_set_module(function, module);
    record_set_public(function, true);
    record_set_native_decl(p, false);
#endif
}

static void visit_imports(Program *p, Module *module) {
    if (record_get_state(module) == 1) return;
    record_set_state(module, 1);
    for (Import *entry = record_get_imports(p); entry; entry = record_get_next(entry))
        if (record_get_module(entry) && module_for_source(p, record_get_owner(entry)) == module) {
            if (record_get_state(record_get_module(entry)) == 1) error(p, record_get_import_path(entry), "import cycle detected");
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

static void parse_math(Program *p) {
    if (!record_get_math_import(p).data) return;
    const char *math_path = HELIO_ROOT "/stdlib/math.hlo";
    bool has_nul = false;
    size_t nul_offset = 0;
    HString text = load_source_raw(p, math_path, &has_nul, &nul_offset);
    Source *source = record_new_source(math_path, text);
    record_set_math(p, source);
    install_math_builtins(p);
    if (has_nul) reject_nul(p, source, nul_offset);
    parse(p, source);
}

HString helio_emit_source(HString path, bool internal) {
    const char *filename = h_path(path);
    active_overlays = NULL;
    active_overlay_count = 0;
#ifdef HELIO_HOSTED
    HArena *graph = compiler_graph_open();
    Program *program = record_new_record(REC_PROGRAM);
#else
    Program *program = record_new_record(REC_PROGRAM);
#endif
    record_set_internal(program, internal);
    bool has_nul = false;
    size_t nul_offset = 0;
    HString text = load_source_raw(program, filename, &has_nul, &nul_offset);
    Source *input = record_new_source(filename, text);
    record_set_input(program, input);
    init_program(program);
    if (has_nul) reject_nul(program, input, nul_offset);
    parse(program, input);
    parse_modules(program);
    parse_math(program);
    check(program);
    Buffer output = {0};
    generate(program, &output);
    HString result = h_string(output.data, output.len);
#ifdef HELIO_HOSTED
    compiler_graph_close(graph);
#endif
    return result;
}

static void release_request_runtime(HAllocation *saved_allocations, HArena *saved_arenas) {
    while (h_arenas && h_arenas != saved_arenas) h_arena_destroy(h_arenas);
    h_arenas = saved_arenas;
    while (h_allocations && h_allocations != saved_allocations) {
        HAllocation *allocation = h_allocations;
        h_allocations = allocation->next;
        free(allocation);
    }
    h_allocations = saved_allocations;
}

static void append_snapshot(HelioCheckResult *result, const char *path,
                            const char *text, size_t length) {
    if (!path) return;
    for (size_t i = 0; i < result->source_count; i++)
        if (strcmp(result->sources[i].path, path) == 0) return;
    HelioSourceSnapshot *sources = realloc(result->sources,
        (result->source_count + 1) * sizeof(*sources));
    if (!sources) h_fail("out of memory");
    result->sources = sources;
    HelioSourceSnapshot *entry = &result->sources[result->source_count++];
    entry->path = copy_text(path);
    entry->length = length;
    entry->text = copy_bytes(text ? text : "", length);
}

static void collect_sources(Program *program, HelioCheckResult *result) {
    for (Module *module = record_get_modules(program); module; module = record_get_next(module)) {
        const Source *source = record_get_source(module);
        const char *path = record_get_path(source);
        HString text = record_get_text(source);
        if (path) append_snapshot(result, path, text.data, text.len);
    }
    const Source *math = record_get_math(program);
    if (math) {
        HString text = record_get_text(math);
        if (text.data) append_snapshot(result, record_get_path(math), text.data, text.len);
    }
}

static void free_normalized_overlays(HelioOverlay *overlays, size_t count) {
    if (!overlays) return;
    for (size_t i = 0; i < count; i++) free((char *)overlays[i].path);
    free(overlays);
}

void helio_check_result_free(HelioCheckResult *result) {
    if (!result) return;
    free(result->diagnostic.path);
    free(result->diagnostic.rendered);
    free(result->diagnostic.message);
    free(result->host_message);
    for (size_t i = 0; i < result->source_count; i++) {
        free(result->sources[i].path);
        free(result->sources[i].text);
    }
    free(result->sources);
    memset(result, 0, sizeof(*result));
}

static int helio_check_source(const char *root_path, const HelioOverlay *overlays, size_t overlay_count,
                              bool require_entry, HelioCheckResult *result) {
    memset(result, 0, sizeof(*result));
    if (!root_path || !*root_path) {
        set_host_error(result, "helio check: missing source path");
        return result->status;
    }
    if (overlay_count && !overlays) {
        set_host_error(result, "invalid source overlay table");
        return result->status;
    }
    HelioOverlay *normalized = NULL;
    if (overlay_count) {
        normalized = calloc(overlay_count, sizeof(*normalized));
        if (!normalized) h_fail("out of memory");
        for (size_t i = 0; i < overlay_count; i++) {
            const HelioOverlay *item = &overlays[i];
            if (!item->path || !*item->path || (item->length && !item->text)) {
                free_normalized_overlays(normalized, i);
                set_host_error(result, "invalid source overlay");
                return result->status;
            }
            char *canonical = helio_canonical_path(item->path);
            if (!canonical) {
                free_normalized_overlays(normalized, i);
                set_host_error(result, "invalid source overlay path");
                return result->status;
            }
            for (size_t j = 0; j < i; j++) {
                if (strcmp(normalized[j].path, canonical) == 0) {
                    free(canonical);
                    free_normalized_overlays(normalized, i);
                    set_host_error(result, "duplicate source overlay");
                    return result->status;
                }
            }
            normalized[i].path = canonical;
            normalized[i].text = item->text;
            normalized[i].length = item->length;
        }
    }

    HAllocation *saved_allocations = h_allocations;
    HArena *saved_arenas = h_arenas;
#if defined(HELIO_RUNTIME_SHARED) || defined(HELIO_RUNTIME_DEFINE)
    HFailHook saved_hook = h_fail_hook;
    h_fail_hook = check_fail_hook;
#endif
#ifdef HELIO_HOSTED
    HArena *graph = compiler_graph_open();
#else
    HArena *graph = NULL;
#endif
    (void)graph;
    active_overlays = normalized;
    active_overlay_count = overlay_count;
    Program *program = record_new_record(REC_PROGRAM);
    HelioErrorTrap trap = {0};
    trap.trap_result = result;
    trap.outer = h_active_error_trap;
    h_active_error_trap = &trap;
    int jumped = setjmp(trap.env);
    if (jumped == 0) {
        bool has_nul = false;
        size_t nul_offset = 0;
        HString text = load_source_raw(program, root_path, &has_nul, &nul_offset);
        Source *input = record_new_source(root_path, text);
        record_set_input(program, input);
        init_program(program);
        if (has_nul) reject_nul(program, input, nul_offset);
        parse(program, input);
        parse_modules(program);
        parse_math(program);
        if (require_entry) check(program);
        else check_module(program);
        result->status = 0;
    } else if (result->status == 0) {
        result->status = 2;
        if (!result->host_message) result->host_message = copy_text("internal compiler failure");
    }
    if (program) collect_sources(program, result);
    h_compiler_reset_parser();
    h_compiler_reset_checker();
    h_active_error_trap = trap.outer;
#if defined(HELIO_RUNTIME_SHARED) || defined(HELIO_RUNTIME_DEFINE)
    h_fail_hook = saved_hook;
#endif
#ifdef HELIO_HOSTED
    if (graph) compiler_graph_close(graph);
#endif
    active_overlays = NULL;
    active_overlay_count = 0;
    release_request_runtime(saved_allocations, saved_arenas);
    free_normalized_overlays(normalized, overlay_count);
    return result->status;
}

int helio_check(const char *root_path, const HelioOverlay *overlays, size_t overlay_count,
                HelioCheckResult *result) {
    return helio_check_source(root_path, overlays, overlay_count, true, result);
}

int helio_check_module(const char *root_path, const HelioOverlay *overlays, size_t overlay_count,
                       HelioCheckResult *result) {
    return helio_check_source(root_path, overlays, overlay_count, false, result);
}

int64_t h_compiler_check_cli(HString path) {
    const char *filename = h_path(path);
    HelioCheckResult result;
    int status = helio_check(filename, NULL, 0, &result);
    if (status == 1) {
        if (result.diagnostic.rendered) {
            fputs(result.diagnostic.rendered, stderr);
            fputc('\n', stderr);
        } else if (result.diagnostic.message) {
            fprintf(stderr, "%s:1:1: error: %s\n\n^\n",
                    result.diagnostic.path ? result.diagnostic.path : filename,
                    result.diagnostic.message);
        }
        status = 1;
    } else if (status != 0) {
        if (result.host_message) {
            fputs(result.host_message, stderr);
            fputc('\n', stderr);
        } else {
            fprintf(stderr, "%s:1:1: error: cannot check source file\n\n^\n", filename);
        }
        status = 2;
    }
    helio_check_result_free(&result);
    return status;
}
