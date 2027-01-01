# `helio bootstrap-check`

Runs bootstrap verification. It builds the bootstrap-only C Stage 0 seed,
checks the seed subset contract, builds Stage 1 with Stage 0 and Stage 2 with
Stage 1, and runs the full hosted regression suite—including local source
modules, `helio check`, and LSP—on both hosted stages. It requires
byte-identical compiler C, matching fixture C and diagnostics, and matching
native behavior, and exits nonzero on any failure. It also machine-verifies the
retained C surface: exact allowlists for `runtime/helio_host.h` and the hosted
compiler C include/dependency closure. That check is limited to the C
header/translation-unit boundary; Helio module semantics are covered by the
Stage 1–2 fixpoint and full hosted suite.

## Example

Run from the repository root. A successful check exits with status zero.

```sh
./helio bootstrap-check
```
