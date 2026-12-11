+++
schema_version = 1
id = "compact-031"
key = "reduce-sparse-movement-cost"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-028"]
+++
# Investigate and reduce sparse movement and first-growth costs

## Outcome

Measured expensive sparse update histories use the least necessary movement and allocation, with a clear account of costs inherent in tightly packed sorted ranges.

## Context

A packed array must move survivors after front deletion and may copy then shift on a split at full capacity. Repeating front deletions can therefore move Theta(R squared) pairs, while XOR unlinks locally; this does not apply to the already-linear bulk intersection/subtraction writers. September 7 full-array probes at 64 ranges found first-range splitting about 4.3 times XOR instructions and first-singleton deletion about 2.85 times, despite large clone/scan gains. These are shape-specific diagnostics, not model attribution. Both old sparse construction and old cloning already used one contiguous exact-live allocation; compact cloning improves element size and traversal/link work, not allocation count. A first count-increasing update after an exact compact clone necessarily grows when capacity is full.

## Boundaries

- Use current scalar shape/movement counts to locate costly real histories before changing code. Start at nq_full/gq_full, ensure_capacity/resize_buffer and perform_copy; inspect the responsible propagator only when repeated updates explain measured aggregate cost.
- Keep canonical sorted packed storage and exact-live cloning as the primary compaction point, 1.5-times working growth and live shrinking only below 25% occupancy after real range-count reduction. Do not add unordered swaps, offsets/gaps, shared buffers, clone headroom, or a new allocator/container policy.
- Investigate the smallest movement correction first. For growth plus insertion, test copying directly to final prefix/suffix positions once rather than copying the old array then shifting it. Respect initialized extents, unread iterator data, allocation failure and capacity policy. Do not add this path unless its measured frequency/cost justifies it.
- If repeated scalar pruning dominates, examine whether the consumer already knows an ordered removal set and can use one bulk tell. Prove domain, propagation/event/delta and advisor behavior before batching; intermediate notifications cannot simply be dropped. Do not construct a full snapshot to enable batching.
- When the packed representation's inherent movement dominates and no permitted local correction helps, report the quantified tradeoff and a narrow investigation proposal. Do not promise O(1) arbitrary packed-array deletion or silently broaden the representation.

## Done when

- [x] Quantify movement and growth contributions by operation position/range count, first update after clone and restoration setting. Separate small fixed allocation overhead from bytes moved, ordinary growth from rescue overflow, and requested/reusable memory from process RSS.
- [x] Demonstrate any retained correction on an actual measured history and a bounded scaling probe. For fused growth/insertion, account for total copied pairs; for batching, prove the one-pass cost and preserved observable behavior.
- [x] Keep clone/read wins as controls: compare clone-born and split-evolved sparse states, bounds-only variables, and first endpoint edit versus first split after clone. Do not attribute old clone locality to scattered nodes or reintroduce eager contraction.
- [x] Record implemented improvements or a checked no-change finding with the remaining weighted model cost. Add only missing public ordering, event/delta, alias, clone or allocation-failure regressions; keep private traffic/capacity probes disposable.

## Validation

- Run targeted scalar/bulk/clone semantic and applicable fault checks, then integer and directly affected consumer suites for retained changes.
- Compare fixed-work growth/deletion histories against immediate compact parent and XOR, and run the measured model/restoration controls. Remove temporary probes and prototypes; compact-015 remains the broad final gate.

## Result

Retained a failure-safe full-capacity nq split path that allocates before mutation and copies each retained original pair once directly into final positions. Matched 2/8/64/512-range probes reduced instructions versus the immediate parent by about 10.8%/9.1%/5.7%/4.8%; front deletion and other inherent packed movement remain unchanged and quantified.

Validation:

- Independent verifier passed immutable snapshot W4e0ca2f73fdc16b5; sole source diff SHA-256 ee70a3488418392f155edfe4404aa9d4b433c999c920f06254804ebf328f6991.
- Complete optimized assertion-enabled ^Int:: selection and complete fault suite, including Fault::IntVar::PairBuffer, passed.
- Matched split probes preserved checksums; Alpha 1/1, 8/2, 32/33 and reified black-hole 32/33 semantics/search statistics matched controls.
- No diagnostics, tests, generated files, batching, representation changes, or unrelated changes remain.
