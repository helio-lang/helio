# Compiler architecture

## Pipeline

```text
.hlo source
  -> source loading / spans (C)
  -> Helio model record shapes + parser policy -> Helio-owned AST and type records
  -> checker policy and semantic/layout helpers (Helio) + model accessors
  -> Helio ordered C99 emission over the model graph
  -> C99 translation unit -> cc/clang/gcc -> native executable
```

`stage0/check.c` owns source loading, module resolution, overlays, and the
shared check/emit frontend setup (`helio_check` and `helio_emit_source`);
`stage0/driver.c` exposes `h_compiler_emit`, native process invocation, and CLI
dispatch. `stage0/lsp.c` implements the stdio LSP transport and document
diagnostics using `helio_check`. `stage0/helio.h` is the shared internal ABI:
hosted builds see opaque `Program`, `Node`, `Type`, `Symbol`, `Function`,
`Field`, `Source`, and span record types plus generated model accessors;
Stage 0 defines its compact seed value records only when `HELIO_HOSTED` is
absent.

Stage 0 is `helio_stage0`: C support files plus `stage0/seed_parser.c`. Stage 1 (`helio`) is produced by compiling the concatenated `compiler/*.hlo` bundle with Stage 0. Stage 2 recompiles that same bundle with Stage 1. The order of the wildcard bundle is therefore part of the hosted compiler build contract.

## Component boundaries

| Area | Primary source | Boundary / invariant |
| --- | --- | --- |
| Seed frontend | `stage0/seed_parser.c` | Only Stage 0 parses directly in C. |
| Hosted model | `compiler/model.hlo` | Authoritative hosted record definitions, layout table, graph and string tables, `Program`/`Source` collections, links, record construction/mutation/copying, and typed handle registry across callbacks. Hosted C has opaque record types and generated accessors over borrowed graph capabilities; Stage 0 keeps compact C value records only as the bootstrap seed. |
| Hosted frontend | `compiler/lexer.hlo`, `compiler/parser.hlo` | Makes token and grammar decisions through the bridge. |
| Diagnostics | `compiler/diagnostics.hlo`, `stage0/common.c` | Every frontend failure retains a source span and caret diagnostic. |
| Semantic policy | `compiler/checker.hlo`, `compiler/semantics.hlo` | Applies language rules and owns type predicates/interning, generic specialization/cloning, aggregate ordering, move/borrow snapshots, declaration/entry validation, name/match resolution, and placement analysis over the model graph; C retains thin bridge adapters and seed-only implementations. |
| C emission | `compiler/codegen_c.hlo`, `stage0/codegen.c` | Helio walks ordered ASTs and owns declarations, aggregates, control flow, temporaries, cleanup scopes, calls, diagnostics, and translation-unit assembly; hosted C streams generated text into the active output buffer, while the C traversal remains only in the Stage 0 seed. |
| CLI and host services | `compiler/driver.hlo`, `stage0/driver.c`, `stage0/check.c`, `stage0/lsp.c` | Helio dispatches commands; C performs filesystem, process, temporary-file, `cc`, request-local checking/overlays, and stdio LSP work. |

The hosted modules intentionally rely on `compiler_*` bridge functions declared in `stage0/helio_host.h`. They are not a stable user API. Hosted handles are typed, generation-tagged integer identities stored in a Helio-owned table in the request graph arena; Helio model functions register, deduplicate, grow, and validate them, rejecting zero required records, wrong kinds, invalid indices, and stale sessions before C dereferences any record. Record storage, the `Program` root, and handle-table and string-table storage live in a Helio-owned request graph created and released by `compiler/model.hlo` across frontend/checker callbacks; hosted C holds only borrowed descriptors during the request, has no record field layouts, and rejects nested or mismatched graph sessions. The parser, checker, diagnostics, bridge, and Helio codegen traversal access authoritative records through generated model accessors. Do not change a bridge handle, enum number, model field key, or layout table entry without updating both C and Helio and proving bootstrap parity.

## Change checklist

A grammar change generally touches lexer, parser, seed parser, references, syntax highlighting, fixtures, and bootstrap. A semantic rule usually touches checker policy and C bridge helpers, then negative diagnostics. A generated representation change also touches C codegen and `runtime/helio_rt.h`. Keep Stage 0 sufficient to build the hosted bundle; it is a seed, not an alternate product compiler.

Known boundary: the project is partially, not fully, self-hosted. The hosted data model, semantic/layout helpers, and ordered C99 emission are Helio-owned (SH1–SH3 complete); C still retains module/source loading, request-local checking/LSP transport, import/file/process services, thin bridge adapters, and bootstrap orchestration (SH4–SH5), and Stage 0 retains compact bootstrap seed records and the seed C codegen traversal (SH5). Float-literal validation remains Helio-owned over the shared bounded `strtod` status primitive in `runtime/helio_rt.h`. See [bootstrap](bootstrap.md) and the [self-hosting milestone](../../ROADMAP.md#self-hosting-milestone-in-0x).
