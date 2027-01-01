# Compiler architecture

## Pipeline

```text
.hlo source
  -> source loading / overlays / module resolution (Helio)
  -> Helio model record shapes + parser policy -> Helio-owned AST and type records
  -> checker policy and semantic/layout helpers (Helio) + narrow model primitives
  -> post-check function effect contract pass (Hosted Helio)
  -> Helio ordered C99 emission over the model graph
  -> C99 translation unit -> cc/clang/gcc -> native executable
```

Hosted source loading, overlays, module resolution, parser/checker bridge
policy, builtin catalog setup, request-local checking, temporary files, process
spawning and `cc` invocation, and stdio LSP transport live in Helio modules
`compiler/program.hlo`, `compiler/bridge.hlo`, `compiler/compile.hlo`,
`compiler/lsp.hlo`, and `compiler/driver.hlo`. `runtime/helio_host.h` is a
private internal header included only by internal compiler builds: it marshals
borrowed model-context descriptors to generated Helio model functions, exposes
the C99 output stream and request-local error guard, and wraps narrow OS,
process, temporary-file, stdio, and time services. Hosted Stages 1 and 2
compile a single generated C translation unit against `runtime/` only and link
no `stage0/` compiler support files.

`stage0/helio.h` remains the compact seed ABI for `helio_stage0`, whose
bootstrap-only parser, checker, codegen, source loader, and driver build Stage
1 from one root unit plus the bundled standard-library imports used by
`compiler/*.hlo`. Local modules, check, LSP, public CLI commands, and overlays
are hosted-only.

Stage 0 is `helio_stage0`: C support files plus `stage0/seed_parser.c` and
`stage0/seed_compile.c`. Stage 1 (`helio`) is produced by compiling the
concatenated `compiler/*.hlo` bundle with Stage 0. Stage 2 recompiles that same
bundle with Stage 1. The order of the wildcard bundle is therefore part of the
hosted compiler build contract.

## Component boundaries

| Area | Primary source | Boundary / invariant |
| --- | --- | --- |
| Bootstrap seed | `stage0/common.c`, `seed_parser.c`, `checker.c`, `codegen.c`, `seed_compile.c`, `driver.c` | Bootstrap-only C parser/checker/codegen and single-root/bundled-import loader for the concrete compiler-input subset; internal build/emit-c only, enforced by `tests/seed-subset.sh` and the host-shim allowlist check. |
| Hosted model and context | `compiler/model.hlo`, `compiler/context.hlo` | Authoritative hosted record definitions, layout table, graph and string tables, `Program`/`Source` collections, runtime state record, links, record construction/mutation/copying, typed handle registry across callbacks, and allocation/growth/origin/copy policy. |
| Hosted frontend and bridge | `compiler/lexer.hlo`, `compiler/parser.hlo`, `compiler/bridge.hlo` | Makes token, grammar, span, AST-construction, and checker-bridge decisions in Helio over model primitives. |
| Diagnostics | `compiler/diagnostics.hlo`, `compiler/bridge.hlo` | Every frontend failure retains a source span and caret diagnostic; structured check results carry byte offsets. |
| Program and catalog | `compiler/program.hlo` | Builds primitive, buffer, tagged, and stream types, installs public and internal native intrinsic signatures and their runtime-owned effect contracts, and validates bundled `@provides` declarations against them. |
| Semantic policy | `compiler/checker.hlo`, `compiler/semantics.hlo` | Applies language rules and owns type predicates/interning, generic specialization/cloning, aggregate ordering, move/borrow snapshots, declaration/entry validation, name/match resolution, placement analysis, and the post-check effect-contract pass over the model graph. |
| C emission | `compiler/codegen_c.hlo` | Helio walks ordered ASTs and owns declarations, aggregates, control flow, temporaries, cleanup scopes, calls, indentation, diagnostics, and translation-unit assembly; runtime host streaming only appends text. |
| Host services, check, and LSP | `compiler/compile.hlo`, `compiler/lsp.hlo`, `compiler/driver.hlo`, `runtime/helio_host.h` | Helio owns source/module loading, overlays, check recovery, temporary files, process/`cc` policy, CLI dispatch, and LSP JSON/framing/diagnostics policy; the runtime header supplies narrow native/OS bindings. |

The hosted modules call narrow internal `compiler_*`, `compiler_model_*`, and
`host_*` runtime bindings declared in `runtime/helio_host.h`. They are not a
stable user API. Hosted handles are typed, generation-tagged integer identities
stored in a Helio-owned table in the request graph arena; Helio model functions
register, deduplicate, grow, and validate them, rejecting zero required
records, wrong kinds, invalid indices, and stale sessions before access. Record
storage, the `Program` root, parser/checker runtime state, and handle-table and
string-table storage live in a Helio-owned request graph created and released by
`compiler/model.hlo` across frontend/checker callbacks. Do not change a bridge
handle, enum number, model field key, or layout table entry without updating
the Helio model, runtime host header, seed ABI where affected, and proving
bootstrap parity.

## Change checklist

A grammar change generally touches lexer, parser, seed parser, references, syntax highlighting, fixtures, and bootstrap. A semantic rule usually touches Helio checker/bridge policy and negative diagnostics. A generated representation change also touches Helio C99 emission, the seed emitter where parity requires it, and `runtime/helio_rt.h`. Keep Stage 0 sufficient to build the hosted bundle; it is a seed, not an alternate product compiler.

Known boundary: the hosted compiler is self-hosted in Helio. The hosted data
model, context allocation/copy policy, semantic/layout helpers, ordered C99
emission, native catalog, host services, request-local checking/overlays, and
stdio LSP transport are Helio-owned (SH1–SH5 complete). Hosted Stages 1 and 2
link only `runtime/helio_host.h` (narrow model-context marshalling, request
error guard, output stream buffer, and OS/process/stdio/time bindings) and no
`stage0/` compiler support files. Stage 0 retains only the bootstrap-only C
seed subset used to build Stage 1. See
[ADR 0054](decisions/0054-host-services-check-and-lsp-in-helio.md),
[ADR 0055](decisions/0055-bootstrap-seed-subset-and-hosted-fixpoint.md),
[bootstrap](bootstrap.md), and the
[self-hosting milestone](../../ROADMAP.md#self-hosting-milestone-in-0x).
