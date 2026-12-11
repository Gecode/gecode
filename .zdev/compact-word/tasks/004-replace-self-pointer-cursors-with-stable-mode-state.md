+++
schema_version = 1
id = "compact-word-004"
key = "stable-range-cursor"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Replace self-pointer cursors with stable mode state

## Outcome

Forward and backward cursors retain semantics while restoring efficient pair traversal.

## Context

The retained targeted-review/stable-cursor.patch replaces cur==&local with invariant mode state and trivial cached endpoints. The 24-byte probe restored pair-loop vectorization; it did not make fragmented word decoding cheaper than XOR. Start in gecode/int/var-imp/int.hpp and inspect Linear::NegSupportIter::reset in gecode/int/linear/int-dom.hpp. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- Keep the child brief’s representation and ownership constraints; preserve the pair-only branch and historical evidence.

## Done when

- [x] Integrate a defined-lifetime stable-mode cursor for both directions within the 24-byte allowance; copy/assignment/exhaustion and independent copied state remain correct.
- [x] Compare complete optimized forward/backward pair loops and actual negative-support reset against pinned pairs and seed; explain any remaining mode branches or spills instead of inferring performance from source.

## Validation

- Run retained cursor semantic checks, differential driver, Int::Basic/Int::Dom and affected linear tests using matching rebuilt libraries/headers.
- Inspect generated loops and short retired-instruction diagnostics; do not require vectorization where the actual consumer prevents it, but resolve unexplained pair-path regression before completion.

## Result

Replace self-pointer cursors with defined-lifetime stable mode state while preserving 24-byte cursors and efficient pair traversal.

Validation:

- Independent verifier passed snapshot W04009801ea1fba47 after C++17 union-lifetime rework.
- 565 Int::Basic, Int::Dom, and Int::Linear::Int tests passed.
- Focused semantic, differential, ASan/UBSan, layout, code-generation, and retired-instruction checks passed.
