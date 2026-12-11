+++
schema_version = 1
id = "compact-029"
key = "reduce-scalar-tell-work"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-028"]
+++
# Reduce fixed work in bounds and small sparse tells

## Outcome

Scalar domain updates avoid redundant lookup, accounting, allocation and completion work on the measured common paths while preserving exact Gecode semantics.

## Context

The September 7 profile concentrated Alpha time in bounds-linear propagation and nq/gq/lq/eq, not large iterator writers. The then-uncommitted int.cpp experiment fused destructive-bound search with discarded-width accounting, directly collapsed to bounds, bypassed known endpoint membership searches, and specialized two-range nq. It reduced Alpha instructions versus committed compact but left a roughly 7.51% gap to XOR at deep recomputation. Diagnostic probes of that experiment still showed about 9-13% more instructions for simple bound trims. Start in gecode/int/var-imp/int.cpp and int.hpp, their generated hot bodies, and existing Int::Basic scalar/delta tests. The measurement task supplies fresh evidence; do not assume the old experiment is still uncommitted or unchanged.

## Boundaries

- First reconcile and independently validate the existing scalar experiment; preserve its owner's changes. Compare the current committed path, that experiment if still relevant, and XOR. Retain only justified changes within this task's scalar semantics; do not duplicate work already landed.
- Keep cached cardinality, sorted canonical pairs, bounds-only null storage, object footprint, exact-live cloning and the accepted capacity policy. For destructive bounds cuts, investigate a fused O(K) locate-and-count pass versus binary lookup plus O(K) counting; K is discarded ranges. Preserve constant-work endpoint and one-survivor cases. Do not confuse this with replacing point-membership binary search.
- Investigate remaining bound-trim instructions with optimized assembly and matched fixed-work probes: duplicated loads/stores, known membership checks, metadata updates, helper calls and notification code. Change one cause at a time. Keep event and advisor-delta behavior exact; do not elide required size maintenance.
- If cardinality policy remains a plausible dominant cause after simpler fixes, compare at most one alternative in an isolated throwaway experiment and report its query/tell/model tradeoff. This is investigation authority, not permission to commit a different cardinality representation. Do not add metadata or a policy framework.

## Done when

- [x] Report the verified disposition of the prior scalar experiment and the current costs for bounds-only, 2-range and larger endpoint edits, collapse, assignment, gap no-op and split. Explain which redundant work each retained change removes.
- [x] Focused semantic validation covers large signed endpoints, bounds landing in holes, assignment/failure, clone independence and exact events/deltas. Reuse existing tests; add only missing public-semantic regressions, never private layout or instruction-count assertions.
- [x] Matched optimized measurements separate improvements against immediate compact parent from the remaining XOR difference. Check Alpha across all three restoration settings plus relevant controls, including no-op/bounds-heavy behavior. Keep meaningful long-range gains and record residual regressions.
- [x] Commit the smallest supported correction, or a checked no-change diagnosis if the tested hypotheses fail. Unresolved representation questions have measured follow-up instructions; they do not justify speculative production changes or a final-gate pass.

## Validation

- Run existing scalar/domain/advisor tests, disposable differential checks, and affected allocation/clone fault checks for retained changes; then the complete integer selection.
- Inspect emitted hot paths and run the measurement task's matched probes and relevant model controls without concurrent compilation/profiling. Remove experiments and diagnostics.

## Result

Retained a reduced scalar-tell correction: restored constant-work sparse endpoint trims, kept fused destructive-cut accounting, one-survivor collapse, endpoint-aware equality, two-range disequality, and direct bounds-split allocation. At 64 ranges, final/parent instructions were 6.70M/9.73M drop-first, 3.85M/11.06M keep-last, and 4.34M/7.72M assign-min; deletion and split movement remain residual, and deep Alpha remains unresolved against XOR.

Validation:

- Independent verifier passed immutable snapshot Wdc5a95cf2ba7b02b with final int.cpp SHA-256 7f7e15d91577a57a60829b48d1ad68620d63461e83190e03f92452067707fc43.
- The complete optimized assertion-enabled ^Int:: selection and complete fault suite, including Fault::IntVar::PairBuffer, passed.
- Differential scalar checks preserved domains, cached cardinality, events, deltas, canonical ranges, clone independence, capacity policy, and recoverable allocation behavior.
- Matched probes and Alpha 1/1, 8/2, and 32/33 semantic/search checks passed; residual XOR differences remain follow-up evidence, not a final-gate pass.
