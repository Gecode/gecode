+++
schema_version = 1
id = "compact-word-001"
key = "scalar-word-bounds"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Restore exact word bound deltas with specialized finalization

## Outcome

Word lq/gq preserve XOR endpoint deltas without redundant general-result work.

## Context

In gecode/int/var-imp/int.cpp, commit_word currently scans both endpoints and scalar callers pass requested thresholds as deltas. On {0,4,8}, lq(6) must report [5,8], and gq(2) [0,3]. Scalar wrappers already establish nonempty changed results. Use existing advisor and Int::Basic/Int::Dom seams. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- Keep the child brief’s representation and ownership constraints; preserve the pair-only branch and historical evidence.

## Done when

- [x] Both advisor examples and endpoint/failure/no-op cases match pinned XOR in domain, event and exact delta.
- [x] Successful scalar word bound changes scan only the changed endpoint, count cardinality once, and collapse contiguous results using cached size and width; bounds/pair paths retain behavior.

## Validation

- Add focused public advisor regressions for the two missing cases, including contiguous/assigned results; run existing Int::Basic/Int::Dom tests and the retained differential driver.
- Inspect optimized scalar callers for duplicate scans/classification; use assertions/sanitizers for changed paths.

## Result

Specialized scalar inline-word bound finalization now derives exact endpoint deltas without general-result rescans.

Validation:

- Release Int::Basic and Int::Dom passed.
- Debug ASan+UBSan Int::Basic and Int::Dom passed.
- Retained differential driver matched its reference output.
- Optimized ARM64 inspection confirmed one changed-endpoint scan and one population count per scalar word path.
