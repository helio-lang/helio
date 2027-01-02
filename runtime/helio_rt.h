#ifndef HELIO_RT_H
#define HELIO_RT_H

#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef __APPLE__
/* Darwin hides st_*timespec in struct stat when only _POSIX_C_SOURCE is set,
   so request the full Darwin declarations before including system headers. */
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif
#endif

#include <dirent.h>
#include <fcntl.h>
#include <inttypes.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    const char *data;
    size_t len;
} HString;

// These are private lowering results for the fallible text builtins.  The
// generated program immediately converts them to its concrete option[T].
typedef struct { bool ok; int64_t value; } HCheckedInt;
typedef struct { bool ok; HString value; } HCheckedString;
typedef struct { bool ok; double value; } HCheckedFloat;
// Private lowering result for recoverable whole-file operations.  The generated
// program converts it into the concrete tagged result and I/O error struct.
typedef struct {
    bool ok;
    bool flag;
    int64_t written;
    HString value;
    HString operation;
    HString kind;
    HString message;
    int64_t code;
} HIoResult;

typedef union HAllocation {
    union HAllocation *next;
    long double alignment;
    int64_t integer_alignment;
    void *pointer_alignment;
} HAllocation;

typedef struct HArena HArena;

typedef struct {
    char *data;
    size_t len, capacity;
} HBuffer;

/* User-visible byte buffers are arena-owned handles.  Replacement backing
   stores deliberately remain in their arena until its lexical exit. */
typedef struct {
    char *data;
    size_t len, capacity;
    HArena *arena;
} HByteBuffer;

typedef struct HArenaChunk {
    struct HArenaChunk *next;
    unsigned char *data;
    size_t used, capacity;
} HArenaChunk;

struct HArena {
    struct HArena *outer;
    struct HArena *newer;
    HArenaChunk *chunks;
    /* A consumed arena forwards future buffer growth to its new owner. */
    struct HArena *forward;
    /* Consumed arena records reclaimed when this owner is destroyed. */
    struct HArena *relocated;
};

typedef struct {
    const unsigned char *data;
    size_t len, stride;
    size_t capacity;
    HArena *arena;
} HView;

// Private lowering result for directory listings.  The generated program
// converts it into result[owned[string], io.IoError].
typedef struct {
    bool ok;
    HView entries;
    HString operation;
    HString kind;
    HString message;
    int64_t code;
} HDirResult;

// Private lowering result for file metadata queries.  The generated program
// converts it into result[io.FileMetadata, io.IoError].
typedef struct {
    bool ok;
    int64_t size;
    int64_t permissions;
    bool is_file;
    bool is_directory;
    int64_t modified_time_ms;
    int64_t accessed_time_ms;
    int64_t changed_time_ms;
    HString operation;
    HString kind;
    HString message;
    int64_t code;
} HMetadataResult;

// Private lowering result for public process launch.  The generated program
// converts it into result[process.ProcessStatus, process.ProcessError].
typedef struct {
    bool ok;
    int64_t exit_code;
    int64_t signal;
    HString operation;
    HString kind;
    HString message;
    int64_t code;
} HProcessResult;

#ifdef HELIO_PROFILE
/* Opt-in compiler memory/phase attribution.  Normal builds compile this block
   out entirely; profile builds compile emitted compiler C with
   -DHELIO_PROFILE and enable reports with HELIO_PROFILE=1. */
typedef struct {
    int in_codegen;
    int64_t frontend_global;
    int64_t codegen_global;
    int64_t frontend_allocs;
    int64_t codegen_allocs;
    int64_t source_buffers;
    int64_t emission_buffers;
    int64_t emission_output;
    int64_t emission_written;
    int64_t graph_arrays;
    int64_t graph_grows;
    int64_t handle_arrays;
    int64_t handle_grows;
    int64_t string_arrays;
    int64_t string_grows;
    int64_t string_copies;
    int64_t context_copies;
    int64_t context_live;
    int64_t context_peak;
    int64_t transient_live;
    int64_t transient_peak;
    int64_t transient_total;
    int64_t transient_chunks;
    int64_t arena_peak;
    HArena *context_arena;
} HProfile;

static HProfile h_prof;

static inline void h_prof_reset(void) {
    h_prof = (HProfile){0};
}

static inline void h_prof_set_context(HArena *arena) {
    h_prof.context_arena = arena;
}

static inline void h_prof_note_arena_chunk(HArena *arena, int64_t bytes) {
    if (arena && arena == h_prof.context_arena) {
        h_prof.context_live += bytes;
        if (h_prof.context_live > h_prof.context_peak) h_prof.context_peak = h_prof.context_live;
    } else {
        h_prof.transient_live += bytes;
        h_prof.transient_total += bytes;
        h_prof.transient_chunks += 1;
        if (h_prof.transient_live > h_prof.transient_peak)
            h_prof.transient_peak = h_prof.transient_live;
    }
    int64_t total = h_prof.context_live + h_prof.transient_live;
    if (total > h_prof.arena_peak) h_prof.arena_peak = total;
}

static inline void h_prof_release_arena_chunk(HArena *arena, int64_t bytes) {
    if (arena && arena == h_prof.context_arena) h_prof.context_live -= bytes;
    else h_prof.transient_live -= bytes;
}

static inline void h_prof_note_global(int64_t bytes) {
    if (h_prof.in_codegen) {
        h_prof.codegen_global += bytes;
        h_prof.codegen_allocs += 1;
    } else {
        h_prof.frontend_global += bytes;
        h_prof.frontend_allocs += 1;
    }
}

static inline void h_prof_note_source(int64_t bytes) { h_prof.source_buffers += bytes; }
static inline void h_prof_codegen_begin(void) { h_prof.in_codegen = 1; }
static inline void h_prof_note_emission_growth(int64_t bytes) { h_prof.emission_buffers += bytes; }
static inline void h_prof_note_emission_written(int64_t bytes) { h_prof.emission_written += bytes; }
static inline void h_prof_note_emission_output(int64_t bytes) { h_prof.emission_output += bytes; }
static inline void h_prof_note_graph(int64_t bytes) { h_prof.graph_arrays += bytes; }
static inline void h_prof_note_graph_grow(int64_t old_bytes, int64_t new_bytes) {
    (void)old_bytes;
    h_prof.graph_arrays += new_bytes;
    h_prof.graph_grows += 1;
}
static inline void h_prof_note_handle_init(int64_t bytes) { h_prof.handle_arrays += bytes; }
static inline void h_prof_note_handle_grow(int64_t old_bytes, int64_t new_bytes) {
    (void)old_bytes;
    h_prof.handle_arrays += new_bytes;
    h_prof.handle_grows += 1;
}
static inline void h_prof_note_string_init(int64_t bytes) { h_prof.string_arrays += bytes; }
static inline void h_prof_note_string_grow(int64_t old_bytes, int64_t new_bytes) {
    (void)old_bytes;
    h_prof.string_arrays += new_bytes;
    h_prof.string_grows += 1;
}
static inline void h_prof_note_string_copy(int64_t bytes) { h_prof.string_copies += bytes; }
static inline void h_prof_note_result_copy(HArena *destination, int64_t bytes) {
    if (destination && destination == h_prof.context_arena) h_prof.context_copies += bytes;
}
static inline void h_prof_note_context_init(HView graph, HView strings, HView handles) {
    h_prof_note_graph((int64_t)(graph.len * graph.stride));
    h_prof_note_handle_init((int64_t)(handles.len * handles.stride));
    h_prof_note_string_init((int64_t)(strings.len * strings.stride));
}

static inline int64_t h_prof_arena_bytes(HArena *arena) {
    int64_t total = 0;
    if (!arena) return 0;
    for (HArenaChunk *chunk = arena->chunks; chunk; chunk = chunk->next)
        total += (int64_t)chunk->capacity;
    return total;
}

static inline void h_prof_report(HView graph, HView strings, HView handles, HArena *arena) {
    const char *enabled = getenv("HELIO_PROFILE");
    if (!enabled || !*enabled) return;
    int64_t graph_current = (int64_t)(graph.len * graph.stride);
    int64_t string_current = (int64_t)(strings.len * strings.stride);
    int64_t handle_current = (int64_t)(handles.len * handles.stride);
    int64_t graph_used = 0, string_count = 0;
    if (graph.data && graph.stride >= sizeof(int64_t)) {
        const int64_t *header = (const int64_t *)(const void *)graph.data;
        graph_used = header[0];
        string_count = header[1];
    }
    int64_t handle_count = 0, handle_capacity = 0, handle_slots = 0;
    if (handles.data && handles.stride >= sizeof(int64_t)) {
        const int64_t *header = (const int64_t *)(const void *)handles.data;
        handle_count = header[1];
        handle_capacity = header[2];
        handle_slots = header[3];
    }
    int64_t context_retained = h_prof_arena_bytes(arena);
    int64_t global_total = h_prof.frontend_global + h_prof.codegen_global;
    int64_t source_other = h_prof.frontend_global - h_prof.source_buffers;
    if (source_other < 0) source_other = 0;
    int64_t codegen_other = h_prof.codegen_global - h_prof.emission_buffers -
                            h_prof.emission_output;
    if (codegen_other < 0) codegen_other = 0;
    int64_t accounted_context = h_prof.graph_arrays + h_prof.handle_arrays +
                                h_prof.string_arrays + h_prof.string_copies +
                                h_prof.context_copies;
    int64_t other_context = context_retained - accounted_context;
    if (other_context < 0) other_context = 0;
    fprintf(stderr,
            "helio-profile: memory global_total=%" PRId64 " payload_allocs=%" PRId64
            " frontend=%" PRId64 " codegen=%" PRId64 " source_buffers=%" PRId64
            " frontend_other=%" PRId64 " emission_buffers=%" PRId64
            " emission_output=%" PRId64 " codegen_other=%" PRId64 "\n",
            global_total, h_prof.frontend_allocs + h_prof.codegen_allocs,
            h_prof.frontend_global, h_prof.codegen_global, h_prof.source_buffers,
            source_other, h_prof.emission_buffers, h_prof.emission_output, codegen_other);
    fprintf(stderr,
            "helio-profile: graph arrays_allocated=%" PRId64 " current=%" PRId64
            " used_ints=%" PRId64 " capacity_ints=%" PRId64 " grows=%" PRId64 "\n",
            h_prof.graph_arrays, graph_current, graph_used, (int64_t)graph.len,
            h_prof.graph_grows);
    fprintf(stderr,
            "helio-profile: handles arrays_allocated=%" PRId64 " current=%" PRId64
            " count=%" PRId64 " capacity=%" PRId64 " slots=%" PRId64 " grows=%" PRId64 "\n",
            h_prof.handle_arrays, handle_current, handle_count, handle_capacity,
            handle_slots, h_prof.handle_grows);
    fprintf(stderr,
            "helio-profile: strings table_arrays=%" PRId64 " current=%" PRId64
            " entries=%" PRId64 " capacity=%" PRId64 " grows=%" PRId64
            " copied_bytes=%" PRId64 " owned_copied_bytes=%" PRId64 "\n",
            h_prof.string_arrays, string_current, string_count, (int64_t)strings.len,
            h_prof.string_grows, h_prof.string_copies, h_prof.context_copies);
    fprintf(stderr,
            "helio-profile: arena context_retained=%" PRId64 " context_peak=%" PRId64
            " transient_peak=%" PRId64 " transient_total=%" PRId64
            " transient_chunks=%" PRId64 " total_peak=%" PRId64 " other_context=%" PRId64
            "\n",
            context_retained, h_prof.context_peak, h_prof.transient_peak,
            h_prof.transient_total, h_prof.transient_chunks, h_prof.arena_peak,
            other_context);
    fprintf(stderr,
            "helio-profile: totals allocated_peak_approx=%" PRId64
            " emission_written=%" PRId64 "\n",
            global_total + h_prof.arena_peak, h_prof.emission_written);
}
#endif

typedef struct HFileStream {
    struct HFileStream *next;
    FILE *file;
    int64_t id;
    bool readable, writable, closed;
} HFileStream;

// Public `io.Stream` handles lower to HStream pointers.  The runtime keeps
// closed records until process exit so misuse diagnostics cannot read freed
// memory and repeated cleanup is detected instead of silently ignored.
typedef HFileStream HStream;

typedef struct {
    bool ok;
    HFileStream *stream;
    HCheckedString line;
    int64_t written;
    HString operation, kind, message;
    int64_t code;
} HStreamStatus;

typedef void (*HFailHook)(const char *message);

#if defined(HELIO_RUNTIME_DEFINE)
HAllocation *h_allocations;
HArena *h_arenas;
int h_argc;
char **h_argv;
HFileStream *h_file_streams;
int64_t h_next_file_stream;
HFailHook h_fail_hook;
#elif defined(HELIO_RUNTIME_SHARED)
extern HAllocation *h_allocations;
extern HArena *h_arenas;
extern int h_argc;
extern char **h_argv;
extern HFileStream *h_file_streams;
extern int64_t h_next_file_stream;
extern HFailHook h_fail_hook;
#else
static HAllocation *h_allocations;
static HArena *h_arenas;
static int h_argc;
static char **h_argv;
static HFileStream *h_file_streams;
static int64_t h_next_file_stream;
static HFailHook h_fail_hook;
#endif

static inline void h_fail(const char *message) {
    if (h_fail_hook) h_fail_hook(message);
    fprintf(stderr, "%s\n", message);
    exit(1);
}

static inline HArena *h_arena_init(void) {
    HArena *arena = malloc(sizeof(*arena));
    if (!arena) h_fail("out of memory");
    *arena = (HArena){.outer = h_arenas};
    if (h_arenas) h_arenas->newer = arena;
    h_arenas = arena;
    return arena;
}

static inline void h_arena_reset(HArena *arena) {
    while (arena->chunks) {
        HArenaChunk *chunk = arena->chunks;
        arena->chunks = chunk->next;
#ifdef HELIO_PROFILE
        h_prof_release_arena_chunk(arena, (int64_t)chunk->capacity);
#endif
        free(chunk->data);
        free(chunk);
    }
}

static inline HArena *h_arena_take(HArena **slot) {
    HArena *owner = *slot;
    *slot = NULL;
    return owner;
}

/* Creation order is independent of lexical nesting and ownership transfers. */
static inline void h_arena_unlink(HArena *arena) {
    if (arena->newer) arena->newer->outer = arena->outer;
    else h_arenas = arena->outer;
    if (arena->outer) arena->outer->newer = arena->newer;
    arena->outer = arena->newer = NULL;
}

static inline void h_arena_destroy(HArena *arena) {
    if (!arena) return;
    h_arena_unlink(arena);
    h_arena_reset(arena);
    while (arena->relocated) {
        HArena *relocated = arena->relocated;
        arena->relocated = relocated->relocated;
        free(relocated);
    }
    free(arena);
}

/* Promote an active inner arena into its enclosing owner. Chunks are linked,
   never copied, so existing owned handles and views keep stable addresses. */
static inline void h_arena_relocate(HArena *source, HArena *destination) {
    if (!source || !destination || source == destination || source->forward || destination->forward)
        h_fail("invalid arena relocation");
    if (source->chunks) {
        HArenaChunk *tail = source->chunks;
        while (tail->next) tail = tail->next;
        tail->next = destination->chunks;
        destination->chunks = source->chunks;
        source->chunks = NULL;
    }
    HArena *tail = source;
    while (tail->relocated) tail = tail->relocated;
    tail->relocated = destination->relocated;
    destination->relocated = source;
    source->forward = destination;
    h_arena_unlink(source);
}

// malloc aligns the chunk base for C99 object types. alignment is an
// offset multiple that preserves the alignment required by the object.
static inline void *h_arena_alloc(HArena *arena, size_t size, size_t alignment) {
    while (arena->forward) arena = arena->forward;
    HArenaChunk *chunk = arena->chunks;
    if (!size || !alignment) h_fail("internal error: invalid arena allocation");
    if (chunk) {
        size_t remainder = chunk->used % alignment;
        size_t padding = remainder ? alignment - remainder : 0;
        size_t available = chunk->capacity - chunk->used;
        if (padding <= available && size <= available - padding) {
            size_t offset = chunk->used + padding;
            chunk->used = offset + size;
            return chunk->data + offset;
        }
    }

    size_t capacity = size < 4096 ? 4096 : size;
    chunk = malloc(sizeof(*chunk));
    if (!chunk) h_fail("out of memory");
    unsigned char *data = malloc(capacity);
    if (!data) {
        free(chunk);
        h_fail("out of memory");
    }
    *chunk = (HArenaChunk){arena->chunks, data, size, capacity};
    arena->chunks = chunk;
#ifdef HELIO_PROFILE
    h_prof_note_arena_chunk(arena, (int64_t)capacity);
#endif
    return data;
}

static inline HView h_arena_fill(HArena *arena, int64_t count, const void *initial,
                                 size_t stride, const char *message) {
    if (count < 0 || !stride || (uint64_t)count > SIZE_MAX / stride) h_fail(message);
    if (!count) return (HView){NULL, 0, stride, 0, arena};
    // An element's size preserves its alignment, just as it does in an array.
    unsigned char *data = h_arena_alloc(arena, (size_t)count * stride, stride);
    for (size_t i = 0; i < (size_t)count; i++) memcpy(data + i * stride, initial, stride);
    return (HView){data, (size_t)count, stride, (size_t)count, arena};
}

static inline void h_array_push(HView *array, const void *item, const char *message) {
    if (array->len == array->capacity) {
        size_t limit = SIZE_MAX / array->stride;
        if (limit > INT64_MAX) limit = INT64_MAX;
        if (array->len >= limit) h_fail(message);
        size_t capacity = array->len ? array->len : 1;
        if (array->len) capacity = capacity > limit / 2 ? limit : capacity * 2;
        unsigned char *data = h_arena_alloc(array->arena, capacity * array->stride, array->stride);
        // Existing slices retain their old allocation until arena teardown.
        if (array->len) memcpy(data, array->data, array->len * array->stride);
        array->data = data;
        array->capacity = capacity;
    }
    memcpy((unsigned char *)array->data + array->len * array->stride, item, array->stride);
    array->len++;
}

static inline void h_array_pop(HView *array, void *result, const char *message) {
    if (!array->len) h_fail(message);
    array->len--;
    memcpy(result, array->data + array->len * array->stride, array->stride);
}

static inline HView h_view_slice(HView view, int64_t start, int64_t end, const char *message) {
    if (start < 0 || end < start || (uint64_t)end > view.len) h_fail(message);
    if (start) view.data += (size_t)start * view.stride;
    view.len = (size_t)(end - start);
    return view;
}

static inline const unsigned char *h_view_at(HView view, int64_t index, const char *message) {
    if (index < 0 || (uint64_t)index >= view.len) h_fail(message);
    return view.data + (size_t)index * view.stride;
}

static inline void h_view_read(HView view, int64_t index, void *result, const char *message) {
    memcpy(result, h_view_at(view, index, message), view.stride);
}

// Only checked owned-buffer writes use this address. The backing arena is mutable.
static inline void *h_owned_at(HView owned, int64_t index, const char *message) {
    return (void *)h_view_at(owned, index, message);
}

static inline void h_cleanup(void) {
    while (h_arenas) h_arena_destroy(h_arenas);
    while (h_file_streams) {
        HFileStream *stream = h_file_streams;
        h_file_streams = stream->next;
        if (!stream->closed && stream->file) fclose(stream->file);
        free(stream);
    }
    while (h_allocations) {
        HAllocation *allocation = h_allocations;
        h_allocations = allocation->next;
        free(allocation);
    }
}

static inline void h_start(int argc, char **argv) {
    h_argc = argc;
    h_argv = argv;
    if (atexit(h_cleanup) != 0) h_fail("cannot register runtime cleanup");
}

static inline HString h_string(const char *data, size_t len) {
    return (HString){data, len};
}

/* Deterministic map-key hashing for supported scalar and string keys.
   The SplitMix64 finalizer and FNV-1a byte loop wrap modulo 2^64 and are
   identical on every host and across compiler stages. */
static inline uint64_t h_hash_key_mix(uint64_t value) {
    value += UINT64_C(0x9e3779b97f4a7c15);
    value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31);
}

/* Map unsigned 64-bit hash bits to the signed int bit pattern without an
   implementation-defined out-of-range cast, including on non-two's-complement
   hosts: bits above INT64_MAX map to the negative value -1 - (UINT64_MAX - bits). */
static inline int64_t h_hash_key_from_bits(uint64_t bits) {
    if (bits <= (uint64_t)INT64_MAX) return (int64_t)bits;
    return -1 - (int64_t)(UINT64_MAX - bits);
}

static inline int64_t h_hash_key_int(int64_t value) {
    return h_hash_key_from_bits(h_hash_key_mix((uint64_t)value));
}

static inline int64_t h_hash_key_string(HString value) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < value.len; i++) {
        hash ^= (uint64_t)(unsigned char)value.data[i];
        hash *= UINT64_C(1099511628211);
    }
    return h_hash_key_from_bits(h_hash_key_mix(hash));
}

static inline char *h_allocate(size_t len) {
    if (len > SIZE_MAX - sizeof(HAllocation) - 1) h_fail("string too large");
    HAllocation *allocation = malloc(sizeof(*allocation) + len + 1);
    if (!allocation) h_fail("out of memory");
    allocation->next = h_allocations;
    h_allocations = allocation;
    char *data = (char *)(allocation + 1);
    data[len] = '\0';
#ifdef HELIO_PROFILE
    h_prof_note_global((int64_t)(sizeof(*allocation) + len + 1));
#endif
    return data;
}

static inline int64_t h_text_size(HString text) {
    if (text.len > INT64_MAX) h_fail("string too large");
    return (int64_t)text.len;
}

static inline int64_t h_text_byte(HString text, int64_t index) {
    if (index < 0 || (uint64_t)index >= text.len) h_fail("string byte index out of bounds");
    return (unsigned char)text.data[index];
}

// A byte slice borrows the source allocation and need not end in a NUL.
static inline HString h_text_slice(HString text, int64_t start, int64_t end) {
    if (start < 0 || end < start || (uint64_t)end > text.len)
        h_fail("string slice out of bounds");
    return h_string(text.data + start, (size_t)(end - start));
}

static inline HCheckedInt h_text_byte_checked(HString text, int64_t index) {
    if (index < 0 || (uint64_t)index >= text.len) return (HCheckedInt){false, 0};
    return (HCheckedInt){true, (unsigned char)text.data[index]};
}

static inline HCheckedString h_text_slice_checked(HString text, int64_t start, int64_t end) {
    if (start < 0 || end < start || (uint64_t)end > text.len)
        return (HCheckedString){false, h_string("", 0)};
    return (HCheckedString){true, h_string(text.data + start, (size_t)(end - start))};
}

// Numeric text is deliberately strict: no whitespace, prefixes, or trailing
// bytes are accepted.  Copying gives strto* a NUL terminator even for slices.
static inline bool h_text_is_decimal(HString text) {
    if (!text.len) return false;
    size_t i = 0;
    if (text.data[i] == '+' || text.data[i] == '-') {
        if (++i == text.len) return false;
    }
    for (; i < text.len; i++)
        if (text.data[i] < '0' || text.data[i] > '9') return false;
    return true;
}

static inline HCheckedInt h_parse_int(HString text) {
    if (!h_text_is_decimal(text)) return (HCheckedInt){false, 0};
    char *terminated = h_allocate(text.len);
    memcpy(terminated, text.data, text.len);
    errno = 0;
    char *end = NULL;
    intmax_t value = strtoimax(terminated, &end, 10);
    if (errno == ERANGE || end != terminated + text.len || value < INT64_MIN || value > INT64_MAX)
        return (HCheckedInt){false, 0};
    return (HCheckedInt){true, (int64_t)value};
}

static inline bool h_text_is_decimal_float(HString text) {
    if (!text.len) return false;
    size_t i = 0;
    if (text.data[i] == '+' || text.data[i] == '-') {
        if (++i == text.len) return false;
    }
    size_t digits = 0;
    while (i < text.len && text.data[i] >= '0' && text.data[i] <= '9') {
        i++;
        digits++;
    }
    if (i < text.len && text.data[i] == '.') {
        i++;
        while (i < text.len && text.data[i] >= '0' && text.data[i] <= '9') {
            i++;
            digits++;
        }
    }
    if (!digits) return false;
    if (i < text.len && (text.data[i] == 'e' || text.data[i] == 'E')) {
        i++;
        if (i < text.len && (text.data[i] == '+' || text.data[i] == '-')) i++;
        size_t exponent = 0;
        while (i < text.len && text.data[i] >= '0' && text.data[i] <= '9') {
            i++;
            exponent++;
        }
        if (!exponent) return false;
    }
    return i == text.len;
}

static inline HCheckedFloat h_parse_float(HString text) {
    if (!h_text_is_decimal_float(text))
        return (HCheckedFloat){false, 0.0};
    char *terminated = h_allocate(text.len);
    memcpy(terminated, text.data, text.len);
    errno = 0;
    char *end = NULL;
    double value = strtod(terminated, &end);
    if (end == terminated || end != terminated + text.len || errno == ERANGE || !isfinite(value))
        return (HCheckedFloat){false, 0.0};
    return (HCheckedFloat){true, value};
}

/* Compiler literal validation needs the converted value and ERANGE result
   separately so nonzero subnormal results remain valid.  Copy the bounded
   token span because strtod has no length-taking C99 variant. */
enum {
    H_FLOAT_LITERAL_FINITE = 1,
    H_FLOAT_LITERAL_ERANGE = 2,
    H_FLOAT_LITERAL_NONZERO = 4
};

typedef struct {
    double value;
    int64_t flags;
} HFloatLiteral;

static inline HFloatLiteral h_parse_float_literal(HString text) {
    char local[64];
    char *terminated = local;
    if (text.len >= sizeof(local)) {
        if (text.len == SIZE_MAX) h_fail("float literal too long");
        terminated = malloc(text.len + 1);
        if (!terminated) h_fail("out of memory");
    }
    if (text.len) memcpy(terminated, text.data, text.len);
    terminated[text.len] = '\0';
    errno = 0;
    double value = strtod(terminated, NULL);
    int64_t flags = 0;
    if (isfinite(value)) flags |= H_FLOAT_LITERAL_FINITE;
    if (errno == ERANGE) flags |= H_FLOAT_LITERAL_ERANGE;
    if (value != 0.0) flags |= H_FLOAT_LITERAL_NONZERO;
    if (terminated != local) free(terminated);
    return (HFloatLiteral){value, flags};
}

static inline double h_float_literal_value(HString text) {
    return h_parse_float_literal(text).value;
}

static inline int64_t h_float_literal_flags(HString text) {
    return h_parse_float_literal(text).flags;
}

static inline char *h_text_storage(HArena *arena, size_t len) {
    if (!arena) return h_allocate(len);
    if (len == SIZE_MAX) h_fail("string too large");
    char *data = h_arena_alloc(arena, len + 1, 1);
    data[len] = 0;
    return data;
}

/* A NULL result destination requests the process lifetime for retained data. */
static inline HString h_result_copy(HArena *destination, HString value) {
    if (!value.len) return h_string("", 0);
    char *data = h_text_storage(destination, value.len);
    memcpy(data, value.data, value.len);
#ifdef HELIO_PROFILE
    h_prof_note_result_copy(destination, (int64_t)value.len + 1);
#endif
    return h_string(data, value.len);
}

static inline void h_buffer_reserve_in(HArena *arena, HBuffer *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->len) h_fail("buffer too large");
    size_t needed = buffer->len + extra;
    if (needed <= buffer->capacity) return;
    size_t capacity = buffer->capacity ? buffer->capacity : 64;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    char *data = h_text_storage(arena, capacity);
    if (buffer->len) memcpy(data, buffer->data, buffer->len);
    buffer->data = data;
    buffer->capacity = capacity;
}

static inline void h_buffer_reserve(HBuffer *buffer, size_t extra) {
    h_buffer_reserve_in(NULL, buffer, extra);
}

static inline void h_buffer_push(HBuffer *buffer, const void *data, size_t len) {
    h_buffer_reserve(buffer, len);
    if (len) memcpy(buffer->data + buffer->len, data, len);
    buffer->len += len;
}

static inline HByteBuffer *h_byte_buffer(HView handle) {
    if (handle.len != 1 || handle.stride != sizeof(HByteBuffer) || !handle.data)
        h_fail("invalid buffer handle");
    return (HByteBuffer *)(void *)handle.data;
}

static inline void h_byte_buffer_reserve(HByteBuffer *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->len) h_fail("buffer length overflow");
    size_t needed = buffer->len + extra;
    if (needed <= buffer->capacity) return;
    size_t capacity = buffer->capacity ? buffer->capacity : 64;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) { capacity = needed; break; }
        capacity *= 2;
    }
    char *data = h_arena_alloc(buffer->arena, capacity, 1);
    if (buffer->len) memcpy(data, buffer->data, buffer->len);
    buffer->data = data;
    buffer->capacity = capacity;
}

static inline HView h_buffer_with_capacity(HArena *arena, int64_t capacity) {
    if (!arena) h_fail("invalid buffer arena");
    if (capacity < 0 || (uint64_t)capacity > SIZE_MAX) h_fail("invalid buffer capacity");
    HByteBuffer *buffer = h_arena_alloc(arena, sizeof(*buffer), sizeof(*buffer));
    *buffer = (HByteBuffer){NULL, 0, 0, arena};
    if (capacity) {
        buffer->data = h_arena_alloc(arena, (size_t)capacity, 1);
        buffer->capacity = (size_t)capacity;
    }
    return (HView){.data = (const unsigned char *)buffer, .len = 1, .stride = sizeof(*buffer)};
}

static inline HView h_buffer_new(HArena *arena) { return h_buffer_with_capacity(arena, 0); }
static inline int64_t h_buffer_len(HView handle) {
    HByteBuffer *buffer = h_byte_buffer(handle);
    if (buffer->len > INT64_MAX) h_fail("buffer length overflow");
    return (int64_t)buffer->len;
}
static inline int64_t h_buffer_capacity(HView handle) {
    HByteBuffer *buffer = h_byte_buffer(handle);
    if (buffer->capacity > INT64_MAX) h_fail("buffer capacity overflow");
    return (int64_t)buffer->capacity;
}
static inline void h_buffer_clear(HView handle) { h_byte_buffer(handle)->len = 0; }
static inline int64_t h_buffer_pop(HView handle) {
    HByteBuffer *buffer = h_byte_buffer(handle);
    if (!buffer->len) h_fail("cannot pop an empty buffer");
    return (unsigned char)buffer->data[--buffer->len];
}
static inline void h_buffer_push_byte(HView handle, int64_t byte) {
    if (byte < 0 || byte > 255) h_fail("buffer byte must be in 0..255");
    HByteBuffer *buffer = h_byte_buffer(handle);
    h_byte_buffer_reserve(buffer, 1);
    buffer->data[buffer->len++] = (char)byte;
}
static inline void h_buffer_append_text(HView handle, HString text) {
    HByteBuffer *buffer = h_byte_buffer(handle);
    h_byte_buffer_reserve(buffer, text.len);
    if (text.len) memcpy(buffer->data + buffer->len, text.data, text.len);
    buffer->len += text.len;
}
/* This is a copy into the runtime's immutable string allocation domain, so it
   stays valid after later buffer mutations and after its arena is destroyed. */
static inline HString h_buffer_string_in(HArena *arena, HView handle) {
    HByteBuffer *buffer = h_byte_buffer(handle);
    char *copy = h_text_storage(arena, buffer->len);
    if (buffer->len) memcpy(copy, buffer->data, buffer->len);
    return h_string(copy, buffer->len);
}

static inline HString h_buffer_string(HView handle) { return h_buffer_string_in(NULL, handle); }

/* Typed map storage. Keys are normalized to a signed 64-bit scalar or an
   HString snapshot owned by the map arena; values keep their concrete C bytes
   with active text copied into the map arena by generated code. Dense ordered
   entry arrays define iteration order while the open-addressed slot table only
   locates entries. Hash collisions and rehashing always resolve through key
   equality. */
typedef struct {
    HArena *arena;
    HView keys;
    HView values;
    int64_t *slots;
    size_t slot_capacity;
    int key_string;
} HMap;

static inline HMap *h_map_object(HView handle) {
    if (handle.len != 1 || handle.stride != sizeof(HMap) || !handle.data)
        h_fail("invalid map handle");
    HMap *map = (HMap *)(void *)handle.data;
    if (!map->arena || !map->keys.stride || !map->values.stride)
        h_fail("invalid map handle");
    return map;
}

static inline HArena *h_map_arena(HView handle) { return h_map_object(handle)->arena; }

static inline HView h_map_new(HArena *arena, size_t value_size, int key_string) {
    if (!arena || !value_size) h_fail("invalid map arena");
    HMap *map = h_arena_alloc(arena, sizeof(*map), sizeof(*map));
    *map = (HMap){
        arena,
        (HView){NULL, 0, key_string ? sizeof(HString) : sizeof(int64_t), 0, arena},
        (HView){NULL, 0, value_size, 0, arena},
        NULL,
        0,
        key_string != 0
    };
    return (HView){.data = (const unsigned char *)map, .len = 1,
                   .stride = sizeof(*map), .arena = arena};
}

static inline uint64_t h_map_key_hash_bits(int key_string, const void *key) {
    if (key_string) {
        HString text;
        memcpy(&text, key, sizeof(text));
        return (uint64_t)h_hash_key_string(text);
    }
    int64_t value;
    memcpy(&value, key, sizeof(value));
    return (uint64_t)h_hash_key_int(value);
}

static inline bool h_map_key_equals(int key_string, const void *left, const void *right) {
    if (key_string) {
        HString a, b;
        memcpy(&a, left, sizeof(a));
        memcpy(&b, right, sizeof(b));
        return a.len == b.len && (a.len == 0 || memcmp(a.data, b.data, a.len) == 0);
    }
    int64_t a, b;
    memcpy(&a, left, sizeof(a));
    memcpy(&b, right, sizeof(b));
    return a == b;
}

static inline void h_map_insert_slot(HMap *map, int64_t *slots, size_t capacity,
                                     const void *key, size_t index) {
    uint64_t bits = h_map_key_hash_bits(map->key_string, key);
    size_t pos = (size_t)(bits % (uint64_t)capacity);
    while (slots[pos]) {
        pos = pos + 1 == capacity ? 0 : pos + 1;
    }
    slots[pos] = (int64_t)(index + 1);
}

static inline void h_map_rebuild_slots(HMap *map, size_t capacity) {
    if (capacity < 8) capacity = 8;
    if (capacity > SIZE_MAX / sizeof(int64_t)) h_fail("map too large");
    int64_t *slots = h_arena_alloc(map->arena, capacity * sizeof(int64_t), sizeof(int64_t));
    memset(slots, 0, capacity * sizeof(int64_t));
    for (size_t i = 0; i < map->keys.len; i++) {
        h_map_insert_slot(map, slots, capacity,
                          map->keys.data + i * map->keys.stride, i);
    }
    map->slots = slots;
    map->slot_capacity = capacity;
}

static inline bool h_map_lookup(HMap *map, const void *key,
                                size_t *entry_out, size_t *slot_out) {
    if (slot_out) *slot_out = 0;
    if (!map->slot_capacity) return false;
    uint64_t bits = h_map_key_hash_bits(map->key_string, key);
    size_t pos = (size_t)(bits % (uint64_t)map->slot_capacity);
    for (size_t probe = 0; probe < map->slot_capacity; probe++) {
        int64_t marker = map->slots[pos];
        if (!marker) {
            if (slot_out) *slot_out = pos;
            return false;
        }
        size_t index = (size_t)(marker - 1);
        if (index < map->keys.len &&
            h_map_key_equals(map->key_string,
                             map->keys.data + index * map->keys.stride, key)) {
            if (entry_out) *entry_out = index;
            if (slot_out) *slot_out = pos;
            return true;
        }
        pos = pos + 1 == map->slot_capacity ? 0 : pos + 1;
    }
    return false;
}

static inline void h_map_reserve_one(HMap *map) {
    if (map->keys.len >= (size_t)INT64_MAX) h_fail("map too large");
    size_t needed = map->keys.len + 1;
    if (map->slot_capacity && needed <= map->slot_capacity / 2) return;
    size_t capacity = map->slot_capacity ? map->slot_capacity : 8;
    if (capacity < 8) capacity = 8;
    while (needed > capacity / 2) {
        if (capacity > SIZE_MAX / 2) h_fail("map too large");
        capacity *= 2;
    }
    h_map_rebuild_slots(map, capacity);
}

static inline int64_t h_map_len(HView handle) {
    HMap *map = h_map_object(handle);
    if (map->keys.len > (size_t)INT64_MAX) h_fail("map length overflow");
    return (int64_t)map->keys.len;
}

static inline bool h_map_contains(HView handle, const void *key) {
    HMap *map = h_map_object(handle);
    return h_map_lookup(map, key, NULL, NULL);
}

static inline bool h_map_get(HView handle, const void *key, void *out) {
    HMap *map = h_map_object(handle);
    size_t entry = 0;
    if (!h_map_lookup(map, key, &entry, NULL)) return false;
    memcpy(out, map->values.data + entry * map->values.stride, map->values.stride);
    return true;
}

static inline bool h_map_set(HView handle, const void *key, const void *value) {
    HMap *map = h_map_object(handle);
    size_t entry = 0;
    size_t slot = 0;
    if (h_map_lookup(map, key, &entry, &slot)) {
        memcpy((unsigned char *)map->values.data + entry * map->values.stride,
               value, map->values.stride);
        return false;
    }
    h_map_reserve_one(map);
    uint64_t bits = h_map_key_hash_bits(map->key_string, key);
    size_t pos = (size_t)(bits % (uint64_t)map->slot_capacity);
    while (map->slots[pos]) pos = pos + 1 == map->slot_capacity ? 0 : pos + 1;
    if (map->key_string) {
        HString source;
        memcpy(&source, key, sizeof(source));
        char *data = h_text_storage(map->arena, source.len);
        if (source.len) memcpy(data, source.data, source.len);
        HString stored = h_string(data, source.len);
        h_array_push(&map->keys, &stored, "map key capacity overflow");
    } else {
        h_array_push(&map->keys, key, "map key capacity overflow");
    }
    h_array_push(&map->values, value, "map value capacity overflow");
    size_t index = map->keys.len - 1;
    map->slots[pos] = (int64_t)(index + 1);
    return true;
}

static inline bool h_map_remove(HView handle, const void *key) {
    HMap *map = h_map_object(handle);
    size_t entry = 0;
    if (!h_map_lookup(map, key, &entry, NULL)) return false;
    size_t tail = map->keys.len - entry - 1;
    size_t key_size = map->keys.stride;
    size_t value_size = map->values.stride;
    if (tail) {
        memmove((unsigned char *)map->keys.data + entry * key_size,
                map->keys.data + (entry + 1) * key_size, tail * key_size);
        memmove((unsigned char *)map->values.data + entry * value_size,
                map->values.data + (entry + 1) * value_size, tail * value_size);
    }
    map->keys.len--;
    map->values.len--;
    if (map->slot_capacity) {
        memset(map->slots, 0, map->slot_capacity * sizeof(int64_t));
        for (size_t i = 0; i < map->keys.len; i++) {
            h_map_insert_slot(map, map->slots, map->slot_capacity,
                              map->keys.data + i * map->keys.stride, i);
        }
    }
    return true;
}

static inline void h_map_clear(HView handle) {
    HMap *map = h_map_object(handle);
    map->keys.len = 0;
    map->values.len = 0;
    if (map->slot_capacity)
        memset(map->slots, 0, map->slot_capacity * sizeof(int64_t));
}

static inline HView h_map_snapshot_alloc(HArena *arena, int64_t count, size_t stride,
                                         const char *message) {
    if (!arena) h_fail("invalid map snapshot arena");
    if (count < 0 || !stride || (uint64_t)count > SIZE_MAX / stride) h_fail(message);
    if (!count) return (HView){NULL, 0, stride, 0, arena};
    unsigned char *data = h_arena_alloc(arena, (size_t)count * stride, stride);
    return (HView){data, (size_t)count, stride, (size_t)count, arena};
}

static inline int64_t h_map_scalar_key_at(HView handle, int64_t index) {
    HMap *map = h_map_object(handle);
    if (map->key_string || index < 0 || (uint64_t)index >= map->keys.len)
        h_fail("map key index out of bounds");
    int64_t value;
    memcpy(&value, map->keys.data + (size_t)index * map->keys.stride, sizeof(value));
    return value;
}

static inline HString h_map_string_key_at(HView handle, int64_t index) {
    HMap *map = h_map_object(handle);
    if (!map->key_string || index < 0 || (uint64_t)index >= map->keys.len)
        h_fail("map key index out of bounds");
    HString value;
    memcpy(&value, map->keys.data + (size_t)index * map->keys.stride, sizeof(value));
    return value;
}

static inline void h_map_value_at(HView handle, int64_t index, void *out) {
    HMap *map = h_map_object(handle);
    if (index < 0 || (uint64_t)index >= map->values.len)
        h_fail("map value index out of bounds");
    memcpy(out, map->values.data + (size_t)index * map->values.stride,
           map->values.stride);
}

/* Typed sets reuse the HMap dense ordered key array and open-addressed slot
   index, storing a one-word membership marker in the value column. Set
   operations therefore inherit map hashing, equality, copy-on-insert string
   ownership, insertion order, removal order preservation, and rehashing. */
static inline HView h_set_new(HArena *arena, int key_string) {
    return h_map_new(arena, sizeof(int64_t), key_string);
}

static inline int64_t h_set_len(HView handle) { return h_map_len(handle); }

static inline bool h_set_contains(HView handle, const void *key) {
    return h_map_contains(handle, key);
}

static inline bool h_set_add(HView handle, const void *key) {
    int64_t marker = 0;
    return h_map_set(handle, key, &marker);
}

static inline bool h_set_remove(HView handle, const void *key) {
    return h_map_remove(handle, key);
}

static inline void h_set_clear(HView handle) { h_map_clear(handle); }

static inline HView h_set_snapshot_alloc(HArena *arena, int64_t count,
                                         size_t stride, const char *message) {
    return h_map_snapshot_alloc(arena, count, stride, message);
}

static inline int64_t h_set_scalar_key_at(HView handle, int64_t index) {
    return h_map_scalar_key_at(handle, index);
}

static inline HString h_set_string_key_at(HView handle, int64_t index) {
    return h_map_string_key_at(handle, index);
}

enum { H_FORMAT_SIZE = 64 };

static inline HString h_format_int(char *storage, int64_t value) {
    int length = snprintf(storage, H_FORMAT_SIZE, "%" PRId64, value);
    if (length < 0 || length >= H_FORMAT_SIZE) h_fail("cannot format int");
    return h_string(storage, (size_t)length);
}

static inline HString h_format_float(char *storage, double value) {
    int length = snprintf(storage, H_FORMAT_SIZE, "%.17g", value);
    if (length < 0 || length >= H_FORMAT_SIZE) h_fail("cannot format float");
    return h_string(storage, (size_t)length);
}

static inline HString h_format_bool(bool value) {
    return value ? h_string("true", 4) : h_string("false", 5);
}

// Parts can borrow literals, local formatting storage, or existing strings.
// Only the owned copy may leave the generated expression.
static inline HString h_interpolate(const HString *parts, size_t count) {
    size_t length = 0;
    for (size_t i = 0; i < count; i++) {
        if (parts[i].len > SIZE_MAX - length) h_fail("string too large");
        length += parts[i].len;
    }
    HBuffer result = {.data = h_allocate(length), .capacity = length};
    for (size_t i = 0; i < count; i++) h_buffer_push(&result, parts[i].data, parts[i].len);
    return h_string(result.data, result.len);
}

/* Temporary text is immutable like ordinary HString text, but its bytes are
   reclaimed with the supplied lexical arena. */
static inline HString h_interpolate_in(HArena *arena, const HString *parts, size_t count) {
    if (!arena) return h_interpolate(parts, count);
    size_t length = 0;
    for (size_t i = 0; i < count; i++) {
        if (parts[i].len > SIZE_MAX - length) h_fail("string too large");
        length += parts[i].len;
    }
    char *data = h_arena_alloc(arena, length ? length : 1, 1);
    size_t offset = 0;
    for (size_t i = 0; i < count; i++) {
        if (parts[i].len) memcpy(data + offset, parts[i].data, parts[i].len);
        offset += parts[i].len;
    }
    return h_string(data, length);
}

static inline HString h_concat(HString lhs, HString rhs) {
    if (lhs.len > SIZE_MAX - rhs.len) h_fail("string too large");
    size_t len = lhs.len + rhs.len;
    char *data = h_allocate(len);
    memcpy(data, lhs.data, lhs.len);
    memcpy(data + lhs.len, rhs.data, rhs.len);
    return h_string(data, len);
}

static inline HString h_concat_in(HArena *arena, HString lhs, HString rhs) {
    if (!arena) return h_concat(lhs, rhs);
    if (lhs.len > SIZE_MAX - rhs.len) h_fail("string too large");
    size_t len = lhs.len + rhs.len;
    char *data = h_arena_alloc(arena, len ? len : 1, 1);
    if (lhs.len) memcpy(data, lhs.data, lhs.len);
    if (rhs.len) memcpy(data + lhs.len, rhs.data, rhs.len);
    return h_string(data, len);
}

static inline int h_compare(HString lhs, HString rhs) {
    size_t prefix = lhs.len < rhs.len ? lhs.len : rhs.len;
    int order = memcmp(lhs.data, rhs.data, prefix);
    return order ? order : (lhs.len > rhs.len) - (lhs.len < rhs.len);
}

static inline void h_print_to(FILE *stream, HString value, const char *message) {
    if (fwrite(value.data, 1, value.len, stream) != value.len) h_fail(message);
}

static inline void h_print_string(HString value) { h_print_to(stdout, value, "cannot write stdout"); }
static inline void h_eprint_string(HString value) { h_print_to(stderr, value, "cannot write stderr"); }
static inline void h_print_int(int64_t value) {
    char storage[H_FORMAT_SIZE];
    h_print_string(h_format_int(storage, value));
}
static inline void h_eprint_int(int64_t value) {
    char storage[H_FORMAT_SIZE];
    h_eprint_string(h_format_int(storage, value));
}
static inline void h_print_float(double value) {
    char storage[H_FORMAT_SIZE];
    h_print_string(h_format_float(storage, value));
}
static inline void h_eprint_float(double value) {
    char storage[H_FORMAT_SIZE];
    h_eprint_string(h_format_float(storage, value));
}
static inline void h_print_bool(bool value) { h_print_string(h_format_bool(value)); }
static inline void h_eprint_bool(bool value) { h_eprint_string(h_format_bool(value)); }
static inline void h_newline(void) { h_print_string(h_string("\n", 1)); }
static inline void h_enewline(void) { h_eprint_string(h_string("\n", 1)); }

static inline HCheckedString h_read_stream_line(HArena *arena, FILE *stream, const char *message) {
    HBuffer line = {0};
    int byte;
    while ((byte = fgetc(stream)) != EOF) {
        if (byte == '\n') return (HCheckedString){true, h_string(line.data ? line.data : "", line.len)};
        h_buffer_reserve_in(arena, &line, 1);
        line.data[line.len++] = (char)(unsigned char)byte;
    }
    if (ferror(stream)) h_fail(message);
    if (!line.len) return (HCheckedString){false, h_string("", 0)};
    return (HCheckedString){true, h_string(line.data, line.len)};
}

static inline HCheckedString h_read_line_in(HArena *arena) {
    return h_read_stream_line(arena, stdin, "cannot read stdin");
}
static inline HCheckedString h_read_line(void) { return h_read_line_in(NULL); }

static inline const char *h_path_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len)) h_fail("file path contains a NUL byte");
    char *terminated = h_text_storage(arena, path.len);
    memcpy(terminated, path.data, path.len);
    return terminated;
}
static inline const char *h_path(HString path) { return h_path_in(NULL, path); }

static inline HFileStream *h_file_stream(int64_t id) {
    for (HFileStream *stream = h_file_streams; stream; stream = stream->next) {
        if (stream->id == id && !stream->closed) return stream;
    }
    h_fail("invalid or closed file stream");
    return NULL;
}

static inline HFileStream *h_stream_attach(FILE *file, bool readable, bool writable) {
    if (h_next_file_stream == INT64_MAX) h_fail("too many file streams");
    HFileStream *stream = malloc(sizeof(*stream));
    if (!stream) {
        fclose(file);
        h_fail("out of memory");
    }
    stream->next = h_file_streams;
    stream->file = file;
    stream->id = ++h_next_file_stream;
    stream->readable = readable;
    stream->writable = writable;
    stream->closed = false;
    h_file_streams = stream;
    return stream;
}

static inline int64_t h_file_open(HString path, const char *mode, bool readable, bool writable) {
    FILE *file = fopen(h_path(path), mode);
    if (!file) h_fail("cannot open file stream");
    return h_stream_attach(file, readable, writable)->id;
}

static inline int64_t h_file_open_read(HString path) { return h_file_open(path, "rb", true, false); }
static inline int64_t h_file_open_write(HString path) { return h_file_open(path, "wb", false, true); }
static inline int64_t h_file_open_append(HString path) { return h_file_open(path, "ab", false, true); }

static inline HCheckedString h_file_read_line_in(HArena *arena, int64_t id) {
    HFileStream *stream = h_file_stream(id);
    if (!stream->readable) h_fail("file stream is not open for reading");
    return h_read_stream_line(arena, stream->file, "cannot read file stream");
}
static inline HCheckedString h_file_read_line(int64_t id) { return h_file_read_line_in(NULL, id); }

static inline void h_file_write(int64_t id, HString content) {
    HFileStream *stream = h_file_stream(id);
    if (!stream->writable) h_fail("file stream is not open for writing");
    if (fwrite(content.data, 1, content.len, stream->file) != content.len)
        h_fail("cannot write file stream");
}

static inline void h_file_close(int64_t id) {
    HFileStream *stream = NULL;
    for (HFileStream *entry = h_file_streams; entry; entry = entry->next) {
        if (entry->id == id && !entry->closed) { stream = entry; break; }
    }
    if (!stream) h_fail("invalid or closed file stream");
    int result = fclose(stream->file);
    stream->file = NULL;
    stream->closed = true;
    if (result != 0) h_fail("cannot close file stream");
}

static inline bool h_file_is_directory(FILE *file) {
    struct stat info;
    int descriptor = fileno(file);
    if (descriptor < 0 || fstat(descriptor, &info) != 0) return false;
    return S_ISDIR(info.st_mode) != 0;
}

static inline HString h_read_file_in(HArena *arena, HString path) {
    FILE *file = fopen(h_path_in(arena, path), "rb");
    if (!file) h_fail("cannot open input file");
    if (h_file_is_directory(file)) {
        fclose(file);
        h_fail("path is a directory");
    }
    if (fseek(file, 0, SEEK_END) != 0) h_fail("cannot seek input file");
    long size = ftell(file);
    if (size < 0 || (uintmax_t)size > SIZE_MAX || fseek(file, 0, SEEK_SET) != 0)
        h_fail("cannot determine input file size");
    char *data = h_text_storage(arena, (size_t)size);
    if (fread(data, 1, (size_t)size, file) != (size_t)size) h_fail("cannot read input file");
    if (fclose(file) != 0) h_fail("cannot close input file");
#ifdef HELIO_PROFILE
    h_prof_note_source((int64_t)size);
#endif
    return h_string(data, (size_t)size);
}
static inline HString h_read_file(HString path) { return h_read_file_in(NULL, path); }

static inline void h_write_file(HString path, HString content) {
    FILE *file = fopen(h_path(path), "wb");
    if (!file) h_fail("cannot open output file");
    if (fwrite(content.data, 1, content.len, file) != content.len) h_fail("cannot write output file");
    if (fclose(file) != 0) h_fail("cannot close output file");
}

// Recoverable whole-file operations report path, open, read, write, flush and
// close failures in a typed result.  Allocation failure still traps through
// the shared arenas and h_allocate.  Error strings live in the destination
// storage, or in process storage when no destination arena is supplied.
static inline const char *h_io_kind(int code) {
#ifdef ENOENT
    if (code == ENOENT) return "not_found";
#endif
#ifdef EACCES
    if (code == EACCES) return "permission_denied";
#endif
#ifdef EPERM
    if (code == EPERM) return "permission_denied";
#endif
#ifdef EISDIR
    if (code == EISDIR) return "is_directory";
#endif
#ifdef EROFS
    if (code == EROFS) return "read_only";
#endif
#ifdef ENOSPC
    if (code == ENOSPC) return "no_space";
#endif
#ifdef ENAMETOOLONG
    if (code == ENAMETOOLONG) return "invalid_path";
#endif
#ifdef EEXIST
    if (code == EEXIST) return "already_exists";
#endif
#ifdef ENOTEMPTY
    if (code == ENOTEMPTY) return "not_empty";
#endif
#ifdef ENOTDIR
    if (code == ENOTDIR) return "not_directory";
#endif
#ifdef EXDEV
    if (code == EXDEV) return "cross_device";
#endif
#ifdef ELOOP
    if (code == ELOOP) return "symlink_loop";
#endif
#ifdef EINVAL
    if (code == EINVAL) return "invalid_input";
#endif
#ifdef EBUSY
    if (code == EBUSY) return "busy";
#endif
#ifdef ETXTBSY
    if (code == ETXTBSY) return "busy";
#endif
#ifdef EMFILE
    if (code == EMFILE) return "too_many_open_files";
#endif
#ifdef ENFILE
    if (code == ENFILE) return "too_many_open_files";
#endif
#ifdef EFBIG
    if (code == EFBIG) return "file_too_large";
#endif
    return "io";
}

static inline bool h_io_missing(int code) {
#ifdef ENOENT
    if (code == ENOENT) return true;
#endif
#ifdef ENOTDIR
    if (code == ENOTDIR) return true;
#endif
    (void)code;
    return false;
}

static inline HString h_io_copy(HArena *arena, const char *text) {
    return h_result_copy(arena, h_string(text, strlen(text)));
}

static inline HIoResult h_io_ok_flag(bool flag) {
    HIoResult result = {0};
    result.ok = true;
    result.flag = flag;
    return result;
}

static inline HIoResult h_io_ok(void) { return h_io_ok_flag(true); }

static inline HIoResult h_io_error(HArena *arena, const char *operation,
                                   const char *kind, const char *detail) {
    HIoResult result = {0};
    result.operation = h_string(operation, strlen(operation));
    result.kind = h_string(kind, strlen(kind));
    result.message = h_io_copy(arena, detail);
    return result;
}

static inline HIoResult h_io_errno_error(HArena *arena, const char *operation, int code) {
    char buffer[512];
    const char *reason = code ? strerror(code) : "I/O error";
    if (!reason) reason = "I/O error";
    int length = snprintf(buffer, sizeof(buffer), "%s: %s", operation, reason);
    if (length < 0) h_fail("cannot format I/O error");
    if ((size_t)length >= sizeof(buffer)) length = (int)sizeof(buffer) - 1;
    HIoResult result = {0};
    result.operation = h_string(operation, strlen(operation));
    result.kind = h_string(h_io_kind(code), strlen(h_io_kind(code)));
    result.message = h_result_copy(arena, h_string(buffer, (size_t)length));
    result.code = code;
    return result;
}

static inline HIoResult h_io_partial_write(HArena *arena, size_t written, size_t total, int code) {
    char buffer[512];
    const char *reason = code ? strerror(code) : "write failed";
    if (!reason) reason = "write failed";
    int length = snprintf(buffer, sizeof(buffer), "write: wrote %zu of %zu bytes: %s",
                          written, total, reason);
    if (length < 0) h_fail("cannot format I/O error");
    if ((size_t)length >= sizeof(buffer)) length = (int)sizeof(buffer) - 1;
    HIoResult result = {0};
    result.operation = h_string("write", 5);
    result.kind = h_string("partial_write", 13);
    result.message = h_result_copy(arena, h_string(buffer, (size_t)length));
    result.code = code;
    return result;
}

// Recoverable public process launch.  The child inherits standard streams and
// reports exec failures through a close-on-exec pipe; the parent always waits
// for the direct child before returning.
static inline const char *h_process_kind(int code) {
#ifdef ENOENT
    if (code == ENOENT) return "not_found";
#endif
#ifdef ENOTDIR
    if (code == ENOTDIR) return "not_found";
#endif
#ifdef EACCES
    if (code == EACCES) return "permission_denied";
#endif
#ifdef EPERM
    if (code == EPERM) return "permission_denied";
#endif
#ifdef ENOEXEC
    if (code == ENOEXEC) return "not_executable";
#endif
#ifdef EISDIR
    if (code == EISDIR) return "is_directory";
#endif
#ifdef ETXTBSY
    if (code == ETXTBSY) return "busy";
#endif
#ifdef EBUSY
    if (code == EBUSY) return "busy";
#endif
#ifdef EMFILE
    if (code == EMFILE) return "too_many_open_files";
#endif
#ifdef ENFILE
    if (code == ENFILE) return "too_many_open_files";
#endif
#ifdef EAGAIN
    if (code == EAGAIN) return "resource_limit";
#endif
#ifdef ENOMEM
    if (code == ENOMEM) return "resource_limit";
#endif
#ifdef ENAMETOOLONG
    if (code == ENAMETOOLONG) return "invalid_input";
#endif
#ifdef E2BIG
    if (code == E2BIG) return "invalid_input";
#endif
#ifdef EINVAL
    if (code == EINVAL) return "invalid_input";
#endif
    return "io";
}

static inline HProcessResult h_process_error(HArena *arena, const char *operation,
                                             const char *kind, const char *message) {
    HProcessResult result = {0};
    result.operation = h_string(operation, strlen(operation));
    result.kind = h_string(kind, strlen(kind));
    result.message = h_result_copy(arena, h_string(message, strlen(message)));
    return result;
}

static inline HProcessResult h_process_errno_error(HArena *arena, const char *operation, int code) {
    char buffer[512];
    const char *reason = code ? strerror(code) : "I/O error";
    if (!reason) reason = "I/O error";
    int length = snprintf(buffer, sizeof(buffer), "%s: %s", operation, reason);
    if (length < 0) h_fail("cannot format process error");
    if ((size_t)length >= sizeof(buffer)) length = (int)sizeof(buffer) - 1;
    HProcessResult result = h_process_error(arena, operation, h_process_kind(code), buffer);
    result.code = code;
    return result;
}

static inline char *h_process_cstr(HString text) {
    if (text.len == SIZE_MAX) h_fail("string too large");
    char *result = (char *)malloc(text.len + 1);
    if (!result) h_fail("out of memory");
    if (text.len) memcpy(result, text.data, text.len);
    result[text.len] = '\0';
    return result;
}

// Look up a valid environment name and copy its value into destination storage
// (or process storage when arena is NULL).  Empty values remain present.
static inline HCheckedString h_process_env_in(HArena *arena, HString name) {
    if (!name.len) return (HCheckedString){false, h_string("", 0)};
    if (memchr(name.data, '\0', name.len) || memchr(name.data, '=', name.len))
        return (HCheckedString){false, h_string("", 0)};
    char *key = h_process_cstr(name);
    const char *value = getenv(key);
    free(key);
    if (!value) return (HCheckedString){false, h_string("", 0)};
    return (HCheckedString){true, h_result_copy(arena, h_string(value, strlen(value)))};
}

static inline HCheckedString h_process_env(HString name) {
    return h_process_env_in(NULL, name);
}

static inline void h_process_free_argv(char **argv, size_t count) {
    for (size_t i = 0; i < count; i++) free(argv[i]);
    free(argv);
}

/* Runs in the child after fork and never returns on success.  A program name
   without '/' is searched directly in PATH without the host execvp shell
   fallback for ENOEXEC. */
static inline int h_process_exec_child(const char *program, char *const argv[],
                                       const char *path_env) {
    if (strchr(program, '/') != NULL) {
        execv(program, argv);
        return errno ? errno : EINVAL;
    }
    int denied = 0;
    int other = 0;
    int other_code = 0;
    const char *cursor = path_env;
    for (;;) {
        const char *end = strchr(cursor, ':');
        size_t dir_len = end ? (size_t)(end - cursor) : strlen(cursor);
        size_t program_len = strlen(program);
        size_t needed = dir_len ? dir_len + 1 + program_len : program_len;
        if (needed >= 4096) {
            other = 1;
            other_code = ENAMETOOLONG;
        } else {
            char candidate[4096];
            size_t position = 0;
            if (dir_len) {
                memcpy(candidate, cursor, dir_len);
                position = dir_len;
                if (candidate[position - 1] != '/') candidate[position++] = '/';
            }
            memcpy(candidate + position, program, program_len);
            position += program_len;
            candidate[position] = '\0';
            execv(candidate, argv);
            int code = errno ? errno : EINVAL;
            if (code == EACCES) {
                denied = code;
            } else if (code == ENOENT || code == ENOTDIR) {
                /* Continue searching. */
            } else {
                return code;
            }
        }
        if (!end) break;
        cursor = end + 1;
    }
    if (denied) return denied;
    if (other) return other_code;
#ifdef ENOENT
    return ENOENT;
#else
    return EINVAL;
#endif
}

static inline HProcessResult h_process_run_result_in(HArena *arena, HString program,
                                                     HView arguments) {
    if (program.len == 0)
        return h_process_error(arena, "program", "invalid_input", "program is empty");
    if (memchr(program.data, '\0', program.len))
        return h_process_error(arena, "program", "invalid_input", "program contains a NUL byte");
    if (arguments.stride != sizeof(HString) || (arguments.len && !arguments.data))
        h_fail("invalid process arguments");
    if (arguments.len > SIZE_MAX / sizeof(char *) - 2)
        return h_process_error(arena, "arguments", "invalid_input", "too many arguments");
    const HString *entries = (const HString *)arguments.data;
    for (size_t i = 0; i < arguments.len; i++) {
        if (memchr(entries[i].data, '\0', entries[i].len))
            return h_process_error(arena, "arguments", "invalid_input",
                                   "argument contains a NUL byte");
    }
    size_t count = arguments.len;
    char **exec_argv = (char **)calloc(count + 2, sizeof(char *));
    if (!exec_argv) h_fail("out of memory");
    exec_argv[0] = h_process_cstr(program);
    for (size_t i = 0; i < count; i++) exec_argv[i + 1] = h_process_cstr(entries[i]);
    exec_argv[count + 1] = NULL;
    const char *program_cstr = exec_argv[0];

    int pipefd[2];
    errno = 0;
    if (pipe(pipefd) != 0) {
        int code = errno;
        h_process_free_argv(exec_argv, count + 1);
        return h_process_errno_error(arena, "spawn", code);
    }
    bool cloexec_failed = false;
    int cloexec_code = 0;
    errno = 0;
    int flags = fcntl(pipefd[1], F_GETFD);
    if (flags < 0) {
        cloexec_failed = true;
        cloexec_code = errno;
    } else if (fcntl(pipefd[1], F_SETFD, flags | FD_CLOEXEC) < 0) {
        cloexec_failed = true;
        cloexec_code = errno;
    }
    if (cloexec_failed) {
        close(pipefd[0]);
        close(pipefd[1]);
        h_process_free_argv(exec_argv, count + 1);
        return h_process_errno_error(arena, "spawn", cloexec_code);
    }
    const char *path_env = getenv("PATH");
    if (!path_env) path_env = "/bin:/usr/bin";
    fflush(NULL);
    errno = 0;
    pid_t child = fork();
    if (child < 0) {
        int code = errno;
        close(pipefd[0]);
        close(pipefd[1]);
        h_process_free_argv(exec_argv, count + 1);
        return h_process_errno_error(arena, "spawn", code);
    }
    if (child == 0) {
        close(pipefd[0]);
        int exec_error = h_process_exec_child(program_cstr, exec_argv, path_env);
        const unsigned char *bytes = (const unsigned char *)&exec_error;
        size_t offset = 0;
        while (offset < sizeof(exec_error)) {
            ssize_t written = write(pipefd[1], bytes + offset, sizeof(exec_error) - offset);
            if (written > 0) {
                offset += (size_t)written;
            } else if (written < 0 && errno == EINTR) {
                continue;
            } else {
                break;
            }
        }
        close(pipefd[1]);
        _exit(127);
    }

    close(pipefd[1]);
    unsigned char buffer[sizeof(int)];
    size_t got = 0;
    int channel_code = 0;
    while (got < sizeof(buffer)) {
        ssize_t received = read(pipefd[0], buffer + got, sizeof(buffer) - got);
        if (received > 0) {
            got += (size_t)received;
        } else if (received == 0) {
            break;
        } else if (errno != EINTR) {
            channel_code = errno;
            break;
        }
    }
    close(pipefd[0]);

    int status = 0;
    int wait_code = 0;
    bool waited = false;
    for (;;) {
        pid_t waited_child = waitpid(child, &status, 0);
        if (waited_child == child) {
            waited = true;
            break;
        }
        if (waited_child < 0 && errno == EINTR) continue;
        if (waited_child < 0) wait_code = errno ? errno : EINVAL;
        break;
    }
    h_process_free_argv(exec_argv, count + 1);

    if (!waited) {
        if (wait_code)
            return h_process_errno_error(arena, "wait", wait_code);
        return h_process_error(arena, "wait", "io", "wait: child status is unavailable");
    }
    int exec_error = 0;
    bool exec_failed = got == sizeof(buffer);
    if (exec_failed) memcpy(&exec_error, buffer, sizeof(exec_error));
    if (exec_failed) {
        if (exec_error)
            return h_process_errno_error(arena, "exec", exec_error);
        return h_process_error(arena, "exec", "io", "exec: failed without a host error");
    }
    if (channel_code)
        return h_process_errno_error(arena, "spawn", channel_code);
    if (got != 0)
        return h_process_error(arena, "spawn", "io", "spawn: incomplete child status");

    HProcessResult result = {0};
    if (WIFEXITED(status)) {
        result.ok = true;
        result.exit_code = WEXITSTATUS(status);
        result.signal = 0;
        return result;
    }
    if (WIFSIGNALED(status)) {
        int signal_number = WTERMSIG(status);
        result.ok = true;
        result.exit_code = 128 + signal_number;
        result.signal = signal_number;
        return result;
    }
    return h_process_error(arena, "wait", "io", "wait: unexpected child status");
}

static inline HProcessResult h_process_run_result(HString program, HView arguments) {
    return h_process_run_result_in(NULL, program, arguments);
}

static inline HIoResult h_read_file_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_text_storage(arena, path.len);
    if (path.len) memcpy(terminated, path.data, path.len);
    errno = 0;
    FILE *file = fopen(terminated, "rb");
    if (!file) return h_io_errno_error(arena, "open", errno);
    if (h_file_is_directory(file)) {
        fclose(file);
#ifdef EISDIR
        return h_io_errno_error(arena, "read", EISDIR);
#else
        return h_io_error(arena, "read", "is_directory", "read: path is a directory");
#endif
    }
    errno = 0;
    if (fseek(file, 0, SEEK_END) != 0) {
        int code = errno;
        fclose(file);
        return h_io_errno_error(arena, "seek", code);
    }
    errno = 0;
    long size = ftell(file);
    if (size < 0) {
        int code = errno;
        fclose(file);
        return h_io_errno_error(arena, "size", code);
    }
    if ((uintmax_t)size > SIZE_MAX) {
        fclose(file);
        return h_io_error(arena, "size", "io", "size: input file is too large");
    }
    errno = 0;
    if (fseek(file, 0, SEEK_SET) != 0) {
        int code = errno;
        fclose(file);
        return h_io_errno_error(arena, "seek", code);
    }
    char *data = h_text_storage(arena, (size_t)size);
    size_t obtained = fread(data, 1, (size_t)size, file);
    if (obtained != (size_t)size) {
        int code = ferror(file) ? errno : 0;
        fclose(file);
        if (code) return h_io_errno_error(arena, "read", code);
        return h_io_error(arena, "read", "io", "read: unexpected end of input");
    }
    if (fclose(file) != 0) return h_io_errno_error(arena, "close", errno);
    HIoResult result = {0};
    result.ok = true;
    result.value = h_string(data, (size_t)size);
#ifdef HELIO_PROFILE
    h_prof_note_source((int64_t)size);
#endif
    return result;
}
static inline HIoResult h_read_file_result(HString path) {
    return h_read_file_result_in(NULL, path);
}

static inline HIoResult h_write_file_result_in(HArena *arena, HString path, HString content) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    if (content.len > (size_t)INT64_MAX)
        return h_io_error(arena, "write", "io", "write: content is too large");
    char *terminated = h_text_storage(arena, path.len);
    if (path.len) memcpy(terminated, path.data, path.len);
    errno = 0;
    FILE *file = fopen(terminated, "wb");
    if (!file) return h_io_errno_error(arena, "open", errno);
    errno = 0;
    size_t written = fwrite(content.data, 1, content.len, file);
    if (written != content.len) {
        int code = errno;
        fclose(file);
        if (written) return h_io_partial_write(arena, written, content.len, code);
        return h_io_errno_error(arena, "write", code);
    }
    errno = 0;
    if (fflush(file) != 0) {
        int code = errno;
        fclose(file);
        return h_io_errno_error(arena, "write", code);
    }
    errno = 0;
    if (fclose(file) != 0) return h_io_errno_error(arena, "close", errno);
    HIoResult result = {0};
    result.ok = true;
    result.written = (int64_t)content.len;
    return result;
}
static inline HIoResult h_write_file_result(HString path, HString content) {
    return h_write_file_result_in(NULL, path, content);
}

// Recoverable filesystem queries and directory operations.  Queries treat a
// missing path (or a non-directory in the middle of a path) as a successful
// false answer; unexpected host failures remain typed errors.  Mutation
// success results carry true in their bool payload.
static inline char *h_fs_path_in(HArena *arena, HString path) {
    char *terminated = h_text_storage(arena, path.len);
    if (path.len) memcpy(terminated, path.data, path.len);
    return terminated;
}

static inline HIoResult h_fs_identity_result_in(HArena *arena, HString path, int kind) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_fs_path_in(arena, path);
    struct stat info;
    errno = 0;
    if (stat(terminated, &info) == 0) {
        if (kind == 0) return h_io_ok_flag(true);
        if (kind == 1) return h_io_ok_flag(S_ISREG(info.st_mode) != 0);
        return h_io_ok_flag(S_ISDIR(info.st_mode) != 0);
    }
    int code = errno;
    if (h_io_missing(code)) return h_io_ok_flag(false);
    return h_io_errno_error(arena, "stat", code);
}

static inline HIoResult h_exists_result_in(HArena *arena, HString path) {
    return h_fs_identity_result_in(arena, path, 0);
}
static inline HIoResult h_exists_result(HString path) {
    return h_exists_result_in(NULL, path);
}

static inline HIoResult h_is_file_result_in(HArena *arena, HString path) {
    return h_fs_identity_result_in(arena, path, 1);
}
static inline HIoResult h_is_file_result(HString path) {
    return h_is_file_result_in(NULL, path);
}

static inline HIoResult h_is_directory_result_in(HArena *arena, HString path) {
    return h_fs_identity_result_in(arena, path, 2);
}
static inline HIoResult h_is_directory_result(HString path) {
    return h_is_directory_result_in(NULL, path);
}

static inline int64_t h_stat_time_ms(struct timespec time) {
    if (time.tv_sec > (INT64_MAX - 999) / 1000) return INT64_MAX;
    if (time.tv_sec < INT64_MIN / 1000) return INT64_MIN;
    return (int64_t)time.tv_sec * 1000 + (int64_t)time.tv_nsec / 1000000;
}

static inline HMetadataResult h_metadata_from_io(HIoResult error) {
    HMetadataResult result = {0};
    result.operation = error.operation;
    result.kind = error.kind;
    result.message = error.message;
    result.code = error.code;
    return result;
}

static inline HMetadataResult h_metadata_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_metadata_from_io(
            h_io_error(arena, "path", "invalid_path", "path contains a NUL byte"));
    char *terminated = h_fs_path_in(arena, path);
    struct stat info;
    errno = 0;
    if (stat(terminated, &info) != 0)
        return h_metadata_from_io(h_io_errno_error(arena, "stat", errno));
    HMetadataResult result = {0};
    result.ok = true;
    result.size = (int64_t)info.st_size;
    result.permissions = (int64_t)(info.st_mode & 07777);
    result.is_file = S_ISREG(info.st_mode) != 0;
    result.is_directory = S_ISDIR(info.st_mode) != 0;
#if defined(__APPLE__)
    result.modified_time_ms = h_stat_time_ms(info.st_mtimespec);
    result.accessed_time_ms = h_stat_time_ms(info.st_atimespec);
    result.changed_time_ms = h_stat_time_ms(info.st_ctimespec);
#else
    result.modified_time_ms = h_stat_time_ms(info.st_mtim);
    result.accessed_time_ms = h_stat_time_ms(info.st_atim);
    result.changed_time_ms = h_stat_time_ms(info.st_ctim);
#endif
    return result;
}

static inline HMetadataResult h_metadata_result(HString path) {
    return h_metadata_result_in(NULL, path);
}

static inline HIoResult h_create_dir_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_fs_path_in(arena, path);
    errno = 0;
    if (mkdir(terminated, 0777) != 0)
        return h_io_errno_error(arena, "create_dir", errno);
    return h_io_ok();
}
static inline HIoResult h_create_dir_result(HString path) {
    return h_create_dir_result_in(NULL, path);
}

static inline HIoResult h_create_dir_all_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *buffer = h_fs_path_in(arena, path);
    size_t len = path.len;
    while (len > 1 && buffer[len - 1] == '/') len--;
    buffer[len] = '\0';
    if (len == 0) {
#ifdef ENOENT
        return h_io_errno_error(arena, "create_dir", ENOENT);
#else
        return h_io_error(arena, "create_dir", "not_found",
                          "create_dir: No such file or directory");
#endif
    }
    size_t start = buffer[0] == '/' ? 1 : 0;
    for (size_t i = start; i <= len; i++) {
        if (i != len && buffer[i] != '/') continue;
        if (i == 0) continue;
        char saved = buffer[i];
        buffer[i] = '\0';
        errno = 0;
        if (mkdir(buffer, 0777) != 0) {
            int code = errno;
            if (code != EEXIST) {
                buffer[i] = saved;
                return h_io_errno_error(arena, "create_dir", code);
            }
            struct stat info;
            if (stat(buffer, &info) != 0) {
                int stat_code = errno;
                buffer[i] = saved;
                return h_io_errno_error(arena, "create_dir", stat_code);
            }
            if (!S_ISDIR(info.st_mode)) {
                buffer[i] = saved;
                return h_io_error(arena, "create_dir", "not_directory",
                                  "create_dir: path component is not a directory");
            }
        }
        buffer[i] = saved;
    }
    return h_io_ok();
}
static inline HIoResult h_create_dir_all_result(HString path) {
    return h_create_dir_all_result_in(NULL, path);
}

static inline HIoResult h_remove_file_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_fs_path_in(arena, path);
    errno = 0;
    if (unlink(terminated) == 0) return h_io_ok();
    int code = errno;
#ifdef EPERM
    if (code == EPERM) {
        struct stat info;
        if (stat(terminated, &info) == 0 && S_ISDIR(info.st_mode)) {
#ifdef EISDIR
            code = EISDIR;
#else
            return h_io_error(arena, "remove_file", "is_directory",
                              "remove_file: path is a directory");
#endif
        }
    }
#endif
    return h_io_errno_error(arena, "remove_file", code);
}
static inline HIoResult h_remove_file_result(HString path) {
    return h_remove_file_result_in(NULL, path);
}

static inline HIoResult h_remove_dir_result_in(HArena *arena, HString path) {
    if (memchr(path.data, 0, path.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_fs_path_in(arena, path);
    errno = 0;
    if (rmdir(terminated) != 0)
        return h_io_errno_error(arena, "remove_dir", errno);
    return h_io_ok();
}
static inline HIoResult h_remove_dir_result(HString path) {
    return h_remove_dir_result_in(NULL, path);
}

static inline HIoResult h_rename_result_in(HArena *arena, HString from, HString to) {
    if (memchr(from.data, 0, from.len) || memchr(to.data, 0, to.len))
        return h_io_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *source = h_fs_path_in(arena, from);
    char *destination = h_fs_path_in(arena, to);
    errno = 0;
    if (rename(source, destination) != 0)
        return h_io_errno_error(arena, "rename", errno);
    return h_io_ok();
}
static inline HIoResult h_rename_result(HString from, HString to) {
    return h_rename_result_in(NULL, from, to);
}

static inline HDirResult h_dir_from_io(HIoResult error) {
    HDirResult result = {0};
    result.operation = error.operation;
    result.kind = error.kind;
    result.message = error.message;
    result.code = error.code;
    return result;
}

static inline HDirResult h_dir_error(HArena *arena, const char *operation,
                                     const char *kind, const char *detail) {
    return h_dir_from_io(h_io_error(arena, operation, kind, detail));
}

static inline int h_dir_name_order(const void *left_value, const void *right_value) {
    const HString *left = (const HString *)left_value;
    const HString *right = (const HString *)right_value;
    size_t common = left->len < right->len ? left->len : right->len;
    int order = common ? memcmp(left->data, right->data, common) : 0;
    if (order != 0) return order;
    return (left->len > right->len) - (left->len < right->len);
}

static inline HDirResult h_read_dir_result(HString path, HArena *arena) {
    if (memchr(path.data, 0, path.len))
        return h_dir_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_fs_path_in(arena, path);
    errno = 0;
    DIR *directory = opendir(terminated);
    if (!directory)
        return h_dir_from_io(h_io_errno_error(arena, "open", errno));
    HView entries = {.data = NULL, .len = 0, .stride = sizeof(HString),
                     .capacity = 0, .arena = arena};
    int read_error = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(directory);
        if (!entry) {
            read_error = errno;
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        HString name = h_result_copy(arena,
            h_string(entry->d_name, strlen(entry->d_name)));
        h_array_push(&entries, &name, "directory listing too large");
    }
    errno = 0;
    int close_error = closedir(directory) != 0 ? errno : 0;
    if (read_error)
        return h_dir_from_io(h_io_errno_error(arena, "read_dir", read_error));
    if (close_error)
        return h_dir_from_io(h_io_errno_error(arena, "close", close_error));
    if (entries.len > 1)
        qsort((unsigned char *)entries.data, entries.len, entries.stride, h_dir_name_order);
    HDirResult result = {0};
    result.ok = true;
    result.entries = entries;
    return result;
}

static inline HStreamStatus h_stream_error(HArena *arena, const char *operation,
                                           const char *kind, const char *detail) {
    HStreamStatus result = {0};
    result.operation = h_string(operation, strlen(operation));
    result.kind = h_string(kind, strlen(kind));
    result.message = h_result_copy(arena, h_string(detail, strlen(detail)));
    return result;
}

static inline HStreamStatus h_stream_from_io(HArena *arena, HIoResult error) {
    HStreamStatus result = {0};
    result.operation = h_result_copy(arena, error.operation);
    result.kind = h_result_copy(arena, error.kind);
    result.message = h_result_copy(arena, error.message);
    result.code = error.code;
    return result;
}

static inline HStreamStatus h_stream_errno(HArena *arena, const char *operation, int code) {
    return h_stream_from_io(arena, h_io_errno_error(arena, operation, code));
}

static inline HStreamStatus h_stream_partial_write(HArena *arena, size_t written, size_t total, int code) {
    return h_stream_from_io(arena, h_io_partial_write(arena, written, total, code));
}

static inline HStreamStatus h_stream_status_ok(void) {
    HStreamStatus result = {0};
    result.ok = true;
    return result;
}

static inline HStreamStatus h_stream_open_in(HArena *arena, HString path, const char *mode,
                                             bool readable, bool writable) {
    if (memchr(path.data, 0, path.len))
        return h_stream_error(arena, "path", "invalid_path", "path contains a NUL byte");
    char *terminated = h_text_storage(arena, path.len);
    if (path.len) memcpy(terminated, path.data, path.len);
    errno = 0;
    FILE *file = fopen(terminated, mode);
    if (!file) return h_stream_errno(arena, "open", errno);
    HStreamStatus result = h_stream_status_ok();
    result.stream = h_stream_attach(file, readable, writable);
    return result;
}

static inline HStreamStatus h_stream_open_read_result_in(HArena *arena, HString path) {
    return h_stream_open_in(arena, path, "rb", true, false);
}
static inline HStreamStatus h_stream_open_write_result_in(HArena *arena, HString path) {
    return h_stream_open_in(arena, path, "wb", false, true);
}
static inline HStreamStatus h_stream_open_append_result_in(HArena *arena, HString path) {
    return h_stream_open_in(arena, path, "ab", false, true);
}

static inline void h_stream_fail(HStreamStatus status) {
    if (status.message.data && status.message.len)
        h_fail(status.message.data);
    h_fail("file stream operation failed");
}

static inline HFileStream *h_stream_open_read(HString path) {
    HStreamStatus status = h_stream_open_read_result_in(NULL, path);
    if (!status.ok) h_stream_fail(status);
    return status.stream;
}
static inline HFileStream *h_stream_open_write(HString path) {
    HStreamStatus status = h_stream_open_write_result_in(NULL, path);
    if (!status.ok) h_stream_fail(status);
    return status.stream;
}
static inline HFileStream *h_stream_open_append(HString path) {
    HStreamStatus status = h_stream_open_append_result_in(NULL, path);
    if (!status.ok) h_stream_fail(status);
    return status.stream;
}

static inline HFileStream *h_stream_check(HFileStream *stream) {
    if (!stream || stream->closed || !stream->file) h_fail("invalid or closed file stream");
    return stream;
}

static inline HStreamStatus h_stream_read_line_result_in(HArena *arena, HFileStream *stream) {
    h_stream_check(stream);
    if (!stream->readable) h_fail("file stream is not open for reading");
    HBuffer line = {0};
    int byte;
    errno = 0;
    while ((byte = fgetc(stream->file)) != EOF) {
        if (byte == '\n') {
            HStreamStatus result = h_stream_status_ok();
            result.line = (HCheckedString){true, h_string(line.data ? line.data : "", line.len)};
            return result;
        }
        h_buffer_reserve_in(arena, &line, 1);
        line.data[line.len++] = (char)(unsigned char)byte;
    }
    if (ferror(stream->file)) {
        int code = errno;
        if (code) return h_stream_errno(arena, "read", code);
        return h_stream_error(arena, "read", "io", "read: cannot read file stream");
    }
    HStreamStatus result = h_stream_status_ok();
    result.line = line.len ? (HCheckedString){true, h_string(line.data, line.len)} :
                             (HCheckedString){false, h_string("", 0)};
    return result;
}

static inline HCheckedString h_stream_read_line_in(HArena *arena, HFileStream *stream) {
    HStreamStatus status = h_stream_read_line_result_in(arena, stream);
    if (!status.ok) h_stream_fail(status);
    return status.line;
}
static inline HCheckedString h_stream_read_line(HFileStream *stream) {
    return h_stream_read_line_in(NULL, stream);
}

static inline HStreamStatus h_stream_write_result_in(HArena *arena, HFileStream *stream, HString content) {
    h_stream_check(stream);
    if (!stream->writable) h_fail("file stream is not open for writing");
    if (content.len > (size_t)INT64_MAX)
        return h_stream_error(arena, "write", "io", "write: content is too large");
    errno = 0;
    size_t written = fwrite(content.data, 1, content.len, stream->file);
    if (written != content.len) {
        int code = errno;
        if (written) return h_stream_partial_write(arena, written, content.len, code);
        if (code) return h_stream_errno(arena, "write", code);
        return h_stream_error(arena, "write", "io", "write: cannot write file stream");
    }
    HStreamStatus result = h_stream_status_ok();
    result.written = (int64_t)content.len;
    return result;
}

static inline HStreamStatus h_stream_close_result_in(HArena *arena, HFileStream *stream) {
    h_stream_check(stream);
    errno = 0;
    int close_result = fclose(stream->file);
    int code = errno;
    stream->file = NULL;
    stream->closed = true;
    if (close_result != 0) {
        if (code) return h_stream_errno(arena, "close", code);
        return h_stream_error(arena, "close", "io", "close: cannot close file stream");
    }
    return h_stream_status_ok();
}

static inline HString h_stream_join3(HArena *arena, HString first, HString second, HString third) {
    if (first.len > SIZE_MAX - second.len || first.len + second.len > SIZE_MAX - third.len)
        h_fail("stream error text too large");
    size_t len = first.len + second.len + third.len;
    char *data = h_text_storage(arena, len);
    if (first.len) memcpy(data, first.data, first.len);
    if (second.len) memcpy(data + first.len, second.data, second.len);
    if (third.len) memcpy(data + first.len + second.len, third.data, third.len);
    return h_string(data, len);
}

static inline HStreamStatus h_stream_combine(HArena *arena, HStreamStatus accumulated,
                                             HStreamStatus next) {
    if (accumulated.ok) return next;
    if (next.ok) return accumulated;
    HString label = h_stream_join3(arena, next.operation, h_string("/", 1), next.kind);
    HString prefix = h_string("; additionally: ", 16);
    HString head = h_stream_join3(arena, prefix, label, h_string(": ", 2));
    accumulated.message = h_stream_join3(arena, accumulated.message, head, next.message);
    return accumulated;
}

static inline HStreamStatus h_stream_merge_body(HArena *arena, HStreamStatus close,
                                                bool has_body, HString operation,
                                                HString kind, HString message) {
    if (close.ok || !has_body) return close;
    HString label = h_stream_join3(arena, operation, h_string("/", 1), kind);
    HString head = h_stream_join3(arena, h_string("; body: ", 8), label, h_string(": ", 2));
    close.message = h_stream_join3(arena, close.message, head, message);
    return close;
}

static inline int64_t h_arg_count(void) { return h_argc > 0 ? h_argc - 1 : 0; }

static inline HString h_arg_at(int64_t index) {
    if (index < 0 || index >= h_arg_count()) h_fail("argument index out of bounds");
    const char *arg = h_argv[index + 1];
    return h_string(arg, strlen(arg));
}

static inline int h_status(int64_t code) { return (int)((uint64_t)code & 255); }
static inline void h_exit_code(int64_t code) { exit(h_status(code)); }

static inline size_t h_index(int64_t index, size_t len, const char *message) {
    if (index < 0 || (uint64_t)index >= len) h_fail(message);
    return (size_t)index;
}

static inline int64_t h_add(int64_t a, int64_t b, const char *message) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) h_fail(message);
    return a + b;
}

static inline int64_t h_sub(int64_t a, int64_t b, const char *message) {
    if ((b > 0 && a < INT64_MIN + b) || (b < 0 && a > INT64_MAX + b)) h_fail(message);
    return a - b;
}

static inline int64_t h_mul(int64_t a, int64_t b, const char *message) {
    if ((a > 0 && ((b > 0 && a > INT64_MAX / b) || (b < 0 && b < INT64_MIN / a))) ||
        (a < 0 && ((b > 0 && a < INT64_MIN / b) || (b < 0 && a < INT64_MAX / b))))
        h_fail(message);
    return a * b;
}

static inline int64_t h_div(int64_t a, int64_t b, const char *message) {
    if (b == 0 || (a == INT64_MIN && b == -1)) h_fail(message);
    return a / b;
}

static inline int64_t h_mod(int64_t a, int64_t b, const char *message) {
    if (b == 0 || (a == INT64_MIN && b == -1)) h_fail(message);
    return a % b;
}

static inline int64_t h_abs_int(int64_t value, const char *message) {
    if (value < 0) {
        if (value == INT64_MIN) h_fail(message);
        return -value;
    }
    return value;
}

static inline int64_t h_isqrt(int64_t value, const char *message) {
    if (value < 0) h_fail(message);
    if (value < 2) return value;
    int64_t low = 1;
    int64_t high = value < INT64_C(3037000499) ? value : INT64_C(3037000499);
    while (low < high) {
        int64_t middle = low + (high - low + 1) / 2;
        if (middle <= value / middle) low = middle;
        else high = middle - 1;
    }
    return low;
}

static inline double h_float_from_int(int64_t value) { return (double)value; }

static inline int64_t h_int_from_float(double value) {
    if (!isfinite(value) || value < (double)INT64_MIN || value >= 9223372036854775808.0)
        h_fail("numeric conversion out of range");
    return (int64_t)value;
}

static inline int64_t h_shl(int64_t value, int64_t count, const char *message) {
    if (count < 0 || count >= 64) h_fail(message);
    if (count != 0 && (value > (INT64_MAX >> count) || value < (INT64_MIN >> count))) h_fail(message);
    return (int64_t)((uint64_t)value << count);
}

static inline int64_t h_shr(int64_t value, int64_t count, const char *message) {
    if (count < 0 || count >= 64) h_fail(message);
    if (count == 0) return value;
    uint64_t bits = (uint64_t)value >> count;
    if (value < 0) bits |= (~UINT64_C(0)) << (64 - count);
    return (int64_t)bits;
}

#endif
