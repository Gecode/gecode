+++
schema_version = 1
id = "compact-020"
key = "bound-contracted-capacity"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-018", "compact-019", "compact-025", "compact-026"]
+++
# Shrink working buffers only after substantial contraction

## Outcome

Cloning remains the primary domain compaction point. Live sparse buffers return capacity only after substantial contraction, with enough headroom to avoid shrink/grow oscillation.

## Context

The current buffer retains old capacity whenever pruning leaves multiple ranges. Earlier task wording proposed shrinking above 1.5 times live count, which would compact too eagerly. The user instead chose 1.5-times growth and a low-occupancy shrink candidate around 25%, emphasizing that cloning normally performs compaction in Gecode. Source allocation is reusable within a Space and freeing it need not reduce process RSS. The affected seams are capacity/completion helpers and scalar/iterator tells in the IntVarImp files; compact-019, compact-025 and compact-026 establish their final ownership paths.

## Boundaries

- Preserve 1.5-times growth, exact-live clone allocation, null bounds storage and the existing IntVarImp footprint. Clones copy only live sorted pairs regardless of source slack. Do not add a policy framework or unordered swaps.
- Implement and measure this concrete candidate: only after a real decrease in live range count, and only if 4*live_count < capacity, shrink to max(2,ceil(1.5*live_count)). Use overflow-safe arithmetic. At exactly 25% occupancy, do not shrink. One-range results still normalize immediately to inline bounds. This supersedes the previous 3/2 threshold and 5/4 target.
- No-op, endpoint-only, count-preserving and failed tells must not allocate for contraction. Do not shrink a just-adopted suitably sized result. Clone compaction does not depend on the live-shrink trigger.
- Preserve canonical order and ownership through allocation/copy/free. Do not use typed Space::realloc's shrinking branch, whose audited m-n free calculation is outside this task; any kernel correction is separate work.
- The fresh/grown/rebuilt and clone structural byte comparisons remain as defined in the revised brief. Intentionally retained capacity between live-shrink points is reported against its history, not forced below the old per-tell byte ratio. Keep all runtime gates. Record a measured blocker/follow-up if this candidate fails; do not silently change thresholds.

## Done when

- [x] Every scalar and iterator path applies the policy only after a genuine range-count contraction. Disposable boundary checks cover just above, at and below 25% occupancy, including small counts, a 100-to-2 contraction and an already suitably sized adopted result.
- [x] Exact-live clones of slack source buffers compact independently without changing their source. Repeated endpoint edits and split/prune cycles near a stable size cause no contraction-driven allocations; long monotone pruning triggers only widely spaced contractions.
- [x] Report live pairs, capacity, requested bytes, reusable Space bytes/high-water, cloned bytes and first post-clone growth separately. Compare the candidate with retaining capacity until cloning across full-copy, default and recomputation-heavy controls; report release/replay work as well as memory savings.
- [x] Canonical semantics, exact events/deltas, clone independence and applicable allocation-failure behavior are preserved. Permanent tests cover only missing public semantic cases; thresholds and private-capacity behavior remain disposable measurement checks.

## Validation

- Run focused transition, iterator, clone and applicable fault tests plus the integer suite.
- Use disposable contraction and split/prune histories and existing model controls with matched builds. Record runtime and allocation evidence; compact-015 owns the corrected broad final gate.

## Result

Added best-effort sparse-buffer contraction after genuine range-count decreases: below 25% occupancy, non-adopted working buffers shrink to max(2, ceil(1.5 times live count)), while cloning remains exact-live and optional allocation failure retains valid storage.

Validation:

- Fresh independent verifier passed corrected immutable snapshot W6e878bd37d967c62; coordinator comparison equal=true.
- Boundary probes confirmed capacity 100 retained at 26 and 25 live ranges, shrank to 36 at 24, and 100-to-2 shrank to 3; monotone pruning contracted only at 24, 8, and 2.
- Contraction-specific fault injection returned the normal event with canonical 24-range capacity-100 storage, exact-live clone capacity 24, later successful updates, and successful no-fault contraction to 36.
- Release/replay accounting separated live/requested/copied/reusable bytes, contraction-local transient high-water proxy, and RSS; contraction-heavy black-hole runs returned up to 9,078,976 pair bytes to Space reuse and retired fewer instructions than retention.
- All 15 parent/candidate controls preserved semantics; six credible runtime rows were +0.79% to +1.35%, below the frozen 5% gate, and nine noisy rows remained explicitly inconclusive.
- Full integer suite, focused Basic/Dom/Rel/Set::Int, PairBuffer fault checks, clone/adoption probes, and git diff --check passed.
