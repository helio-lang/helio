# Self-hosting workstream

Part of the [Helio feature checklist](../../features.md). This completed
workstream record is also indexed from [completed milestones](../completed.md).
The hosted compiler owns its data model, semantic and layout policy, C99
emission, source/module loading, request-local checking/LSP transport, and CLI
dispatch in Helio ([compiler architecture](../../internals/compiler-architecture.md)).
Stage 0 is a minimal bootstrap-only C seed that builds Stage 1, plus the shared
C99 runtime/host shim.

- [x] **SH1. Compiler data model in Helio.** Implement compiler-owned AST,
      type, symbol, field, function, call-slot, scope, span, and module records
      in `compiler/*.hlo` using Helio value, arena, array, and generic
      facilities. Remove compiler state from C bridge handles.

      `compiler/model.hlo` owns the hosted compiler data model: variable-width
      records in a Helio-owned graph array, an authoritative layout table for
      record kinds and fields, string and span storage, `Program` and `Source`
      collections, links, argument slots, record copying, graph/string growth,
      and the generation-tagged handle registry. Hosted C has opaque record
      types and calls generated model accessors using borrowed graph
      capabilities; bridge, parser, checker, diagnostics, and codegen traversal
      use those accessors with zero/wrong-kind/invalid/stale validation before
      access. Stages 1–2 use the Helio-owned graph; Stage 0 keeps compact C
      value records only for the bootstrap seed subset. See
      [ADR 0048](../../internals/decisions/0048-authoritative-helio-compiler-records.md).
- [x] **SH2. Semantic and layout helpers in Helio.** Move float-literal
      validation, type interning and equality, generic specialization and
      cloning, aggregate layout, move/borrow snapshots, declaration validation,
      entry discovery, and placement analysis into Helio without C semantic
      helpers.

      Verified in Stages 0–2: `compiler/semantics.hlo` now owns type
      predicates/equality/interning, generic specialization and cloning,
      aggregate ordering and owner/lifetime validation, move and borrow
      snapshots, declaration validation, entry discovery, name/receiver and
      exhaustive-match resolution, and automatic text/collection placement
      analysis over the SH1 model graph through narrow `compiler_model_*`
      primitives. Hosted float-literal validation remains in
      `compiler/parser.hlo` over the bounded `runtime/helio_rt.h` primitive;
      Stage 0 seed parsing and emit-c value conversion use the same primitive.
      Hosted semantic and checker bridge policy moved into Helio
      (`compiler/bridge.hlo`) during SH4; Stage 0 retains compact C seed
      implementations only for its bootstrap subset. Hosted C no longer
      implements semantic/layout helper policy. Focused regression
      cases cover semantic helpers, borrow snapshots, and model layout kinds,
      and the full suite, placement report, and bootstrap parity pass.
- [x] **SH3. C99 emission in Helio.** Implement ordered AST lowering,
      declaration and aggregate emission, statement and control-flow lowering,
      temporaries, cleanup scopes, calls, and translation-unit assembly in
      Helio. The hosted compiler must not use a C code-generation traversal.

      Verified in Stages 0–2: `compiler/codegen_c.hlo` owns the complete
      ordered C99 traversal over the Helio model graph, including type and
      aggregate declarations, return-shape typedefs, function declarations and
      bodies, statements and control flow, temporaries, arena and stream
      cleanup scopes, calls and builtin lowering, interpolation, trap
      diagnostics, and translation-unit assembly. At SH3 landing, hosted
      `stage0/codegen.c` held only the output stream bridge and `generate`
      adapter; SH4 moved the stream binding into narrow
      `runtime/helio_host.h` bindings, and the original C traversal remains
      compiled solely into the Stage 0 bootstrap seed. Narrow
      request-scoped bridge primitives provide durable graph string copies,
      C99 hex float literal spelling, and streamed output; SH5 moved line
      indentation policy into `compiler/codegen_c.hlo`.
      Generated C, diagnostics, placement reports, and native behavior match
      Stage 0 byte for byte, and focused SH3 emission regression coverage
      covers the migrated traversal. Verified with `make test` (618 cases plus
      storage placement and book project/diagnostic checks), `make docs-check`
      (132 canonical reference pages), and `make bootstrap-check` (591 cases
      per stage; compiler C, fixture C, diagnostics, and native behavior agree
      across Stages 0–2). See
      [ADR 0053](../../internals/decisions/0053-c99-emission-in-helio.md).
- [x] **SH4. Host services, check, and LSP in Helio.** Implement source
      loading, module resolution, overlays, request-local checking, temporary
      files, process spawning and `cc` invocation, and stdio LSP transport
      through Helio code and declared native/runtime bindings. Hosted Stage 1
      and Stage 2 binaries link no `stage0/` compiler support files.

      Verified in Stages 0–2: `compiler/program.hlo` owns program setup and the
      native intrinsic catalog; `compiler/bridge.hlo` owns the former parser,
      checker, and diagnostic adapter policy over the model graph;
      `compiler/compile.hlo` owns source loading, overlay canonicalization,
      module resolution, parser orchestration, request-local check recovery,
      temporary files, compiler-internal process/`cc` invocation, and the
      `helio check` CLI; and `compiler/lsp.hlo` owns JSON/JSON-RPC validation,
      stdio framing, document overlays, position conversion, debounced
      checking, and diagnostic publication. `runtime/helio_host.h` contains
      only narrow internal runtime bindings for borrowed model-context
      marshalling, the C99 output stream, request-local error guards, and
      OS/process/stdio/time services. Stage 1 and Stage 2 compile one generated
      C unit against `runtime/` only, link no `stage0/` compiler support files,
      and retain Stage 0–2 parity for compiler C, fixture C, diagnostics,
      overlays, check, LSP, and native behavior. See
      [ADR 0054](../../internals/decisions/0054-host-services-check-and-lsp-in-helio.md).
- [x] **SH5. Minimal seed and full bootstrap fixpoint.** Reduce Stage 0 to the
      bootstrap-only subset needed to build Stage 1. Prove Stage 1 → Stage 2
      fixpoint with byte-identical compiler C and matching native behavior
      across the complete hosted suite, including local source modules,
      `helio check`, and LSP. Bootstrap output must report no retained C
      compiler logic beyond the runtime/host shim. Supersede ADR 0009 if the
      seed no longer runs the full language suite.

      Stage 0 is now a bootstrap-only C seed (`stage0/common.c`,
      `seed_parser.c`, `checker.c`, `codegen.c`, `seed_compile.c`, and
      `driver.c`, plus `stage0/helio.h`). It accepts one root unit plus the
      bundled `arena`, `array`, `buffer`, `io`, `process`, and `text` imports
      in internal build/emit-c mode, and rejects public CLI commands, local
      source modules, `math`/`path`/`hash` imports, overlays, check, and LSP. Its
      concrete language subset is limited to the syntax/semantics actually used
      by the compiler bundle and bundled imports; unused C policy for enums,
      stream scopes, `?`, tags, nested/qualified matches, collection `for`,
      tuple assignment/literal destructuring, open arrays, generic defaults,
      qualified types, stream API calls, math builtins, and local-module lookup
      was removed. Dead C bridge and service files (`stage0/check.c`, `lsp.c`,
      `parser.c`, and `semantics.c`) and hosted-only adapters were removed;
      `tests/seed-subset.sh` enforces the import/CLI subset, bundled-import
      acceptance, and focused negative examples for each rejected feature.
      Model allocation/handle-growth/origin/copy policy moved to
      `compiler/context.hlo`, and output-line indentation moved to
      `compiler/codegen_c.hlo`; `runtime/helio_host.h` retains only narrow
      context marshalling primitives, the request-error guard, the codegen
      output stream buffer, and OS/process/stdio/time bindings.
      `tests/host-shim.sh` machine-verifies exact allowlists for the retained
      header surface and the hosted compiler C include/dependency closure; its
      limit is the C header/translation-unit boundary, not semantic auditing of
      Helio modules (covered by the fixpoint and full suite). The bootstrap
      oracle (`tests/bootstrap.sh`) runs the complete hosted regression suite,
      including local modules, check, and LSP, on Stages 1 and 2 with no
      `HELIO_BOOTSTRAP_SEED` omissions, and compares compiler C, fixture C,
      diagnostics, and native behavior. Stage 0–2 compiler C remains
      byte-identical. Verified with `make test` (620 cases plus seed subset,
      placement, model, book project, and book diagnostic checks),
      `make docs-check` (132 canonical reference pages), and
      `make bootstrap-check` (620 full hosted cases per stage). ADR 0009 is
      superseded by
      [ADR 0055](../../internals/decisions/0055-bootstrap-seed-subset-and-hosted-fixpoint.md).

