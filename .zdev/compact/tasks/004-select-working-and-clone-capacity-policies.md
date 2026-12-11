+++
schema_version = 1
id = "compact-004"
key = "capacity-policy"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-003"]
+++
# Select working and clone capacity policies

## Outcome

The complete pair-buffer implementation uses one selected working-growth policy and one selected clone-capacity policy under explicit structural-memory and performance decision rules.

## Context

Capacity is local mutable state in a `Space`, and clone capacity is a separate restoration decision. Compare exactly three working policies: exact-fit growth; the provisional capacity-two, 1.5-times rule; and capacity-two doubling. For each working policy compare exact-live clone capacity, `live+1`, and the working policy's capacity for `live+1`. Evaluate the nine combinations jointly because working slack, clone bytes, and first-post-clone growth interact. The previous prototype is evidence for including these cases, not for choosing the winner; see [the domain-storage review](../background/domain-storage-review.md).

## Boundaries

- Compare only the three named working policies and three named clone policies; do not build a configurable capacity subsystem or keep runtime policy switches.
- Reject any combination that grows `IntVarImp`, allocates in bounds mode, exceeds replaced live `RangeList` bytes for a measured shape, or misses the 25% medium/high-fragment pair-byte reduction. If no combination survives, do not select a policy or continue tuning: stop for a brief-level representation decision.
- Use the structurally valid provisional combination—capacity-two 1.5-times working growth with exact-live clone capacity—as the control. An alternative qualifies only if it has no credible runtime regression above 3% against the control on any fixed-manifest case and has a credible improvement of at least 3% on one or more cases.
- Rank the provisional control and every qualifying alternative by the lowest worst per-case median runtime ratio against the control. For ranking, assign ratio 1.0 to a case whose paired comparison misses the frozen credibility rule. Break equal scores by lower requested capacity bytes and then lower measured allocator high-water bytes; exact remaining equality retains the provisional combination.
- If the provisional combination fails a structural gate, rank every structurally valid combination by the same worst per-case score against the pinned baseline, using ratio 1.0 for an inconclusive case and the same memory tie-breaks. Resolve exact remaining equality in this fixed order: exact-fit, 1.5-times, then doubling working growth; within each, exact-live, `live+1`, then working-policy capacity for `live+1`. Record any remaining regression as performance debt.
- Do not specialize tell algorithms or lookup search beyond what is required to compare capacity policies, and do not add lasting tests for private capacity values.

## Done when

- [x] All nine named working/clone combinations that pass the structural precheck are measured for allocation count, copied bytes, slack, requested bytes, allocator high-water, clone time and bytes, and first-post-clone growth.
- [x] The joint control, qualification, worst-case score, inconclusive-case value, memory tie-breaks, and final fixed order select one complete working/clone combination without an implementer-defined candidate, threshold, or statistical rule.
- [x] The selected policies preserve the unchanged base-object footprint, null-allocation bounds mode, and every structural pair-storage gate.
- [x] Only the selected production policies remain; provisional and rejected alternatives and switches are removed.
- [x] The task result records the selected combination, the bounded alternatives, and any remaining performance debt without treating intermediate baseline deltas as the final 5% hard gate.

## Validation

- Run the operation probes for one-, two-, medium-, and highly fragmented domains, including repeated growth, shrink-to-bounds, cloning, and first update after cloning.
- Run the designated models at all three restoration settings and compare solutions, nodes, failures, clone metrics, runtime, and memory with the provisional control and pinned baseline.
- Run focused integer and clone/recompute tests after removing rejected policies.

## Result

Selected capacity-two 1.5-times rounded-up working growth with exact-live clone capacity after the fixed joint structural and multi-model comparison; doubling failed the compactness gate and no surviving alternative qualified under the 3% rule.

Validation:

- All nine named combinations were represented; six rows survived as five distinct binaries, with the exact-fit duplicate proved equivalent and all doubling rows rejected at live five/capacity eight (80% of replaced RangeList bytes, above the 75% limit).
- The rotating 15-case campaign preserved semantic results, used positive RSS and allocation counters, and retained control with worst score 1.0; requested/copy/clone/high-water metrics and intermediate baseline debt are recorded in the retained evidence.
- Final checks passed 25,488 integer cases, 16 branch cases, focused compact/Basic/Dom/Rel coverage, and qcp at all three restoration settings with identical solutions, nodes, and failures.
- Fresh independent verification passed snapshot Wef4ff1e1558433df; the brief records the selected policy without overclaiming and the lasting test assertion is policy-neutral.
