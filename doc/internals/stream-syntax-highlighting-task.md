# Stream scope syntax highlighting task

## Problem

In the VS Code Helio extension, `stream` is highlighted but the mode (`read`,
`write`, or `append`) and the `as` separator are rendered like ordinary names.
For example, in `val opened = stream read path as input { ... };`, both `read`
and `as` convey grammar, while `path` is an expression and `input` is the
scope binding.

## Intended behavior

- Highlight `read`, `write`, and `append` as contextual syntax only when they
  are the mode immediately after `stream`.
- Highlight `as` as contextual syntax only when it separates the path
  expression from the scope binding in a stream scope.
- Preserve ordinary identifier highlighting for these spellings elsewhere.
- Keep `path` and `input` distinguishable as an expression name and binding;
  do not change the language's lexer or parser semantics.
- Choose TextMate scopes consistent with the extension's existing keyword
  styling, and verify all three modes and representative false positives.

## Implementation and verification

Update the VS Code grammar and any focused editor documentation or tests needed
to establish the behavior. Check the grammar parses, inspect the resulting
scopes for positive and negative examples, and run the relevant editor/project
verification commands. Preserve existing working-tree changes; do not commit
or push.
