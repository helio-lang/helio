#ifndef HELIO_SEED_H
#define HELIO_SEED_H

#include "helio_rt.h"

#include <setjmp.h>
#include <stdint.h>

typedef struct {
    const char *path;
    const char *text;
    size_t length;
} HelioOverlay;

typedef struct {
    char *path;
    char *rendered;
    char *message;
    size_t start, end;
    int severity;
} HelioDiagnostic;

typedef struct {
    char *path;
    char *text;
    size_t length;
} HelioSourceSnapshot;

typedef struct {
    int status;
    HelioDiagnostic diagnostic;
    char *host_message;
    HelioSourceSnapshot *sources;
    size_t source_count;
} HelioCheckResult;

typedef struct HelioErrorTrap {
    jmp_buf env;
    struct HelioErrorTrap *outer;
    HelioCheckResult *trap_result;
    int trap_kind;
    int trap_padding;
} HelioErrorTrap;

extern HelioErrorTrap *h_active_error_trap;

typedef enum {
    REC_NODE = 0, REC_TYPE = 1, REC_FIELD = 2, REC_FUNCTION = 3, REC_SYMBOL = 4,
    REC_SPAN = 5, REC_SOURCE = 6, REC_MODULE = 7, REC_IMPORT = 8, REC_ORIGIN = 9,
    REC_PRODUCER = 10, REC_FLOW = 11, REC_ARGUMENT = 12, REC_PROGRAM = 13,
    REC_STORAGE_PLAN = 14
} RecordKind;
typedef enum {
    HANDLE_NODE = REC_NODE, HANDLE_TYPE = REC_TYPE, HANDLE_FIELD = REC_FIELD,
    HANDLE_FUNCTION = REC_FUNCTION, HANDLE_SYMBOL = REC_SYMBOL,
    HANDLE_SPAN = REC_SPAN, HANDLE_SOURCE = REC_SOURCE, HANDLE_MODULE = REC_MODULE,
    HANDLE_IMPORT = REC_IMPORT, HANDLE_ORIGIN = REC_ORIGIN,
    HANDLE_PRODUCER = REC_PRODUCER, HANDLE_FLOW = REC_FLOW,
    HANDLE_ARGUMENT = REC_ARGUMENT, HANDLE_PROGRAM = REC_PROGRAM,
    HANDLE_STORAGE_PLAN = REC_STORAGE_PLAN
} HandleKind;

typedef struct { int rec_tag; } RecHeader;

typedef struct Node Node;
typedef struct Type Type;
typedef struct Field Field;
typedef struct Function Function;
typedef struct Symbol Symbol;
typedef struct Module Module;
typedef struct Import Import;
typedef struct Source Source;
typedef struct Origin Origin;
typedef struct Producer Producer;
typedef struct Flow Flow;
typedef struct Argument Argument;
typedef struct Program Program;

typedef struct {
    const char *data;
    size_t len;
    int line, col;
    const Source *source;
} Span;

typedef struct {
    const char *data;
    size_t len;
    int line, col;
    const Source *source;
} SpanView;

enum {
    END = 256, ID, INTEGER, REAL, STRING,
    VAL, VAR, FUNC, STRUCT, IF, ELSE, FOR, IN, BREAK, CONTINUE, RETURN,
    TRUE, FALSE, ARROW, RANGE, EQ, NE, LE, GE, AND, OR, ADD_EQ, SUB_EQ, STRING_PART, ARENA, MATCH,
    SHL, SHR, STREAM, ENUM
};

typedef struct { int kind; Span span; } Token;

typedef enum {
    T_VOID, T_INT, T_FLOAT, T_BOOL, T_STRING, T_ARRAY, T_STRUCT, T_ARENA, T_OWNED, T_VIEW, T_OPTION, T_RESULT, T_OWNER, T_GENERIC, T_TUPLE, T_STREAM, T_ENUM
} TypeKind;

enum {
    HELIO_EFFECT_CONSOLE = 1,
    HELIO_EFFECT_FILESYSTEM = 2,
    HELIO_EFFECT_PROCESS = 4,
    HELIO_EFFECT_CLOCK = 8
};
typedef enum {
    N_BLOCK, N_BIND, N_EXPR, N_IF_STMT, N_LOOP, N_RANGE, N_BREAK, N_CONTINUE, N_RETURN,
    N_INT, N_REAL, N_STRING, N_BOOL, N_NAME, N_CALL, N_IF_EXPR,
    N_UNARY, N_BINARY, N_ASSIGN, N_INDEX, N_FIELD, N_ARRAY, N_STRUCT, N_INIT,
    N_TEXT, N_INTERPOLATION, N_NAMED_ARG, N_ARENA, N_TAG, N_MATCH_EXPR, N_MATCH_STMT, N_ARM, N_TRY,
    N_TUPLE, N_DESTRUCT, N_STREAM, N_PATTERN, N_FOREACH
} NodeKind;
/* Allocation policy is separate from checked source-level provenance. */
typedef enum { STORAGE_PROCESS, STORAGE_EXPLICIT, STORAGE_FUNCTION, STORAGE_ITERATION, STORAGE_RESULT } StoragePlacement;
typedef struct {
    unsigned flags;
    unsigned depth; /* 0 is the function, 1 is its outermost loop. */
} TextDemand;
typedef enum { COLLECTION_NONE, COLLECTION_EXPLICIT, COLLECTION_AUTOMATIC, COLLECTION_FRESH_CALL } CollectionForm;

#ifndef HELIO_HOSTED
struct Source { int rec_tag; char *path; HString text; };
struct Origin { Producer *sources; Flow *uses; unsigned loop_depth; bool binding; };
struct Producer { int rec_tag; Node *source; Producer *next; };
struct Flow { int rec_tag; Origin *target; Flow *next; };
struct Argument { int rec_tag; int arg_index; Node *arg_value; Argument *next; };
typedef struct { int rec_tag; Span span; } SpanRecord;
struct Module { int rec_tag; Source *source; char *path; char *alias; int state; Module *next; Import *imports; bool trusted_library; };
struct Import { int rec_tag; Source *owner; Span path; Module *module; Import *next; };
struct Type {
    int rec_tag;
    TypeKind kind;
    unsigned id;
    Span name;
    Type *element, *failure;
    int64_t length;
    Field *fields, *owner_field;
    Type *generic_params, *template;
    Type *default_type;
    Type *type_args[8];
    unsigned type_arg_count;
    Type *next;
    int order;
    bool declared, scoped_payload, owned_payload, contains_text, contains_resource;
    bool public;
    Module *module;
};
struct Field {
    int rec_tag;
    unsigned text_use;
    Span name;
    Type *type;
    Field *next;
    Node *default_value;
    size_t param_index;
    Span lifetime_name;
    Field *lifetime;
};
struct Node {
    int rec_tag;
    NodeKind kind;
    Span span;
    Node *a, *b, *c, *next, *parent;
    Type *type, *annotation;
    Type *generic_arguments[8];
    Symbol *symbol;
    Function *function;
    Argument *arguments;
    Field *parameter;
    Span name;
    int op;
    int64_t origin_depth;
    Symbol *arena;
    CollectionForm collection_form;
    Origin origin;
    StoragePlacement placement;
    Node *storage_iteration;
    bool copy_element, store_element, needs_storage_arena, copy_result, deferred_escape;
    bool mutable, stops, parsing_receiver;
};
struct Symbol {
    int rec_tag;
    Origin origin;
    TextDemand text_use;
    Span name;
    Type *type;
    bool mutable;
    unsigned id;
    Symbol *next;
    int64_t scope_depth, origin_depth;
    Symbol *arena;
    bool moved;
    bool stream_scoped;
    unsigned borrow_count;
    Symbol *borrow_source;
};
struct Function {
    int rec_tag;
    Span name;
    bool needs_storage_arena, result_arena;
    bool fresh_result, fresh_proven;
    Producer *return_sources;
    bool planning_storage, storage_planned;
    Type *result;
    Type *generic_params;
    Type *generic_arguments[8];
    Field *params;
    size_t param_count;
    Symbol *symbols;
    Node *body;
    char *native;
    char *public_name;
    char *builtin_module;
    bool math_private;
    bool public;
    int64_t effect_uses;
    int64_t effect_provides;
    Module *module;
    Span result_lifetime_name;
    Field *result_lifetime;
    Function *template;
    unsigned specialization_id;
    Function *next;
};
struct Program {
    int rec_tag;
    Source *input, *math;
    Module *modules;
    Import *imports;
    Span math_import;
    const Source *parsing;
    const char *cursor;
    int line, col;
    Token current, previous;
    Type *primitives[5], *arena_type, *owner_type, *buffer_type, *types;
    Type *io_error_type, *file_metadata_type, *process_error_type, *process_status_type, *stream_type;
    Function *functions, *entry;
    Type *generic_params;
    unsigned type_id, symbol_id, temp_id;
    int order, depth;
    bool internal, native_decl;
};
#endif

typedef HBuffer Buffer;

Span function_export_name(const Function *function);
bool is_specialization_template(Function *function);
enum ModelField {
    MF_KIND = 1,
    MF_SPAN = 2,
    MF_A = 3,
    MF_B = 4,
    MF_C = 5,
    MF_NEXT = 6,
    MF_PARENT = 7,
    MF_TYPE = 8,
    MF_ANNOTATION = 9,
    MF_GENERIC_ARGUMENTS = 10,
    MF_SYMBOL = 11,
    MF_FUNCTION = 12,
    MF_ARGUMENTS = 13,
    MF_PARAMETER = 14,
    MF_NAME = 15,
    MF_OP = 16,
    MF_ORIGIN_DEPTH = 17,
    MF_ORIGIN = 18,
    MF_ARENA = 19,
    MF_COLLECTION_FORM = 20,
    MF_PLACEMENT = 21,
    MF_STORAGE_ITERATION = 22,
    MF_COPY_ELEMENT = 23,
    MF_STORE_ELEMENT = 24,
    MF_NEEDS_STORAGE_ARENA = 25,
    MF_COPY_RESULT = 26,
    MF_DEFERRED_ESCAPE = 27,
    MF_MUTABLE = 28,
    MF_STOPS = 29,
    MF_PARSING_RECEIVER = 30,
    MF_ID = 31,
    MF_ELEMENT = 32,
    MF_FAILURE = 33,
    MF_LENGTH = 34,
    MF_FIELDS = 35,
    MF_OWNER_FIELD = 36,
    MF_GENERIC_PARAMS = 37,
    MF_TEMPLATE = 38,
    MF_DEFAULT_TYPE = 39,
    MF_TYPE_ARGS = 40,
    MF_TYPE_ARG_COUNT = 41,
    MF_ORDER = 42,
    MF_DECLARED = 43,
    MF_SCOPED_PAYLOAD = 44,
    MF_OWNED_PAYLOAD = 45,
    MF_CONTAINS_TEXT = 46,
    MF_CONTAINS_RESOURCE = 47,
    MF_PUBLIC = 48,
    MF_MODULE = 49,
    MF_TEXT_FLAGS = 50,
    MF_TEXT_DEPTH = 51,
    MF_DEFAULT_VALUE = 52,
    MF_PARAM_INDEX = 53,
    MF_LIFETIME_NAME = 54,
    MF_LIFETIME = 55,
    MF_RESULT_ARENA = 56,
    MF_FRESH_RESULT = 57,
    MF_FRESH_PROVEN = 58,
    MF_RETURN_SOURCES = 59,
    MF_PLANNING_STORAGE = 60,
    MF_STORAGE_PLANNED = 61,
    MF_RESULT = 62,
    MF_PARAMS = 63,
    MF_PARAM_COUNT = 64,
    MF_SYMBOLS = 65,
    MF_BODY = 66,
    MF_NATIVE = 67,
    MF_PUBLIC_NAME = 68,
    MF_BUILTIN_MODULE = 69,
    MF_MATH_PRIVATE = 70,
    MF_RESULT_LIFETIME_NAME = 71,
    MF_RESULT_LIFETIME = 72,
    MF_SPECIALIZATION_ID = 73,
    MF_SCOPE_DEPTH = 74,
    MF_MOVED = 75,
    MF_STREAM_SCOPED = 76,
    MF_BORROW_COUNT = 77,
    MF_BORROW_SOURCE = 78,
    MF_SOURCES = 79,
    MF_USES = 80,
    MF_LOOP_DEPTH = 81,
    MF_BINDING = 82,
    MF_SOURCE = 83,
    MF_TARGET = 84,
    MF_ARG_INDEX = 85,
    MF_ARG_VALUE = 86,
    MF_PATH = 87,
    MF_ALIAS = 88,
    MF_STATE = 89,
    MF_IMPORTS = 90,
    MF_OWNER = 91,
    MF_IMPORT_PATH = 92,
    MF_TEXT = 93,
    MF_INPUT = 94,
    MF_MATH = 95,
    MF_MODULES = 96,
    MF_TYPES = 97,
    MF_FUNCTIONS = 98,
    MF_ENTRY = 99,
    MF_PRIMITIVES = 100,
    MF_ARENA_TYPE = 101,
    MF_OWNER_TYPE = 102,
    MF_BUFFER_TYPE = 103,
    MF_IO_ERROR_TYPE = 104,
    MF_STREAM_TYPE = 105,
    MF_TYPE_ID = 106,
    MF_SYMBOL_ID = 107,
    MF_TEMP_ID = 108,
    MF_INTERNAL = 109,
    MF_NATIVE_DECL = 110,
    MF_MATH_IMPORT = 111,
    MF_DEPTH = 112,
    MF_FILE_METADATA_TYPE = 113,
    MF_PROCESS_ERROR_TYPE = 114,
    MF_PROCESS_STATUS_TYPE = 115,
    MF_STORAGE_DEPTH = 116,
    MF_RETURN_ARENA = 117,
    MF_FUNCTION_FLAGS = 118,
    MF_STORAGE_PLAN = 119,
    MF_PROVENANCE = 120,
    MF_STACK = 121,
    MF_FLAGS = 122,
    MF_BORROW_HEAD = 123,
    MF_BORROW_FRAMES = 124,
    MF_TRUSTED_LIBRARY = 125,
    MF_EFFECT_USES = 126,
    MF_EFFECT_PROVIDES = 127,
    MF_COUNT = 128
};

#ifdef HELIO_HOSTED
int64_t host_handle(void *record, HandleKind kind);
void *host_record(int64_t id, HandleKind kind);
void *host_required(int64_t id, HandleKind kind);
const char *node_kind_name(NodeKind kind);
/* Generated by compiler/model.hlo in the hosted compiler binary.  The graph
   arena, record storage, string table, and handle registry live in Helio; C
   holds only borrowed capabilities while a compilation request is active. */
HView h_f_model_graph_alloc(HArena *arena, int64_t bytes);
HArena *h_f_model_arena_create(void);
void h_f_model_arena_release(HArena *owner);
HView h_f_model_handles_create(HArena *arena, int64_t generation);
HView h_f_model_handles_grow(HArena *arena, HView old, int64_t capacity);
int64_t h_f_model_handles_capacity(HView table);
int64_t h_f_model_handles_count(HView table);
int64_t h_f_model_handles_register(HView table, int64_t kind, int64_t record);
int64_t h_f_model_handles_lookup(HView table, int64_t token, int64_t kind);
int64_t h_f_model_handles_record(HView table, int64_t token);
HView h_f_model_graph_create(HArena *m);
HView h_f_model_graph_grow(HArena *m, HView old);
int64_t h_f_model_record_new(HView g, HView h, int64_t kind);
int64_t h_f_model_field_get(HView g, HView h, int64_t token, int64_t field);
int64_t h_f_model_field_set(HView g, HView h, int64_t token, int64_t field, int64_t value);
HView h_f_model_strings_create(HArena *m);
HView h_f_model_strings_grow(HArena *m, HView old);
bool h_f_model_strings_room(HView g, HView strings);
HString h_f_model_string_get(HView g, HView h, HView strings, int64_t token, int64_t field);
int64_t h_f_model_field_string_set(HView g, HView h, HView strings, int64_t token, int64_t field, HString value);
int64_t h_f_model_field_string_index(HView g, HView h, int64_t token, int64_t field);
HString h_f_model_span_text(HView g, HView h, HView strings, int64_t token, int64_t field);
int64_t h_f_model_span_text_set(HView g, HView h, HView strings, int64_t token, int64_t field, HString value);
int64_t h_f_model_span_get_int(HView g, HView h, int64_t token, int64_t field, int64_t component);
int64_t h_f_model_span_set(HView g, HView h, int64_t token, int64_t field, int64_t source,
                           int64_t start, int64_t width, int64_t line, int64_t column);
int64_t h_f_model_array_get(HView g, HView h, int64_t token, int64_t field, int64_t index, int64_t length);
int64_t h_f_model_array_set(HView g, HView h, int64_t token, int64_t field, int64_t index, int64_t length, int64_t value);
int64_t h_f_model_argument_lookup(HView g, HView h, int64_t call, int64_t index);
int64_t h_f_model_argument_insert(HView g, HView h, int64_t call, int64_t index, int64_t value, int64_t token);
int64_t h_f_model_record_copy(HView g, HView h, int64_t dst, int64_t src);

/* Request-local C cursor over the borrowed Helio graph capability. */
HArena *compiler_graph_open(void);
void compiler_graph_close(HArena *arena);
bool compiler_graph_active(void);
HArena *compiler_graph_arena(void);

/* Helio-owned semantic/layout helpers called by hosted C adapters. */
int64_t h_f_sem_type_array(int64_t program, int64_t element, int64_t length);
int64_t h_f_sem_type_scoped(int64_t program, int64_t kind, int64_t element);
int64_t h_f_sem_type_tagged(int64_t program, int64_t element, int64_t failure,
                            int64_t source, int64_t start, int64_t width,
                            int64_t line, int64_t column, HString text);
int64_t h_f_sem_type_named(int64_t program, int64_t source, int64_t start,
                           int64_t width, int64_t line, int64_t column);
int64_t h_f_sem_type_module(int64_t program, int64_t source,
                            int64_t ms, int64_t mw, int64_t ml, int64_t mc,
                            int64_t ns, int64_t nw, int64_t nl, int64_t nc);
int64_t h_f_sem_type_find_generic_struct(int64_t program, int64_t source,
                                         int64_t start, int64_t width,
                                         int64_t line, int64_t column);
int64_t h_f_sem_type_declare_generic(int64_t program, int64_t source,
                                     int64_t start, int64_t width,
                                     int64_t line, int64_t column);
int64_t h_f_sem_type_generic_arity(int64_t type);
int64_t h_f_sem_type_is_scoped(int64_t type);
int64_t h_f_sem_type_is_move_only(int64_t type);
int64_t h_f_sem_type_forbids_copy(int64_t type);
int64_t h_f_sem_type_has_generic(int64_t type);
int64_t h_f_sem_type_uses_generic(int64_t type, int64_t parameter);
int64_t h_f_sem_type_generic_value(int64_t type, int64_t depth);
int64_t h_f_sem_specialize_type_ids(int64_t program, int64_t type,
                                    int64_t a0, int64_t a1, int64_t a2, int64_t a3,
                                    int64_t a4, int64_t a5, int64_t a6, int64_t a7);
int64_t h_f_sem_instantiate_generic_struct_ids(int64_t program, int64_t base,
                                     int64_t a0, int64_t a1, int64_t a2, int64_t a3,
                                     int64_t a4, int64_t a5, int64_t a6, int64_t a7,
                                     int64_t count, int64_t source, int64_t start,
                                     int64_t width, int64_t line, int64_t column);
void h_f_sem_finalize_generic_struct_instances(int64_t program, int64_t base);
int64_t h_f_sem_type_generic_default(int64_t program, int64_t default_type);
HString h_f_sem_type_name(int64_t type);
int64_t h_f_sem_find_field(int64_t type, HString name);
int64_t h_f_sem_type_primitive(int64_t program, int64_t kind);
int64_t h_f_sem_generic_accepts_ids(int64_t program, int64_t call, int64_t actual, int64_t expected);
int64_t h_f_sem_call_parameter_type_ids(int64_t program, int64_t call, int64_t parameter);
int64_t h_f_sem_specialize_call_id(int64_t program, int64_t call);
int64_t h_f_sem_open_array_accepts(int64_t actual, int64_t expected);
int64_t h_f_sem_is_specialization_template(int64_t function);
void h_f_sem_prepare_generic_call_ids(int64_t program, int64_t call, int64_t target);
void h_f_sem_complete_generic_call_ids(int64_t program, int64_t call, int64_t target);
void h_f_sem_borrow_begin_id(int64_t program);
int64_t h_f_sem_borrow_active_id(int64_t program);
void h_f_sem_borrow_add_id(int64_t program, int64_t node);
void h_f_sem_borrow_end_id(int64_t program);
void h_f_sem_check_unborrowed_mutation_id(int64_t program, int64_t node);
void h_f_sem_mark_moved_id(int64_t program, int64_t node);
HString h_f_sem_move_snapshot_id(int64_t program, int64_t scope);
void h_f_sem_restore_moves_id(int64_t program, int64_t scope, HString bits, bool merge);
void h_f_sem_check_program(int64_t program, bool require_entry);
void h_f_sem_automatic_collection(int64_t node);
int64_t h_f_sem_defer_escape(int64_t node, int64_t depth);
void h_f_sem_finish_value(int64_t program, int64_t node, int64_t type);
int64_t h_f_sem_binding(int64_t program, int64_t scope, int64_t node);
int64_t h_f_sem_new_symbol(int64_t program, int64_t span, int64_t type, bool mutable_flag,
                           int64_t owner, int64_t scope);
int64_t h_f_sem_scope_lookup(int64_t first, int64_t boundary, HString name);
int64_t h_f_sem_temporary_text(int64_t program, int64_t scope, int64_t node);
void h_f_sem_relocate(int64_t program, int64_t scope, int64_t source, int64_t destination);
void h_f_sem_require_parameter_arena(int64_t program, int64_t node, int64_t parameter,
                                     int64_t arena_argument);
void h_f_sem_call_provenance(int64_t program, int64_t call);
void h_f_sem_return_arena(int64_t program, int64_t expression, int64_t function);
void h_f_sem_parameter_provenance(int64_t program, int64_t scope, int64_t parameter,
                                  int64_t arena_field);
void h_f_sem_set_lifetime(int64_t scope, int64_t depth, int64_t origin);
int64_t h_f_sem_target_id(int64_t program, int64_t scope, int64_t node);
int64_t h_f_sem_receiver_target_id(int64_t program, int64_t node, int64_t type);
int64_t h_f_sem_rewrite_member_id(int64_t program, int64_t node, int64_t type);
void h_f_sem_resolve_syntax_id(int64_t program, int64_t scope, int64_t node);
int64_t h_f_sem_math_constant_check_id(int64_t program, int64_t node);
void h_f_sem_validate_match_id(int64_t program, int64_t match_node, int64_t type);
int64_t h_f_sem_enum_case_id(int64_t program, int64_t node);
void h_f_sem_native_declaration_id(int64_t program, int64_t source, int64_t start,
                                   int64_t width, int64_t line, int64_t column,
                                   int64_t params, int64_t result);
#endif

/* C accessors over the Helio-owned model records. */
int64_t record_get_kind(const void *record);
void record_set_kind(void *record, int64_t value);
Span record_get_span(const void *record);
void record_set_span(void *record, Span value);
void * record_get_a(const void *record);
void record_set_a(void *record, const void * value);
void * record_get_b(const void *record);
void record_set_b(void *record, const void * value);
void * record_get_c(const void *record);
void record_set_c(void *record, const void * value);
void * record_get_next(const void *record);
void record_set_next(void *record, const void * value);
void * record_get_parent(const void *record);
void record_set_parent(void *record, const void * value);
void * record_get_type(const void *record);
void record_set_type(void *record, const void * value);
void * record_get_annotation(const void *record);
void record_set_annotation(void *record, const void * value);
Type *record_array_get_generic_arguments(const void *record, int64_t index);
void record_array_set_generic_arguments(void *record, int64_t index, Type *value);
void * record_get_symbol(const void *record);
void record_set_symbol(void *record, const void * value);
void * record_get_function(const void *record);
void record_set_function(void *record, const void * value);
void * record_get_arguments(const void *record);
void record_set_arguments(void *record, const void * value);
void * record_get_parameter(const void *record);
void record_set_parameter(void *record, const void * value);
Span record_get_name(const void *record);
void record_set_name(void *record, Span value);
int64_t record_get_op(const void *record);
void record_set_op(void *record, int64_t value);
int64_t record_get_origin_depth(const void *record);
void record_set_origin_depth(void *record, int64_t value);
void * record_get_arena(const void *record);
void record_set_arena(void *record, const void * value);
int64_t record_get_collection_form(const void *record);
void record_set_collection_form(void *record, int64_t value);
int64_t record_get_placement(const void *record);
void record_set_placement(void *record, int64_t value);
void * record_get_storage_iteration(const void *record);
void record_set_storage_iteration(void *record, const void * value);
bool record_get_copy_element(const void *record);
void record_set_copy_element(void *record, bool value);
bool record_get_store_element(const void *record);
void record_set_store_element(void *record, bool value);
bool record_get_needs_storage_arena(const void *record);
void record_set_needs_storage_arena(void *record, bool value);
bool record_get_copy_result(const void *record);
void record_set_copy_result(void *record, bool value);
bool record_get_deferred_escape(const void *record);
void record_set_deferred_escape(void *record, bool value);
bool record_get_mutable(const void *record);
void record_set_mutable(void *record, bool value);
bool record_get_stops(const void *record);
void record_set_stops(void *record, bool value);
bool record_get_parsing_receiver(const void *record);
void record_set_parsing_receiver(void *record, bool value);
int64_t record_get_id(const void *record);
void record_set_id(void *record, int64_t value);
void * record_get_element(const void *record);
void record_set_element(void *record, const void * value);
void * record_get_failure(const void *record);
void record_set_failure(void *record, const void * value);
int64_t record_get_length(const void *record);
void record_set_length(void *record, int64_t value);
void * record_get_fields(const void *record);
void record_set_fields(void *record, const void * value);
void * record_get_owner_field(const void *record);
void record_set_owner_field(void *record, const void * value);
void * record_get_generic_params(const void *record);
void record_set_generic_params(void *record, const void * value);
void * record_get_template(const void *record);
void record_set_template(void *record, const void * value);
void * record_get_default_type(const void *record);
void record_set_default_type(void *record, const void * value);
Type *record_array_get_type_args(const void *record, int64_t index);
void record_array_set_type_args(void *record, int64_t index, Type *value);
int64_t record_get_type_arg_count(const void *record);
void record_set_type_arg_count(void *record, int64_t value);
int64_t record_get_order(const void *record);
void record_set_order(void *record, int64_t value);
bool record_get_declared(const void *record);
void record_set_declared(void *record, bool value);
bool record_get_scoped_payload(const void *record);
void record_set_scoped_payload(void *record, bool value);
bool record_get_owned_payload(const void *record);
void record_set_owned_payload(void *record, bool value);
bool record_get_contains_text(const void *record);
void record_set_contains_text(void *record, bool value);
bool record_get_contains_resource(const void *record);
void record_set_contains_resource(void *record, bool value);
bool record_get_public(const void *record);
void record_set_public(void *record, bool value);
void * record_get_module(const void *record);
void record_set_module(void *record, const void * value);
int64_t record_get_text_flags(const void *record);
void record_set_text_flags(void *record, int64_t value);
int64_t record_get_text_depth(const void *record);
void record_set_text_depth(void *record, int64_t value);
void * record_get_default_value(const void *record);
void record_set_default_value(void *record, const void * value);
int64_t record_get_param_index(const void *record);
void record_set_param_index(void *record, int64_t value);
Span record_get_lifetime_name(const void *record);
void record_set_lifetime_name(void *record, Span value);
void * record_get_lifetime(const void *record);
void record_set_lifetime(void *record, const void * value);
bool record_get_result_arena(const void *record);
void record_set_result_arena(void *record, bool value);
bool record_get_fresh_result(const void *record);
void record_set_fresh_result(void *record, bool value);
bool record_get_fresh_proven(const void *record);
void record_set_fresh_proven(void *record, bool value);
void * record_get_return_sources(const void *record);
void record_set_return_sources(void *record, const void * value);
bool record_get_planning_storage(const void *record);
void record_set_planning_storage(void *record, bool value);
bool record_get_storage_planned(const void *record);
void record_set_storage_planned(void *record, bool value);
void * record_get_result(const void *record);
void record_set_result(void *record, const void * value);
void * record_get_params(const void *record);
void record_set_params(void *record, const void * value);
int64_t record_get_param_count(const void *record);
void record_set_param_count(void *record, int64_t value);
void * record_get_symbols(const void *record);
void record_set_symbols(void *record, const void * value);
void * record_get_body(const void *record);
void record_set_body(void *record, const void * value);
char * record_get_native(const void *record);
void record_set_native(void *record, const char * value);
char * record_get_public_name(const void *record);
void record_set_public_name(void *record, const char * value);
char * record_get_builtin_module(const void *record);
void record_set_builtin_module(void *record, const char * value);
bool record_get_math_private(const void *record);
void record_set_math_private(void *record, bool value);
int64_t record_get_effect_uses(const void *record);
void record_set_effect_uses(void *record, int64_t value);
int64_t record_get_effect_provides(const void *record);
void record_set_effect_provides(void *record, int64_t value);
Span record_get_result_lifetime_name(const void *record);
void record_set_result_lifetime_name(void *record, Span value);
void * record_get_result_lifetime(const void *record);
void record_set_result_lifetime(void *record, const void * value);
int64_t record_get_specialization_id(const void *record);
void record_set_specialization_id(void *record, int64_t value);
int64_t record_get_scope_depth(const void *record);
void record_set_scope_depth(void *record, int64_t value);
bool record_get_moved(const void *record);
void record_set_moved(void *record, bool value);
bool record_get_stream_scoped(const void *record);
void record_set_stream_scoped(void *record, bool value);
int64_t record_get_borrow_count(const void *record);
void record_set_borrow_count(void *record, int64_t value);
void * record_get_borrow_source(const void *record);
void record_set_borrow_source(void *record, const void * value);
void * record_get_sources(const void *record);
void record_set_sources(void *record, const void * value);
void * record_get_uses(const void *record);
void record_set_uses(void *record, const void * value);
int64_t record_get_loop_depth(const void *record);
void record_set_loop_depth(void *record, int64_t value);
bool record_get_binding(const void *record);
void record_set_binding(void *record, bool value);
void * record_get_source(const void *record);
void record_set_source(void *record, const void * value);
void * record_get_target(const void *record);
void record_set_target(void *record, const void * value);
int64_t record_get_arg_index(const void *record);
void record_set_arg_index(void *record, int64_t value);
void * record_get_arg_value(const void *record);
void record_set_arg_value(void *record, const void * value);
char * record_get_path(const void *record);
void record_set_path(void *record, const char * value);
char * record_get_alias(const void *record);
void record_set_alias(void *record, const char * value);
bool record_get_trusted_library(const void *record);
void record_set_trusted_library(void *record, bool value);
int64_t record_get_state(const void *record);
void record_set_state(void *record, int64_t value);
void * record_get_imports(const void *record);
void record_set_imports(void *record, const void * value);
void * record_get_owner(const void *record);
void record_set_owner(void *record, const void * value);
Span record_get_import_path(const void *record);
void record_set_import_path(void *record, Span value);
HString record_get_text(const void *record);
void record_set_text(void *record, HString value);
void * record_get_input(const void *record);
void record_set_input(void *record, const void * value);
void * record_get_math(const void *record);
void record_set_math(void *record, const void * value);
void * record_get_modules(const void *record);
void record_set_modules(void *record, const void * value);
void * record_get_types(const void *record);
void record_set_types(void *record, const void * value);
void * record_get_functions(const void *record);
void record_set_functions(void *record, const void * value);
void * record_get_entry(const void *record);
void record_set_entry(void *record, const void * value);
Type *record_array_get_primitives(const void *record, int64_t index);
void record_array_set_primitives(void *record, int64_t index, Type *value);
void * record_get_arena_type(const void *record);
void record_set_arena_type(void *record, const void * value);
void * record_get_owner_type(const void *record);
void record_set_owner_type(void *record, const void * value);
void * record_get_buffer_type(const void *record);
void record_set_buffer_type(void *record, const void * value);
void * record_get_io_error_type(const void *record);
void record_set_io_error_type(void *record, const void * value);
void * record_get_file_metadata_type(const void *record);
void record_set_file_metadata_type(void *record, const void * value);
void * record_get_process_error_type(const void *record);
void record_set_process_error_type(void *record, const void * value);
void * record_get_process_status_type(const void *record);
void record_set_process_status_type(void *record, const void * value);
void * record_get_stream_type(const void *record);
void record_set_stream_type(void *record, const void * value);
int64_t record_get_type_id(const void *record);
void record_set_type_id(void *record, int64_t value);
int64_t record_get_symbol_id(const void *record);
void record_set_symbol_id(void *record, int64_t value);
int64_t record_get_temp_id(const void *record);
void record_set_temp_id(void *record, int64_t value);
bool record_get_internal(const void *record);
void record_set_internal(void *record, bool value);
bool record_get_native_decl(const void *record);
void record_set_native_decl(void *record, bool value);
Span record_get_math_import(const void *record);
void record_set_math_import(void *record, Span value);
int64_t record_get_depth(const void *record);
void record_set_depth(void *record, int64_t value);

Origin *record_get_origin(const void *record);
void record_set_origin(void *record, const void *value);
TextDemand record_get_text_use(void *record);
void record_set_text_use(void *record, TextDemand value);
void *record_arguments_get(void *call, int64_t index);
void record_arguments_set(void *call, int64_t index, void *value);
void *record_new_record(int64_t kind);
void *record_new_source(const char *path, HString text);
void record_copy(void *dst, void *src);
Span record_get_import_path_span(void *record);
void record_set_import_path_span(void *record, Span value);
int64_t record_bump_type_id(void *record);
int64_t record_bump_symbol_id(void *record);
int64_t record_bump_temp_id(void *record);
int64_t record_bump_order(void *record);
int64_t record_bump_param_count(void *record);
void record_add_borrow_count(void *record, int64_t delta);

void *allocate(size_t len);
char *format(const char *pattern, ...);
void append(Buffer *buffer, const char *pattern, ...);
bool same(Span lhs, Span rhs);
bool is(Span span, const char *name);
int effect_bit_for_span(Span name);
char *effect_list_text(unsigned mask);
Span whole(Program *program);
char *diagnostic(Program *program, Span span, const char *message);
char *diagnostic_path(Program *program, Span span, const char *message, const char *path);
void error(Program *program, Span span, const char *pattern, ...);
const char *spelling(int kind);
Type *primitive(Program *program, TypeKind kind);
Type *array_type(Program *program, Type *element, int64_t length);
Type *scoped_type(Program *program, TypeKind kind, Type *element);
Type *tagged_type(Program *program, Type *element, Type *failure, Span span);
bool type_is_scoped(const Type *type);
bool type_forbids_copy(const Type *type);
bool type_is_move_only(const Type *type);
Field *find_field(Type *type, Span name);
Function *find_function(Program *program, Span name);
void install_builtins(Program *program);
void import_module(Program *program, Span name);
void import_path(Program *program, Span path);
void load_import_module(Program *program, Import *entry);
Module *module_for_source(Program *program, const Source *source);
Module *find_module(Program *program, Span name);
void require_new_function(Program *program, Span name);
void native_begin(Program *program, Span name);
void native_declaration(Program *program, Span name, Field *params, Type *result,
                        unsigned uses, unsigned provides);
void parse(Program *program, const Source *source);
void init_program(Program *program);
Type *named_type(Program *program, Span name);
Type *declare_generic_type(Program *program, Span name);
bool type_has_generic(Type *type);
bool type_uses_generic(Type *type, Type *parameter);
Type *specialize_type(Program *program, Type *type, Type **arguments);
bool generic_value_type(Type *type, unsigned depth);
Type *instantiate_generic_struct(Program *program, Type *base, Type **arguments,
                                  unsigned count, Span site);
Type *find_generic_struct(Program *program, Span name);
void finalize_generic_struct_instances(Program *program, Type *base);
void check(Program *program);
void check_module(Program *program);
void generate(Program *program, Buffer *output);

/* Bootstrap-only source loading and emission (stage0/seed_compile.c). */
HString helio_emit_source(HString path, bool internal);
void h_compiler_reset_parser(void);
void h_compiler_reset_checker(void);

#endif
