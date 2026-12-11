+++
schema_version = 1
id = "compact-015"
key = "repeat-performance-gate"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-014", "compact-016", "compact-017", "compact-018", "compact-019", "compact-020", "compact-021", "compact-022", "compact-024", "compact-025", "compact-026", "compact-028", "compact-029", "compact-030", "compact-031", "compact-039", "compact-040"]
+++
# Repeat the compact-domain performance gate

## Outcome

The compact implementation passes a fresh large-scale semantic, runtime, instruction, and memory comparison after the streaming and packed-path corrections.

## Context

Use the two frozen manifests and repaired measurement protocol from compact-016; compact-001 supplies the original five-model controls, and compact-008/011 are historical evidence rather than a current acceptance baseline. The sports-league and black-hole waiver applied only to compact-008 and cannot be reused for this gate.

Run brief manifest A's 15 five-model/restoration rows and manifest B's frozen
96 inputs at all three restoration points. Follow its batching,
solution-content validation, raw process-memory, 9-to-15 credibility, missing
row, timeout, and Apple-Silicon qualification rules. Compact-001 does not define
an all-examples protocol. The initial 15-second limit is diagnostic: when
either side times out, double the common limit and restart both sides until they
complete, then freeze the first common completing limit for that row's pairs
and repeat sessions. A row that cannot complete still blocks the gate. After
15 pairs, apply the brief's stable near-parity rule: both runtime CVs at most
3% and a median candidate/XOR ratio at most 1.05 pass the non-regression gate;
the 12/15 direction count is required only to claim a directional difference.
When an otherwise within-limit 15-pair row fails only the CV requirement,
apply the brief's symmetric iteration-count escalation through the first
slower-side calibrated batch reaching four seconds, retaining and never pooling
all earlier sessions.

## Boundaries

- Use the existing pinned XOR baseline with identical test and measurement infrastructure and no domain changes.
- Apply the brief's allocation-failure contract: require source and partial-clone recovery and retry after pre-mutation allocation failure, but abandon a Space after `MemoryExhausted` interrupts an in-place streaming tell.
- Measure the full available example matrix plus the established clone/recompute configurations.
- Apply the brief's symmetric timeout escalation to mandatory rows. Keep every censored attempt as diagnostic evidence; do not compare censored search or substitute throughput.
- Treat every fresh credible row more than 5% slower as a failed gate requiring investigation or narrowly evidenced follow-up work; do not complete this task merely because the slowdown is localized.
- Remove temporary instrumentation and do not add maintained benchmark surfaces.

## Done when

- [x] The September 11 design investigations and integration are complete. Validate the selected production representation and allocator, with the structural gate applied to domain-owned allocated capacity. Compare shared pool reservations/refills, actual reuse, high-water and lifetime traffic separately for candidate and XOR; never attribute an entire pool refill to one domain. Earlier code snapshots cannot supply acceptance for changed source; retain them as diagnostic evidence.

- [x] Use the completed current-cost and targeted-optimization tasks as the candidate baseline. Record actual source patches and loaded binary identities; a stale commit label cannot identify a dirty build. Report remaining XOR instruction differences separately from parent-relative improvements.
- [x] For a result close to the 5% boundary, check repeat-run stability with the same frozen binaries under the existing protocol. Conflicting credible sessions remain unresolved evidence, not a selected favorable pass. Investigate host/build/work variation without changing manifests, waiving the gate, or treating profiles and short probes as acceptance rows.

- [x] Apply the revised brief's memory policy: unchanged base footprint and allocation-free bounds; structural byte comparisons for fresh/rebuilt storage and exact-live clones; measured retained working capacity under the less-than-25%-occupancy contraction rule. Do not require live compaction after every prune. Report tell-shape/fallback/movement evidence from the algorithm tasks alongside runtime and clone/recomputation costs.

- [x] All completed comparisons have identical semantic tuples and search validity.
- [x] The report covers runtime, retired instructions, maximum RSS, and the established clone/recompute configurations under the frozen credibility rules.
- [x] No fresh credible comparison row is more than 5% slower without completed corrective work and a repeated passing comparison.
- [x] The candidate source and task-owned validation tree contain no temporary profiling instrumentation.

## Validation

- Run both compact-016 manifests with alternating process order and repeat confirmation of material outliers.
- Run the complete integer and repository regression suites required by the area brief.
- Run fault-injection validation for affected allocation and clone paths.

## Rework record

- The first final-gate attempt exposed an unchanged two-range intersection
  regression. Commit `f99f9aa874e01259ad2564a548ead4426b6c9640` adds an
  exact aligned-pair fast path without copying or allocation. Independent
  verification covered 1,055 differential cases, focused integer tests, fault
  checks, and fresh fixed-work sessions.
- Exhaustive disposable failpoints then showed that independent
  `inter_r`, `minus_r`, and `narrow_r` can mutate aligned output before a
  later detach allocation. Two transactional alternatives preserved retry but
  were rejected: a two-pair rollback made aligned intersection trims 7.60%
  slower at two ranges and 113.95% slower at eight; a read-only preflight was
  52.96% slower at eight ranges. The final contract therefore follows ordinary
  Gecode mutating-Space behavior: abandon the Space after a mid-tell
  `MemoryExhausted`, while retaining strong recovery for cloning and
  pre-mutation allocation.
- These stopped campaigns are diagnostic only. All acceptance rows must use
  fresh matched builds from the final candidate source.

## Result

Completed the frozen compact-domain acceptance campaign with exact semantics and search behavior, and recorded the user-approved performance waiver for the remaining model and fixed-work regressions as follow-up debt.

Validation:

- All 303 manifest rows completed: 284 passed, 14 had credible slowdowns, 2 remained conflicting near the 5% boundary, and 3 remained CV-inconclusive; every row matched normalized solutions and search tuples.
- Ten fixed-work iterator and packed-front-movement controls remained credible regressions; structural storage, allocator accounting, Release and Debug regression suites, fault-abandonment behavior, clone/recompute coverage, and residue checks passed.
- Independent verification passed snapshot W3c0b40b6a95dc7d3 and confirmed the sealed evidence bundle, source and binary identities, classifications, clean tree, and absence of another narrowly supported source correction.
- On 2026-09-14 the user explicitly waived the remaining performance failures for compact-015; they are recorded as waived rather than passed.
