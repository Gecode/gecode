+++
schema_version = 1
id = "compact-word-006"
key = "direct-first-split"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Enter inline-word mode directly on an eligible first split

## Outcome

Removing an interior value from eligible bounds creates an inline word without pair allocation.

## Context

IntVarImp::nq_range still allocates two pairs. targeted-review/direct-first-split.patch builds the interval mask and clears the known-present interior bit. The probe established zero-allocation structure and semantic agreement, not a reproducible wall-time win. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- Keep the child brief’s representation and ownership constraints; preserve the pair-only branch and historical evidence.

## Done when

- [x] Eligible span-at-most-64 interior removals publish the word directly, decrement cached size and notify ME_INT_DOM with [m,m], without scans, popcount or allocation.
- [x] Endpoint removals and wider spans retain their existing paths; clones remain independently mutable.

## Validation

- Exercise retained split cases including negative values, width 64, wider fallback and integer limits; run existing scalar/domain and clone checks.
- Verify allocation absence using the existing diagnostic/fault seam or generated path inspection, and run assertion/sanitizer checks. Preserve the report’s timing limitations.

## Result

Enter inline-word mode directly for eligible first interior splits without pair allocation.

Validation:

- Independent verifier passed snapshot W0f7da76c9550708f.
- 2,282 boundary/clone/event cases, retained differential, and 17 Int::Basic/Int::Dom tests passed.
- ASan/UBSan, focused PairBuffer failure/retry, 23 applicable fault tests, layout, and complete codegen inspection passed.
