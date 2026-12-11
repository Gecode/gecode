+++
schema_version = 1
id = "compact-005"
key = "scalar-tells"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-004"]
+++
# Tune scalar tells and small domain transitions

## Outcome

Measured scalar queries and tells use direct compact-domain paths for the hot range, sparse, assignment, and one- or two-result transitions without generic materialization overhead.

## Context

Prototype profiles tied `qcp` regressions to scalar `nq` and `eq`, and later gains came from small sparse lookup/tell specializations and avoiding no-op capacity checks. Profile the accepted pair buffer rather than copying old constants. The main seams are scalar accessors and `lq_full`, `gq_full`, `eq_full`, and `nq_full` in the integer variable implementation; see [the domain-storage review](../background/domain-storage-review.md).

## Boundaries

- Tune from operation and designated-model profiles; do not add a specialization merely because a shape can be named.
- Choose any linear, unrolled-small, or binary lookup crossover from current representative range counts and keep only the measured result.
- Keep known capacity facts visible in hot callers where that avoids measurable no-op abstraction cost, without creating a second buffer API.
- Add a lasting test only when profiling or implementation exposes a public semantic gap; do not test private optimized branches.

## Done when

- [x] Bounds-only scalar queries and tells remain allocation-free and have no systematic regression against the baseline diagnostic runs.
- [x] Sparse `nq`, `eq`, bound restriction, assignment, range-to-sparse, sparse-to-range, and common one- or two-range results use direct canonical updates.
- [x] Membership, median, regret, and scalar range lookup use the measured current-implementation strategy rather than an inherited prototype threshold.
- [x] Hot scalar paths avoid unnecessary full-result materialization, region traffic, and no-op capacity checks.
- [x] Focused semantic tests and temporary invariant checks pass, and the task result quantifies remaining per-model performance debt for the iterator-tell task and final gate.

## Validation

- Run scalar operation profiles across representative range counts and compare instructions or another fixed-work signal, runtime, allocations, and growth with the pinned baseline.
- Run `qcp` plus the bounds-heavy control at all three restoration settings, checking solutions, nodes, and failures before timing.
- Run the focused and complete integer test sets with invariant checking enabled for the focused run.

## Result

Retained binary sparse scalar lookup and the existing direct canonical tells after bounded candidates failed the 3% rule, then fixed the pinned-baseline bounds-regret regression with direct null-pointer bounds paths.

Validation:

- A like-for-like 17-case, 15-round pinned RangeList/current/candidate operation campaign matched checksums and counters; bounds-query cost improved from 1.246x baseline to 0.995x and bounds regret from 1.885x to 0.839x, with zero bounds allocations.
- Broad linear, hybrid small-lookup, composite, and isolated capacity-guard candidates preserved semantics but did not qualify under the fixed 3% improvement/no-regression rule and were removed.
- Qcp and job-shop matched solutions, nodes, and failures at restoration settings 1/1, 8/2, and 32/33 with no credible candidate regression above 3%.
- Release and assertion-enabled compact drivers, Basic 3, Dom 9, Rel 519, and all 25,488 integer cases passed; fresh independent verification passed snapshot Wc16842061f7af805.
- Remaining intermediate baseline debt stays explicit: job-shop 4.04-4.58%, qcp 9.71-10.39%, sports-league 14.10-14.28%, multi-bin-packing 0.11-1.01%, and black-hole 8.45-8.61%, with noted inconclusive cases.
