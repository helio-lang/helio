# ADR 0051: Bounded runtime primitive for float-literal validation

**Status:** Accepted. Starts the SH2 helper migration.

## Context

The hosted frontend validated decimal float literals through `valid_float` in
`stage0/common.c` and the `h_compiler_valid_float` bridge. That helper called
`strtod(span.data, NULL)` without a length boundary, leaving the validation
decision in C. Moving it to the public math module was considered, but literal
range checking is compiler-internal and `text.parse_float` cannot replace it:
`text.parse_float` rejects every conversion where the C library reports
`ERANGE`, while nonzero subnormal literals remain valid under the existing
`valid_float` rule. A public math helper would also add a second user-facing
float-parsing contract and force the Stage 0 seed and hosted parser to depend
on different paths.

## Decision

- Keep validation policy in the hosted frontend near token parsing
  (`compiler/parser.hlo`). The parser reads the bounded token slice and decides
  validity from runtime `strtod` observations: finite result and either no
  `ERANGE` or a nonzero result. This preserves overflow rejection,
  underflow-to-zero rejection, and nonzero subnormal acceptance.
- Add narrow shared helpers in `runtime/helio_rt.h` that copy the bounded
  `HString` into a temporary NUL-terminated buffer before calling `strtod`.
  One returns the converted value for C99 `%a` emission; the other returns
  finite/`ERANGE`/nonzero status flags for parser policy. `errno` is cleared
  immediately before `strtod` and inspected only for `ERANGE`.
- Keep `text.parse_float` on its existing stricter all-`ERANGE` rejection. No
  public math function is added.
- Use the same runtime primitive from the Stage 0 seed parser and the shared
  code generator so Stage 0–2 diagnostics, emitted C, and native behavior
  remain identical. Remove `valid_float` and the `h_compiler_valid_float`
  bridge.
- Expose the flag helper to the hosted compiler as an internal `compiler_*`
  builtin only for internal compiler builds and classify it as a non-retaining
  text reader in both text-use policies.

## Consequences

Float-literal validation policy is Helio code, while libc decimal conversion
stays behind a small runtime boundary. Bounded token spans no longer depend on
source layout or NUL termination, and the Stage 0 seed uses the same conversion
facts instead of a separate semantic helper. The rest of SH2 remains pending.
