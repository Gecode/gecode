+++
schema_version = 1
id = "compact-043"
key = "compare-allocated-aligned-bitsets"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-041", "compact-042"]
+++
# Compare conventional allocated aligned bitset domains

## Outcome

A complete disposable domain candidate establishes whether a conventional one-to-four-word allocated bitset beats current compact and XOR while preserving cheap bounds paths, ordered semantics and Space ownership.

## Context

This is the primary alternative in the September 14 brief and [aligned-bitset plan](../background/bitset-alternatives-plan.md). It is deliberately independent of inline-bitset success. A null storage pointer still means bounds; non-null storage selects either ordered pairs or an allocated dense word array. The aligned covering interval, not cardinality or unrounded span, determines W. Four header-free words occupy 32 bytes, no more than the minimum fragmented XOR domain payload. Use the prerequisite demand and hot-path reports, existing scalar/bulk tell seams, and compact-037/040 differential and fault cases.

## Boundaries

- Prototype bounds, pairs and allocated bitsets only, including a one-word allocation. Start with W<=4 for fragmented domains. Keep words ordered and interior zero words in place; no Compact-Table swaps, sparse/inverse indexes, rank-compressed dictionaries, shared mutable storage, general containers or ISA-dispatch framework.
- Preserve the 64-byte IntVarImp and allocation-free bounds. Verify actual field layout/allocation rounding. Compare 16-byte and, where supported by measured consumer costs, 24-byte range cursors; no production/public change is adopted in this task.
- Keep the aligned allocation base fixed during pruning, record exact capacity for Space disposal, and independently clone only the first-to-last live word interval including interior zeros. Do not shift/rebase live words or return memory eagerly. Pair fallback retains existing growth/shrink rules.
- Use direct indexed bit tests, scalar bit clear/size decrement, mask/popcount bulk updates and affected-end scans. Preserve all query, ordering, event/delta, dependent-input and allocation-failure contracts, including narrow_v intersection semantics.
- Investigate an R admission guard only if few-run results justify it, and at conversion points where R is already available. Test two/eight-word limits only if evidence warrants; eight words require an explicit sparse-clone memory policy because the automatic XOR payload bound no longer holds.
- Leave production and maintained tests unchanged. Retain a concise indexed background/allocated-aligned-bitset-result.md with reproducible algorithms, layout, policies, measurements and disposition; do not retain temporary source copies or raw dumps. Existing tests first; disposable semantic cases may cover real gaps.

## Done when

- [x] Implement complete construction, min/max/size/range/assigned/membership/median/regret queries, both ordered iterator directions, cloning, scalar lq/gq/eq/nq, and all six range/value tell families with both dependency settings.
- [x] Use mathematically correct 64-bit outward alignment for negative and limit values, mask unused edge bits, and derive word/bit offsets without signed overflow or invalid shifts. Apply the actual aligned word-count limit, including intervals whose unrounded span would misleadingly qualify.
- [x] In an existing bitmap, ordinary scalar interior deletion performs no allocation, movement, popcount or endpoint scan; initial entry into an allocated bitmap may allocate. No-op tells avoid stores and notification. Bulk range updates visit input and words monotonically in O(I+W), without per-value interval expansion or restarting input for every word.
- [x] Dependent eligible results use bounded local output words before publishing, at most 32 bytes at W<=4; unrelated paths do not inherit the scratch frame. Wider replacement follows safe existing fallback contracts. Verify empty/failure, bounds collapse and exact notifications.
- [x] Choose conversion before a would-be pair allocation/growth, during construction/clone or a relevant threshold-crossing bounds cut. Measure split/collapse reallocation histories and clone conversion costs; do not add per-query eligibility scans or maintain exact bitmap run counts solely for policy.
- [x] Measure actual payload/capacity, cloned word interval, allocation and Space high-water/reuse separately from RSS and shared pool refills. Verify the four-word XOR bound and retain exact pair-byte comparisons; no claim that only nonzero words are copied.
- [x] Run complete fixed-work coverage and fresh Alpha/reified-black-hole at all three restoration settings, previous A15 black-hole and B1 all-interval deficits, and prerequisite-selected bounds/wide controls against current compact and pinned XOR. Investigate material overhead with measured revisions; freeze policy before decision sessions.
- [x] Record a supported candidate or explicit rejection, not production adoption. Seek at least 10% targeted instruction savings with credible wall-time support, no systematic bounds regression and no credible targeted-model loss above 5% versus current compact. Report remaining XOR deficits separately; no old waiver counts as a pass.

## Validation

- Reuse qualified fixed-work/model runners with matching source/build identities, exact solution/search content, alternating order, and the brief's 9-to-15/stability rules. Keep the full 303-row campaign for final validation.
- Run focused Int::Basic, Int::Dom, iterator ordering/delta, branching/support, extensional/linear and Set::Int consumers; reuse the differential corpus for negative/limit values, word boundaries, zero/full/cross-word runs, aliases, transitions and clone independence.
- Run assertion and ASan/UBSan checks and existing clone/fault suites with disposable bitset-aware allocation probes. Independently verify before-publication recovery and the existing abandon-after-mid-tell-failure contract.
- Independently review algorithms, layouts, measurements and negative/positive disposition; verify production and maintained tests remain unchanged.

## Result

Rejected the complete allocated aligned W1-W4 bitset candidate after semantic, fault, memory, and paired performance qualification.

Validation:

- Independent verifier passed at snapshot W992ed1def3aeb061.
- Release and ASan/UBSan differentials matched the 545-line current-compact oracle; focused consumers and allocation-fault suites passed.
- Fifteen-pair fixed/model comparisons, explicit A15/B1 controls, and measured Space/RSS evidence support rejection; the 303-row campaign remains deferred to compact-046.
