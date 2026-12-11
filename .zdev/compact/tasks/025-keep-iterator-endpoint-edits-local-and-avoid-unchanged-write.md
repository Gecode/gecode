+++
schema_version = 1
id = "compact-025"
key = "minimize-iterator-writes"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-017", "compact-019"]
+++
# Keep iterator endpoint edits local and avoid unchanged writes

## Outcome

Independent intersection and subtraction avoid stores for unchanged aligned ranges, maintain cardinality from changes, and move only displaced output.

## Context

compact-014 handles unchanged and single-interval intersections. In the audited writer, the first mismatch disables equality tracking and later aligned outputs are stored again. Subtraction can rewrite unchanged pairs and metadata and rescan the untouched suffix solely to sum widths. Refine these paths in gecode/int/var-imp/int.hpp using compact-024 measurements, preserving compact-017 delta behavior and compact-019 rescue/adoption invariants.

## Boundaries

- Keep one monotone traversal of a potentially single-pass input. An unchanged-prefix phase may transition to mutation without restarting, materializing, or replaying the iterator. Do not add prefix sums, range offsets, a gap buffer, or a general writer/container hierarchy.
- While source and output positions still align, update only changed endpoints and account for removed values. After deletion or splitting, write displaced output and use the bounded rescue path only when unread source storage is threatened. Alignment must be proved locally; do not infer it from final range count.
- Track removed or unread cardinality so retained unchanged ranges need no width re-scan. Once the subtraction input is exhausted, move the untouched suffix at most once, and skip the move when its source and destination coincide.
- Preserve ordered canonical ranges, depends behavior, all existing event/delta distinctions, and compact-014 fast paths. Keep narrow_v intersection semantics: compact-003 deliberately introduced them; clarify any conflicting Replace-domain documentation without reverting the behavior.
- Keep the existing simple forward cursor and generic Inter/Diff/ToRanges adapters. Do not add an unmeasured backward-iterator rewrite to this task.

## Done when

- [x] No-op independent intersection/subtraction returns without pair or metadata writes. Aligned endpoint-only changes avoid writing untouched output ranges, allocating rescue/result storage, or recomputing cardinality from retained widths.
- [x] Subtraction performs no width scan over its untouched suffix after input exhaustion. Structural changes preserve the bounded rescue/adoption algorithm and its total movement bound.
- [x] Existing public semantic tests pass; add only missing regressions for endpoint edits followed by unchanged ranges, hole-only subtraction, input exhaustion with rescued ranges, and exact events/deltas. Reuse existing coverage rather than adding capacity/loop-shape tests.
- [x] Disposable operation counts confirm the claimed stores, scans, and moves; optimized comparisons on the measured common shapes and existing model controls distinguish source simplification from an actual instruction/runtime benefit. Record any remaining cost without claiming a measured cache win.

## Validation

- Run focused assertion-enabled domain/iterator/advisor tests and disposable differential checks, then the complete integer selection.
- Compare matched optimized builds with the immediate pre-task implementation and pinned XOR baseline; use compact-016 methodology when available and leave broad final acceptance to compact-015. Remove diagnostics.

## Result

Independent intersection and subtraction now skip unchanged aligned stores, edit only changed endpoints, derive cardinality from removed values, and transfer an exhausted-input suffix at most once without rescanning widths, while preserving rescue/adoption and delta contracts.

Validation:

- Independent verifier passed snapshot W31836c2a815b28da; coordinator comparison returned equal=true.
- Disposable counters showed zero writes for no-ops, endpoint-only writes confined to changed endpoints, zero suffix-width scans, and at most one displaced suffix move with no same-slot move.
- Candidate-specific 120,000-call differential, delta tests, detach/realloc fault checks, complete 25,493-test Int selection, and 35 Set::Int consumers passed.
- Matched controls preserved semantics and no real-model slowdown above 5%; common shapes were inconclusive, adversarial intersection was 3.4% slower, and adversarial subtraction was credibly 15% slower than the parent, recorded as diagnostic debt for the final performance gate.
