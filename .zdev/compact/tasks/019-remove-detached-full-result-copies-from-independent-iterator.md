+++
schema_version = 1
id = "compact-019"
key = "finish-independent-streaming"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-014", "compact-024"]
+++
# Adopt exceptional iterator results without copying them back

## Outcome

Independent intersection and subtraction use bounded automatic rescue storage on their in-place path and adopt exceptional allocated results directly, with linear total movement.

## Context

The inter_ranges/minus_ranges writers in gecode/int/var-imp/int.hpp rescue two unread pairs, then detach on overflow or capacity exhaustion and call commit_result to copy the complete output back. One source range can yield arbitrarily many fragments before later ranges are consumed; no fixed rescue capacity covers every input. compact-014 owns unchanged/single-result intersections, and compact-024 measures the shape distribution used here. The user explicitly permits exceptional allocation while prioritizing allocation-free common tells.

## Boundaries

- Keep the current source range in a local value and a small per-call FIFO of rescued unread pairs. The logical unread source is FIFO followed by the unread array suffix. Before output overwrites the next unread slot, rescue that pair and advance the array reader; fall back before overwriting when the FIFO is full.
- On exceptional fallback allocate final Space-owned storage, copy the emitted prefix once, continue consuming current/rescued/unread source ranges, and adopt the final allocation at completion. Do not copy it back through commit_result. A one-range result returns to inline bounds.
- Keep 1.5-times growth. Ordinary owned growth is safe once all old source ranges, including rescued ones, have been consumed. Do not confuse external-input exhaustion with source-domain exhaustion.
- Bound total moved/copied pairs by O(old ranges + consumed input ranges + output ranges). Do not repeatedly shift the unread suffix for each split. After subtraction input exhaustion, move the untouched suffix at most once. Exceptional old/new allocation overlap is allowed; routine source snapshots and input pre-materialization are not required or desired.
- Preserve all ordered canonical ranges, alias contracts, events/deltas and compact-014 fast paths. Do not add Region use, unordered swaps, a container hierarchy or a public API. Dependent tells stay alias-safe; their small-result optimization is separate work.

## Done when

- [x] Document read/write/rescued/unread invariants, the switch to allocated output, growth behavior and a linear total-movement argument. Apply compact-024 evidence to the small rescue capacity; do not claim it is universally sufficient.
- [x] Both independent families eliminate complete-result copy-back, including rescue overflow and capacity exhaustion. Preserve the current source pair and all rescued/unread pairs across the switch and preserve allocation-failure behavior.
- [x] Focused public regressions cover many cuts inside one long range followed by more unread ranges than FIFO slots, exact-capacity clones, input exhaustion with rescued ranges, canonical order/cardinality and clone independence. Reuse existing cases where adequate.
- [x] Disposable differential/allocation/movement probes verify correctness and linear scaling as both early fragments and unread suffix length grow; routine shapes fit their existing capacity without extra allocation. Record exceptional frequency and bytes, not just allocation count.

## Validation

- Run targeted assertion-enabled/differential cases, then the complete integer and affected consumer tests.
- Compare allocations, copied/moved bytes, instructions and runtime against the immediate pre-task commit and pinned XOR baseline; run existing model controls and applicable allocation/clone fault checks. Remove diagnostics; compact-015 owns broad final acceptance.

## Result

Independent intersection and subtraction retain the two-pair in-place rescue path, switch safely to Space-owned output on exceptional pressure, and adopt the completed allocation directly with linear total movement and no full-result copy-back.

Validation:

- Independent verifier passed snapshot W5ee0ac0ad9b52dd9; coordinator comparison returned equal=true.
- Assertion-enabled focused tests, the complete optimized Int selection, affected Set consumers, full fault checks, and 80,000 randomized differential calls passed.
- Thirty-eight fragmentation/suffix sweeps satisfied moved_bytes <= 24*(old+input+output ranges); cuts=64/suffix=64 saved one allocation and about 1.5 KiB movement versus the parent in each family.
- Targeted fault injection hit initial detach and detached realloc for both families, preserved the source, and allowed retry; alternating parent/XOR performance and real-model control evidence retained identical semantics.
