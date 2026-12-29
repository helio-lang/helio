# 0031 — Copy text on owned collection writes and fills

Accepted. Extends [0021](0021-collection-text.md) and updates the
unknown-owner write rule there without changing automatic collection placement.

Fills, pushes and element writes on owned arrays copy active string bytes into
the array descriptor's backing arena. This applies to explicit-arena fills as
well as automatic fills, and to element writes and pushes through handle
parameters whose backing arena is not statically proven automatic. Copying
happens before the source iteration, block or explicit arena is released, so
a value retained in the collection stays valid after that scope ends.

The planner keeps its conservative text-demand classification for other
retaining uses: process storage remains selected when a temporary may be
retained by a callee, a projected store, or unknown ownership that is not an
owned collection write. Existing checker rejections for explicit-arena
temporaries in direct assignments, returns and `array_push` calls remain
unchanged. Both seed and hosted compilers share this lowering, and Stages 0–2
emit the same copies and placements.
