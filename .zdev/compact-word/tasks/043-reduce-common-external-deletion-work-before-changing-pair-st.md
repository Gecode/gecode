+++
schema_version = 1
id = "compact-word-043"
key = "specialize-external-deletion"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-039"]
+++
# Reduce common external deletion work before changing pair storage

## Outcome

A measured external nq candidate reduces avoidable execution overhead while preserving ordered pair storage and the existing bounds/word paths.

## Context

Task037 B230 candidate and pairs both take about 1.18x XOR time, with samples concentrated in nq_full/nq_sparse/memmove; additional candidate instructions are not fully attributed. Read ../../../misc/compact-inline-word/task037/README.md and task033/README.md. Start at int.cpp nq_full/nq_sparse/normalize_word and the pinned pair equivalent. Interior external changes preserving both extrema cannot newly qualify for words if all stable entry paths eagerly normalize; consistent() currently does not assert that invariant.

## Boundaries

- Keep contiguous ordered pairs, cached size, exact-live clones and current growth/contraction. Do not repeat blanket headroom or the movable window, manually unroll copies without evidence, or claim constant-time insertion/removal.
- A skip of word normalization must follow a verified stable-state invariant; contraction after range-count decrease remains independent. No normalization skip on newly eligible endpoint changes.

## Done when

- [x] Compare complete optimized candidate/pair nq execution for the B230 shapes, distinguishing lookup, endpoint edits, singleton removal, split with slack and full-buffer growth. Attribute frames/calls/branches with executed evidence where available, leaving unsupported causes open.
- [x] Test a small external execution boundary that avoids general word/bounds setup, separately from skipping impossible admission after unchanged-extrema updates. Check all stable external installation paths before using that invariant and document its scope.
- [x] Measure the components and their combination on gap no-ops, interior edits, first/middle/last singleton removals, splits and endpoint transitions. Preserve exact events/deltas and existing allocation-failure contracts.
- [x] Compare full mutation histories and complete queens searches as well as isolated edits, retaining bounds/word and iteration/clone controls. Distinguish allocation copying from suffix movement; acknowledge the remaining O(R) insertion/removal cost.
- [x] Keep useful correct variants for the combined screen even when a local or whole-model result is mixed. A no-change result records what the experiment ruled out and does not clear inherited pair regressions.

## Validation

- Reuse Basic/Dom and sparse/word transition, exact-delta, differential and existing fault probes; run assertions/sanitizers on changed paths.
- Use task033 histories and task037 B230/M092 controls with matched semantic work and separate inner/lifecycle accounting.
- No new permanent tests unless an uncovered invariant or semantic failure is demonstrated.

## Result

Retained external nq execution boundary and unchanged-extrema admission skip with independent contraction and endpoint admission. Histories improve selectively, queens timing remains mixed and 32/33 regresses about 4.4%; M092 remains 5.7–5.9x XOR. Allocation copying and ordered O(R) movement unchanged; components retained for task045 without qualification.

Validation:

- Independent verifier passed W946488fd7cdab3ad; source, index and 418 evidence paths unchanged after review.
- Focused suites/probes, exact deltas/notifications, ASan/UBSan, growth and contraction failures, 24 faults and 45 task041 retry cases passed.
- 504 semantic preflights, 3024 reversed-session samples, matched identities, 75 complete symbols and separate counters/profiles independently checked.
