+++
schema_version = 1
id = "compact-014"
key = "remaining-hot-paths"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-012", "compact-013"]
+++
# Tune unchanged intersections and diagnose Queens

## Outcome

Common unchanged and single-interval intersections use old-traversal-style event detection, and the remaining Queens cost is measured precisely enough to decide whether a separate representation change is warranted.

## Context

After the compact-011 experiments, Steiner matching still reconstructed and generically classified many unchanged interval results, while Queens remained dominated by ordered pair insertion and deletion. Reprofile the production results of the preceding tasks before changing the intersection path or drawing conclusions about Queens.

## Boundaries

- First measure the new code; do not assume the compact-011 residual profile is unchanged.
- Implement the old-traversal-style unchanged and single-interval intersection path by tracking changes during traversal rather than reconstructing an equal result and classifying it afterward.
- Queens work in this task is diagnosis-only: distinguish lookup, movement, capacity growth, event classification, and bounds/cardinality maintenance.
- Do not add slack, a movable start offset, a gap strategy, a new capacity policy, or width-specialized storage in this task.
- If Queens still needs representation-level work, return a narrow zdev follow-up proposal with the measured trade-off.
- Remove temporary counters and profiling code before completion.

## Done when

- [x] Post-streaming intersection and Queens hot paths are ranked with exact operation counts and retired-instruction evidence.
- [x] Common unchanged or single-interval intersections avoid full result reconstruction and generic reclassification when traversal determines the result directly.
- [x] Steiner matching retains identical semantics and shows the expected reduction against the immediate pre-task commit.
- [x] Queens has a source-backed residual diagnosis and, if necessary, a narrow follow-up proposal rather than an unapproved representation change.

## Validation

- Run source coverage or equivalent exact counters on Steiner matching and Queens.
- Run alternating optimized comparisons against the immediate pre-task commit, compact-011, and the pinned XOR baseline.
- Run focused integer tests and every consumer test touched by the intersection path.

## Result

Independent sparse intersections now defer unchanged-prefix writes, return exact no-ops directly, and keep singleton results local; exact profiling shows 97.25% of measured Steiner intersections take direct paths, while Queens executes no intersections and remains dominated by scalar lookup, pair movement, and metadata work.

Validation:

- Independent verifier passed snapshot Wc44b851a0582b720; coordinator comparison returned equal=true.
- Release CTest passed 2/2; Int::Basic passed 20 iterations; Int::Dom passed 3 iterations.
- Eleven alternating matched-build runs retained identical semantics; Steiner retired instructions improved 0.81% versus the immediate pre-task commit and Queens was neutral.
- Disposable exact counters were cross-checked and removed; the production change is confined to gecode/int/var-imp/int.hpp.
