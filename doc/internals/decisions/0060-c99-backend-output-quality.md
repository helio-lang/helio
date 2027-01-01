# ADR 0060: C99 backend output quality

**Status** — Accepted. Implements CG1 at priority 17, after TH1 and before T3.
This proposal does not change the v1.0.0 release gate or the checked-arithmetic
contract.

## Context

The hosted compiler emits C99 through `compiler/codegen_c.hlo`, with a
corresponding Stage 0 seed traversal in `stage0/codegen.c`. The example
`doc/examples/math/float_math_and_constants.hlo` previously emitted about 410
lines on the reviewed checkout. Imports brought in unused functions and types,
temporary names depended on earlier functions, and checked arithmetic embedded
absolute paths in diagnostic strings. Some discarded assignments and temporary
initializers also added noise.

The existing self-hosting contract requires matching compiler C across
Stages 0–2 and hosted parity for fixtures, diagnostics and native behavior.
Output changes must update the relevant expectations together.

## Decision

1. **Reachability and export contract.** Mark reachable functions and required
   types after checking in both backends. Ordinary programs have one entry root,
   `main`. `pub` remains source-module visibility and never retains an imported
   function or creates a C export. Internal compiler builds additionally retain
   the explicit runtime host ABI entry points declared by
   `runtime/helio_host.h` (`compiler_check_core` and the `model_*` generated
   helpers referenced from its inline shims). No other external entry points
   exist in CG1; future FFI exports must add an explicit declaration contract
   before becoming roots. Follow resolved calls, specializations, default
   parameter expressions, symbols, span node types/annotations and type
   dependencies (struct fields, arrays, owned/view elements, tagged payloads
   and tuple parts), including recursive cycles. Filter function declarations,
   definitions, tuple return typedefs, aggregate/tagged/enum typedefs and enum
   declarations to the reachable sets in both emitters.
2. **Stable collision-free C identifiers.** Derive identifiers from canonical
   module identity, declaration name and concrete generic arguments.
   Root-module declarations use no module component; imported bundled, local and
   `math` modules use their program-unique module alias (`math` for the bundled
   math source), never an absolute host path. Escape identifier components by
   keeping ASCII alphanumerics and emitting `_0` for `_` and `_hxx` for other
   bytes; escaped components never contain separator markers such as `_x_`,
   `_f_`, `_s_` or `_g_`. Use distinct prefixes for root/imported functions,
   root/imported generic specializations, root/imported named types, generic
   named types, enums and enum constants. Encode type keys recursively with
   length-prefixed components; specialization keys include ordered concrete
   generic arguments, concrete parameter types and the result type so open
   array and generic specializations cannot collide. Root non-specialized
   `h_f_`/`h_t_`/`h_enum_` names preserve their readable spelling (including
   the `h_f_model_*` host ABI names), while specialized and imported names use
   escaped components. Native runtime bindings keep their exact native ABI
   names unchanged.
3. **Deterministic order and function-local temporaries.** Emit reachable
   functions in ascending stable C-name order and reachable emittable types in
   dependency order with stable C-name tie-breaking; do not depend on hash-table
   iteration, type ids or allocation order. Reset temporary numbering and local
   symbol numbering at each function boundary so names in one function do not
   shift when unrelated functions are added or reordered.
4. **Path policy and stripping option.** Generated runtime trap diagnostics
   always use logical paths: the root source is shown as its basename (the
   project root is the root source directory), local imports relative to that
   directory with normalized `/` separators, and bundled modules as
   `stdlib/<name>.hlo`. Line, column, source excerpt and caret output are
   preserved; source loading continues to use physical paths unchanged. Add an
   explicit `--strip-paths` option to `build`, `run`, `emit-c` and `check` that
   also renders frontend compiler diagnostics with those logical paths. Release
   builds therefore omit developer directory layouts from generated C
   diagnostic strings by default.
5. **Checked arithmetic.** Retain checked integer arithmetic and existing trap
   behavior for overflow, division/remainder by zero or `INT64_MIN / -1`,
   shifts and the checked math helpers (`abs_int`, `gcd`, `lcm`, `isqrt`) by
   default. CG1 eliminates no checks speculatively and adds no `@unchecked`
   annotation. Any future safe specialization or unchecked annotation requires
   a separate language and safety decision that proves boundary failures are
   preserved or intentionally changed.
6. **Emission hygiene.** Evaluate discarded assignment statements for stores
   and side effects without emitting a read of the assignment result after the
   store; keep necessary `(void)` suppression for other discarded expression
   results. Omit zero initialization (`{0}`) only for fully assigned branches of
   `if`/`match` expression results and fully initialized array/struct literals
   where every path assigns before any read; retain conservative zero
   initialization otherwise.

## Consequences and verification

The pass adds compiler bookkeeping in both the Helio emitter and the Stage 0
seed emitter while preserving byte-identical compiler C. The reviewed math
example emits 107 lines instead of 410 with existing float lowering; the
under-100-line goal remains aspirational. Float code generation, runtime APIs,
the arena model, native ABI names and checked failure behavior are unchanged.

Regression coverage verifies reachability through recursion, generics,
imports and aggregate types; collision handling for underscore/module/generic
names; deterministic output across repeated runs and unrelated edits;
path stripping in generated and frontend diagnostics; checked arithmetic
boundary failures; discarded assignment stores and branch/loop initialization;
and strict `-std=c99 -Wall -Wextra -Werror -pedantic` compilation. The
bootstrap oracle continues to verify Stage 0–2 compiler C parity and hosted
Stage 1–2 fixture, diagnostic and native parity.
