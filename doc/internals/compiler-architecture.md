# Compiler architecture

## Pipeline

```text
.hlo source
  -> source loading / spans (C)
  -> Helio model record shapes + parser policy -> C-backed AST and type records
  -> checker policy (Helio) + C-backed type/layout helpers
  -> Helio emission helpers + ordered C lowering
  -> C99 translation unit -> cc/clang/gcc -> native executable
```

`stage0/check.c` owns source loading, module resolution, overlays, and the
shared check/emit frontend setup (`helio_check` and `helio_emit_source`);
`stage0/driver.c` exposes `h_compiler_emit`, native process invocation, and CLI
dispatch. `stage0/lsp.c` implements the stdio LSP transport and document
diagnostics using `helio_check`. `stage0/helio.h` is the shared internal ABI:
it defines `Program`, `Node`, `Type`, `Symbol`, `Function`, spans, and their
relationships.

Stage 0 is `helio_stage0`: C support files plus `stage0/seed_parser.c`. Stage 1 (`helio`) is produced by compiling the concatenated `compiler/*.hlo` bundle with Stage 0. Stage 2 recompiles that same bundle with Stage 1. The order of the wildcard bundle is therefore part of the hosted compiler build contract.

## Component boundaries

| Area | Primary source | Boundary / invariant |
| --- | --- | --- |
| Seed frontend | `stage0/seed_parser.c` | Only Stage 0 parses directly in C. |
| Hosted model | `compiler/model.hlo` | Defines Helio value records and constructors for spans, nodes, types, fields, functions, symbols, call slots, scopes, modules, and imports, plus a generic arena-owned record store. `ParseNode`, `ParseList`, and `CheckContext` use this file. Hosted model functions create/release a request graph arena and zero-allocate the C `Program` root, records, and bridge handle entries from it across callbacks; field layout/mutation and traversal still remain C work. |
| Hosted frontend | `compiler/lexer.hlo`, `compiler/parser.hlo` | Makes token and grammar decisions through the bridge. |
| Diagnostics | `compiler/diagnostics.hlo`, `stage0/common.c` | Every frontend failure retains a source span and caret diagnostic. |
| Semantic policy | `compiler/checker.hlo` | Applies language rules; C still owns record field layout/mutation, interning, and some layouts. |
| C emission | `compiler/codegen_c.hlo`, `stage0/codegen.c` | Hosted helpers spell selected constructs; C walks ordered ASTs and performs aggregate/control-flow lowering. |
| CLI and host services | `compiler/driver.hlo`, `stage0/driver.c`, `stage0/check.c`, `stage0/lsp.c` | Helio dispatches commands; C performs filesystem, process, temporary-file, `cc`, request-local checking/overlays, and stdio LSP work. |

The hosted modules intentionally rely on `compiler_*` bridge functions declared in `stage0/helio_host.h`. They are not a stable user API. Hosted handles are typed, generation-tagged integer identities in request-local bridge tables; validation rejects zero required records, wrong kinds, invalid indices, and stale sessions before dereferencing. Record storage, the `Program` root, and handle-table entries are allocated in one Helio-owned request graph arena created and released by `compiler/model.hlo` functions across the frontend/checker callbacks; C holds only a borrowed arena cursor during the request and rejects nested or mismatched graph sessions. C records still cache their checker handles and own field layout, mutation, and traversal pending the rest of SH1. Do not change a bridge handle, enum number, or struct layout without updating both C and Helio and proving bootstrap parity.

## Change checklist

A grammar change generally touches lexer, parser, seed parser, references, syntax highlighting, fixtures, and bootstrap. A semantic rule usually touches checker policy and C bridge helpers, then negative diagnostics. A generated representation change also touches C codegen and `runtime/helio_rt.h`. Keep Stage 0 sufficient to build the hosted bundle; it is a seed, not an alternate product compiler.

Known boundary: the project is partially, not fully, self-hosted. C retains storage, parts of code generation, float validation, type/layout operations, import/file/process services, and bootstrap orchestration. See [bootstrap](bootstrap.md) and the [self-hosting milestone](../../ROADMAP.md#self-hosting-milestone-in-0x).
