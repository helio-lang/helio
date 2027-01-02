# Lexer and parser

## Hosted frontend

`compiler/lexer.hlo` scans bytes, whitespace/comments, identifiers, numeric and string literals, operators, and interpolation fragments. `compiler/parser.hlo` is a recursive-descent parser with precedence-based expression parsing. It uses the Helio `ParseNode` and `ParseList` value records from `compiler/model.hlo`; parse-state and span/type/AST construction helpers live in Helio `compiler/bridge.hlo` over the model graph. Float-literal range validation is parser policy over bounded token spans and the runtime `strtod` status flags; it accepts finite nonzero subnormals and rejects overflow, underflow-to-zero, and non-finite results. `stage0/seed_parser.c` applies the same rule directly over the shared runtime primitive.

The hosted lexer/parser are used by Stages 1 and 2. `stage0/seed_parser.c` implements the seed equivalent needed to build them. Grammar changes must preserve both paths until the seed can build the changed bundle.

```text
source bytes -> LexToken(kind,start,width) -> parse_* routines
             -> compiler_parse_* / compiler_* constructors -> Node graph
```

`@` is a single-byte token whose kind is its ASCII value. Top-level declaration
annotations (`@uses` and `@provides`) are parsed before `pub`/`native`
modifiers as comma-separated effect identifiers; both parsers reject duplicate
names, unknown names, duplicate annotations, non-function annotations, and
provider annotations outside compiler-resolved bundled library modules. The
parser stores effect masks only on function records; annotations do not affect
generated C.

Token kinds share an ABI: single-byte punctuation is its ASCII value and multi-byte tokens begin at `END = 256` in `stage0/helio.h`. `lexer.hlo` documents that dependency. `lex_kind` dispatches by label length before comparing same-length labels and keeps the original token numbers; `lex_next` avoids repeated constant label lookups while preserving the seed token ABI. Keep names, order, and integer values synchronized with the seed.

Tuple RHS lookahead cannot copy the parser's current token stream blindly once a string part appears, because the lexer stops at the opening of an interpolation. Both `stage0/seed_parser.c` and `compiler/parser.hlo` scan forward to the closing quote (including nested `${...}` holes, escapes, and nested strings) before resuming token lookahead, so commas or parentheses inside interpolation do not affect tuple detection.

Both parsers distinguish range loops from direct array iteration by parsing the
first expression after `in`: a following `..` makes a range, while a block
begins collection iteration. The shared AST carries the loop binding span and
collection expression.

Return shapes use the ordinary type parser for each leaf and validate that leaves are `int`, `float`, `bool`, or `string` in both parsers' bridge paths. The C descriptor records the same spans for nested groups as Stage 0, and `string` leaves make the result shape text-bearing for caller result storage.

## AST and spans

`compiler/model.hlo` owns the authoritative hosted records and layout for `Span`, `Node`, `Type`, `Field`, `Function`, `Symbol`, `CallSlot`, `Scope`, `Module`, `Import`, `Source`, `Program`, and the parser/checker runtime-state record, plus graph/string storage, `ParseNode`, `ParseList`, `CheckContext`, and the validated typed handle registry. Hosted parser code constructs and links records through Helio bridge helpers and narrow model primitives; zero required records, wrong kinds, invalid indices, and stale sessions fail before dereference.

`Span` points to source text and records byte length, line, column, and source. This is why parser and checker errors can consistently render `path:line:column`, the source excerpt, and a caret underline. The parser limits nesting to 256 levels; retain that defensive limit unless all frontend paths and tests are revised.

## Imports and parse order

In hosted Stages 1 and 2, `compiler/compile.hlo` loads source bytes and overlays, resolves file-relative `.hlo` imports, rejects invalid, duplicate, ambiguous, and cyclic module relationships, and parses modules before semantic checking. `import math;` is special: it loads `stdlib/math.hlo` from the build-time checkout root and installs its builtin bridge from `compiler/program.hlo`. The bootstrap-only Stage 0 seed does not accept local or `math`/`path`/`hash`/`map`/`set` imports; bundled compiler imports are handled by its compact C loader. Public names and qualification rules are language semantics documented in the reference, not in this file.

When adding syntax, update `stage0/seed_parser.c`, hosted lexer/parser, `tests/suite.sh`, the reference, examples when useful, and `editors/vscode-helio`. Preserve source spans at every constructed node; a parse success with a bad later diagnostic is still a regression.
