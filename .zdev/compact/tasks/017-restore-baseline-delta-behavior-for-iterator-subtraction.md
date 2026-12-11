+++
schema_version = 1
id = "compact-017"
key = "preserve-iterator-deltas"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-013"]
+++
# Restore baseline subtraction deltas and the single-value shortcut

## Outcome

Iterator subtraction preserves baseline advisor-visible deltas and reuses scalar removal for a sole relevant independent value.

## Context

The pinned XOR minus_v skips values below the domain and duplicates, then calls nq_full when only one relevant value remains. Current minus_values wraps ToRanges and always enters general subtraction, losing the precise delta and allocating temporary pair capacity for an interval endpoint removal. Conversely, current minus_r routes an interior singleton range to nq and publishes a precise delta where XOR published an arbitrary delta. Both paths are in gecode/int/var-imp/int.hpp; test/int/basic.cpp observes domains/events but needs a minimal advisor observer for the missing delta coverage.

## Boundaries

- Restore the independent minus_v scalar entrance, preserving its iterator-consumption behavior and duplicate handling. Delegate mutation to scalar removal; do not duplicate its algorithm.
- Preserve the distinct baseline contracts of range and value subtraction. Do not change scalar nq deltas or remove legitimate bound-removal fast paths. Preserve dependent behavior.
- Add only the smallest test-only advisor/subscriber needed in the existing Basic test seam; no new test framework or private-capacity assertions.

## Done when

- [x] Focused advisor-observation regressions demonstrate baseline arbitrary delta for an interior singleton range and precise delta for a sole relevant removed value; both fail on the audited behavior.
- [x] Independent minus_v handles duplicates, values outside bounds, a value in a sparse hole, endpoint removal, interior splitting, assignment and failure through the appropriate scalar/no-op path. Interval endpoint deletion and sparse-hole no-ops allocate no temporary pair storage.
- [x] Resulting domains, events and deltas match the pinned baseline for both iterator families; scalar and dependent behavior are unchanged.

## Validation

- Run the focused delta regression against baseline, pre-fix candidate and corrected candidate.
- Run Int::Basic, Int::Dom, Int::Rel and affected advisor/tracing tests. Use a disposable allocation probe for the single-value shapes and remove it afterward.

## Result

Restored baseline iterator-subtraction deltas and the independent value iterator's sole-relevant-value scalar shortcut while preserving iterator consumption, duplicates, dependent behavior, and general subtraction.

Validation:

- Independent verifier passed snapshot Wffc543d3ab10a53c; coordinator comparison returned equal=true.
- Focused advisor regression passed on pinned XOR, failed on the pre-fix candidate, and passed on the corrected implementation.
- Release Int::Basic x20, Int::Dom x3, Int::Rel x3, AFC x3, PropagatorGroup x3, and CTest 2/2 passed.
- Disposable LLDB probe recorded zero ensure_capacity hits for endpoint and sparse-hole sole-value removal and one hit for the interior-split control; artifacts remained outside the repository.
