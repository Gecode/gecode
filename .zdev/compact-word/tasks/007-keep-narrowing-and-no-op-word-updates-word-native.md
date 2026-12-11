+++
schema_version = 1
id = "compact-word-007"
key = "native-word-narrowing"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Keep narrowing and no-op word updates word-native

## Outcome

Valid one-word narrowing accumulates in one local word and avoids pair materialization.

## Context

narrow_ranges currently uses local RangePair arrays for dependent words and can allocate then re-encode independent words. Resolve narrow_r’s documented replacement versus actual subset contract by reading XOR and production callers first. narrow_v deliberately intersects and must stay that way. Inter/minus already accumulate masks but general commit_word finalizes before detecting no-op. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- Do not rewrite pair streaming writers or change capacity policy. Preserve ordered/duplicate input contracts and narrow_v intersection semantics; direct value-iterator specialization is deferred until measured.

## Done when

- [x] Establish narrow_r’s supported contract from declarations, documentation, XOR behavior and callers. Preserve documented replacement support unless authoritative contract evidence establishes a subset precondition; absence of widening callers alone is insufficient. For proven subset input, accumulate locally and publish after required consumption without pair arrays or allocation.
- [x] For supported replacement input that widens or escapes the existing word, preserve prior behavior with a bounded fallback. Do not silently intersect or assert a new precondition. Dependent input must see the unchanged owner until consumed.
- [x] After required input consumption, compare the complete result word before scans/popcount/stores. Equal bounds/cardinality with different interior values is a real replacement, not a no-op. Changed results preserve exact events/deltas, failure and contiguous/assigned collapse.

## Validation

- Extend only missing dependent-input/no-op/empty/contiguous-result cases and a supported replacement with identical bounds/cardinality but different interior values; run existing Int::Basic/Int::Dom, differential and affected propagation tests.
- Use assertions/sanitizers and allocation diagnostics for word paths; inspect no-op and narrowing generated code.

## Result

Keep proven-subset word narrowing and no-op updates native while preserving replacement through a detached fallback.

Validation:

- Independent verifier passed snapshot W503cdf22ae3e185c.
- 264 selected release tests and the 546-line retained differential passed.
- Focused dependency/replacement/failure checks, ASan/UBSan, 23 fault tests, allocation failpoints, and complete codegen inspection passed.
