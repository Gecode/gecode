+++
schema_version = 1
id = "compact-word-075"
key = "clarify-storage-contracts"
area = "compact-word"
status = "done"
complexity = "routine"
afk = true
priority = "normal"
blocked_by = []
+++
# Clarify the current storage and cursor contracts beside the code

## Outcome

Nearby source comments accurately explain the checked-in one-word representation and the lifetime and notification contracts that future changes must preserve.

## Context

Read the brief's October20 reassessment and the 'Which complexity earns its place' section of ../../_notes/compact-word-2026-10-20-review.md (relative to this task file). Start at gecode/int/var-imp.hpp: IntVarImp::dom, the storage union, _range_count, bulk tell declarations, and IntVarImpFwd/IntVarImpBwd. The dom/union comments still describe storage through _pairs, but word mode activates _bits/_base instead. Check the corresponding code in gecode/int/var-imp/int.hpp (word_mode, cursor initialization/copy/assignment, narrow_ranges) and int.cpp (consistent, nq_sparse, scalar bound finalizers and commit_word_subset). The current HEAD source is one-word; task052's two-word layout is a separate experiment.

## Boundaries

- Comments only in the relevant checked-in owner/cursor declarations and nearby operations. Do not change C++ behavior, field order, tags, API, assertions, historical patches, or tests.
- Document the contracts locally; do not create a second architecture document or a generic representation abstraction.
- Do not assert that consistent() proves eager stable admission, or that borrowed bounds cursors are immutable snapshots. Preserve the distinction between successful stable states and unpublished scratch/failed states.

## Done when

- [x] Storage documentation names _range_count as discriminator: zero word, one bounds, at least two external ranges. It describes the active union members and cached bounds/cardinality without inspecting inactive _pairs in word mode.
- [x] Cursor documentation explains owned inline snapshots versus borrowed bounds/external storage, and that ordinary copy/assignment preserves that mode and lifetime contract.
- [x] The stable-external admission invariant is stated at its relevant owner boundary, with scratch states excluded and consistent()'s narrower responsibility clear.
- [x] Existing tell documentation is refined only where necessary to explain visibility through the final consumed increment, operation-specific stopping, narrow_r replacement versus narrow_v intersection, and scalar-bound versus general iterator-result deltas.
- [x] The completed diff contains only accurate, nonduplicated comments, and makes no new performance or portability claim.

## Validation

- Read each changed comment against its implementation and callers, including word/bounds/external initialization, copying, successful finalization and dependency-sensitive input consumption.
- Inspect the diff for comments-only scope and run git diff --check. No build, solver run, benchmark, or new test is expected.

## Result

Clarified owner storage, cursor lifetime, stable admission and tell contracts beside their declarations and operations; comments only.

Validation:

- Independent verifier PASS at W74c1f373282d5707 checked all done conditions against owner/cursor implementations and view, DomEq, Element and range consumers.
- Only comments in var-imp.hpp and var-imp/int.cpp changed; git diff --check passed. No builds, tests or measurements were required or performed.
