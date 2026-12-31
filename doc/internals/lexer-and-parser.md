# Lexer and parser

## Hosted frontend

`compiler/lexer.hlo` scans bytes, whitespace/comments, identifiers, numeric and string literals, operators, and interpolation fragments. `compiler/parser.hlo` is a recursive-descent parser with precedence-based expression parsing. It uses the Helio `ParseNode` and `ParseList` value records from `compiler/model.hlo` and converts tokens into calls on the C bridge, which currently creates the AST records declared in `stage0/helio.h`.

The hosted lexer/parser are used by Stages 1 and 2. `stage0/seed_parser.c` implements the seed equivalent needed to build them. Grammar changes must preserve both paths until the seed can build the changed bundle.

```text
source bytes -> LexToken(kind,start,width) -> parse_* routines
             -> compiler_parse_* / compiler_* constructors -> Node graph
```

Token kinds share an ABI: single-byte punctuation is its ASCII value and multi-byte tokens begin at `END = 256` in `stage0/helio.h`. `lexer.hlo` documents that dependency. Keep names, order, and integer values synchronized with the seed.

Tuple RHS lookahead cannot copy the parser's current token stream blindly once a string part appears, because the lexer stops at the opening of an interpolation. Both `stage0/seed_parser.c` and `compiler/parser.hlo` scan forward to the closing quote (including nested `${...}` holes, escapes, and nested strings) before resuming token lookahead, so commas or parentheses inside interpolation do not affect tuple detection.

Both parsers distinguish range loops from direct array iteration by parsing the
first expression after `in`: a following `..` makes a range, while a block
begins collection iteration. The shared AST carries the loop binding span and
collection expression.

Return shapes use the ordinary type parser for each leaf and validate that leaves are `int`, `float`, `bool`, or `string` in both parsers' bridge paths. The C descriptor records the same spans for nested groups as Stage 0, and `string` leaves make the result shape text-bearing for caller result storage.

## AST and spans

`compiler/model.hlo` declares the Helio value records and constructors for `Span`, `Node`, `Type`, `Field`, `Function`, `Symbol`, `CallSlot`, `Scope`, `Module`, `Import`, `SourceFile`, and a generic arena-owned record store. It also provides the request graph arena lifecycle and zero-allocating model allocator used by the hosted frontend across parser/checker callbacks. These definitions are not yet authoritative for field layout and mutation: C still defines and mutates the AST/type/symbol fields, and hosted code addresses selected records through typed, generation-tagged integer handles validated by request-local bridge tables. Zero required records, wrong kinds, invalid indices, and stale sessions fail before dereference. `ParseNode`, `ParseList`, and `CheckContext` are already Helio value records from `compiler/model.hlo`.

`Span` points to source text and records byte length, line, column, and source. This is why parser and checker errors can consistently render `path:line:column`, the source excerpt, and a caret underline. The parser limits nesting to 256 levels; retain that defensive limit unless all frontend paths and tests are revised.

## Imports and parse order

`stage0/driver.c` loads file-relative `.hlo` imports, rejects invalid, duplicate, ambiguous, and cyclic module relationships, and parses modules before semantic checking. `import math;` is special: it loads `stdlib/math.hlo` from the build-time checkout root and installs its builtin bridge. Public names and qualification rules are language semantics documented in the reference, not in this file.

When adding syntax, update `stage0/seed_parser.c`, hosted lexer/parser, `tests/suite.sh`, the reference, examples when useful, and `editors/vscode-helio`. Preserve source spans at every constructed node; a parse success with a bad later diagnostic is still a regression.
