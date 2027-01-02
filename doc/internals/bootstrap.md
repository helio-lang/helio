# Bootstrap and self-hosting

`tests/bootstrap.sh` is the bootstrap oracle. It compiles the minimal C seed
from `stage0/common.c`, `seed_parser.c`, `checker.c`, `codegen.c`,
`seed_compile.c`, and `driver.c`; concatenates `compiler/*.hlo`; runs the seed
subset gate; builds Stage 1 with Stage 0; then builds Stage 2 with Stage 1.

```text
C bootstrap seed -> Stage 0
Stage 0 + compiler bundle -> Stage 1
Stage 1 + same bundle     -> Stage 2
```

## Stage 0 bootstrap seed subset

Stage 0 is intentionally not a product compiler. Its enforced subset is:

- one root compilation unit plus the bundled standard-library imports needed by
  `compiler/*.hlo`: `arena`, `array`, `buffer`, `io`, `process`, and `text`;
- compiler-bundle mode only (`build`/`emit-c` with `--bootstrap-compiler`);
- no local source modules, `math`/`path`/`hash`/`map`/`set` imports, overlays, public `build`/
  `emit-c`, `run`, `check`, `lsp`, or `bootstrap-check`.

The accepted language surface is the concrete syntax and semantics used by
`compiler/*.hlo` and those bundled modules: functions (defaults, named
arguments, generics, flat tuple returns, and effect annotations), structs
(including generic and owner/lifetime fields), lexical arenas, owned/view
values, fixed arrays, options/results with flat match arms, flat tuple
destructuring from calls, condition/range loops, if/else, module-qualified
calls, and the bundled native declarations. Unused C policy for local-module lookup, math builtins, enums,
stream scopes and `?` propagation, tag constructors, nested/qualified match
patterns, collection `for` iteration, tuple assignment/literal destructuring
and nested/mutable tuple forms, length-independent arrays, generic parameter
defaults, qualified type names, and stream API calls is removed and rejected
with focused diagnostics. Stream/option/result type declarations remain
parseable so the bundled `stdlib` declarations validate. The seed parses
`@uses`/`@provides` annotations, rejects unknown/duplicate/misplaced names and
untrusted provider declarations, and validates native `@provides` annotations
against its intrinsic catalog so it can build the annotated compiler and
standard library. Transitive function-body effect checking is a hosted pass;
the Stage 1 -> Stage 2 fixpoint verifies the compiler bundle's contracts.

`stage0/seed_compile.c` is the compact loader/emitter path. Stage 0 retains
only the C parser, checker, and code emitter needed to compile that subset.
`tests/seed-subset.sh` enforces the contract mechanically: compiler modules may
import only the seed's bundled subset, `runtime/helio_host.h` must not retain
the removed model/codegen policy helpers, the seed must accept the bundled
imports, and the Stage 0 binary must reject hosted commands, public builds,
local modules, unsupported imports, and focused negative examples of each
removed language feature. The seed is run once to build Stage 1, not against
the full language suite; the rail defines the bootstrap boundary and `make
test` exercises the full compiler through Stage 1.

## Hosted fixpoint

For hosted Stages 1 and 2, the script emits C for the compiler bundle, runs the
complete shared regression suite (including local source modules, `helio
check`, and LSP), and requires byte-identical compiler C, equal suite reports,
equal fixture C/diagnostic corpus, and equal native behavior. It also checks
qualified path and math imports and confirms compiler C emission agrees across
Stages 0–2. `./helio bootstrap-check` dispatches this through the hosted CLI.
Bootstrap files are made in a temporary directory and cleaned by a shell trap.
The `HELIO_BOOTSTRAP_SEED` test omissions have been removed.

Hosted Stages 1 and 2 compile one generated C unit from the Helio compiler
modules and include only `runtime/helio_host.h` for narrow internal runtime
bindings; they link no `stage0/` compiler support files. `tests/host-shim.sh`
machine-checks that retained surface: `runtime/helio_host.h` must match exact
reviewed allowlists for its inline helpers and Helio model/check declarations,
and emitted hosted compiler C must contain only the `helio_host.h` include and
preprocess to only `runtime/helio_host.h` and `runtime/helio_rt.h`. The check
is deliberately limited to this C header and include/dependency boundary; it
does not prove the semantic correctness of Helio compiler modules, which is
covered by the Stage 1–2 fixpoint and full hosted suite. Source loading,
overlays, module resolution,
builtin catalog setup, parser/checker bridge policy, request-local checking,
temporary files, `cc` invocation, and LSP transport live in Helio
(`compiler/program.hlo`, `bridge.hlo`, `compile.hlo`, and `lsp.hlo`).
Float-literal validation lives in the hosted parser over the shared bounded
runtime primitive; `compiler/semantics.hlo` owns the semantic/layout helpers;
`compiler/model.hlo` owns hosted record layout, fields, spans, strings,
`Program` collections, runtime parser/checker state, graph/string/handle
storage, and validation across callbacks; `compiler/context.hlo` owns model
allocation, handle growth, origin ownership, and record-copy policy; and
`compiler/codegen_c.hlo` owns ordered C99 traversal, indentation, and
translation-unit assembly. Stage 0 retains compact C value records,
seed parser/checker/codegen, and bootstrap-only loading/emission.

`tests/seed-subset.sh` is part of `make test`, and `tests/bootstrap.sh` reports
the seed subset, the Stage 1–2 full-suite fixpoint, byte-identical compiler C,
and the retained narrow host bindings. [ADR 0009](decisions/0009-bootstrap-parity.md)
records the original Stage 0–2 full-suite rule; [ADR 0055](decisions/0055-bootstrap-seed-subset-and-hosted-fixpoint.md)
supersedes it with the bootstrap-only seed subset and hosted Stage 1–2
fixpoint contract.

Internal `--bootstrap-compiler` builds pass `-O1` to `cc` for the generated
compiler unit (both Stage 0's seed driver and the hosted internal path), while
public `build` flags and generated C remain unchanged. See
[ADR 0056](decisions/0056-self-compilation-performance-policy.md).
Internal-mode emission also retains the explicit `runtime/helio_host.h`
host ABI root functions while ordinary builds retain only reachable code from
`main`; both C emitters use stable collision-free identifiers, redundant
declaration/type filtering, deterministic declaration order, function-local
temporary numbering, and logical diagnostic paths. See
[ADR 0060](decisions/0060-c99-backend-output-quality.md).

Run bootstrap after any compiler, bridge ABI, runtime, bundle-order, or
deterministic-codegen change. A byte difference is a compiler regression unless
an intentional, reviewed representation change updates all stages consistently.
