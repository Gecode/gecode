+++
schema_version = 1
id = "compact-018"
key = "incremental-sparse-bounds"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-013"]
+++
# Update sparse bounds without rescanning retained ranges

## Outcome

Sparse lq and gq maintain cached cardinality from removed values and leave untouched pairs alone when the first or last range is merely trimmed.

## Context

In gecode/int/var-imp/int.cpp, lq_full sums the retained prefix; gq_full copies and sums the retained suffix even when first equals zero. With many live ranges, a one-value endpoint trim is therefore linear in domain size. The XOR implementation updates such endpoints locally. Compact-013 owns nq and its pending changes; this task addresses the separate bound-restriction paths.

## Boundaries

- Keep cached cardinality, binary search for cross-range lookup, and the current representation.
- Check endpoint-local trims before general lookup. For cross-range removal subtract removed widths and the partial endpoint from old cardinality; use one overlap-safe move only when deleting a nonempty prefix.
- Do not add prefix-sum metadata, offsets, alternate lookup policies or private-layout tests.

## Done when

- [x] Trimming within the existing first or last range performs constant domain work, with no scan or copy of untouched pairs.
- [x] Cross-range restrictions compute exact cardinality from removed ranges; gq moves the surviving suffix at most once and lq does not move it.
- [x] Focused public checks cover interior endpoint trims, bounds landing in holes, removal to one range or assignment, large signed endpoints, exact events/deltas and clone independence.
- [x] Disposable operation measurements show the expected scaling improvement for 2, 64 and 1024 ranges; bounds-only and fixed-model controls show no credible regression attributable to this change.

## Validation

- Run focused scalar/domain tests and the complete integer selection.
- Use a disposable operation probe with the same compiler/flags, fixed work and alternating order on 2/64/1024 ranges; record raw work/timing samples and run compact-001's existing 15-row controls for regression diagnosis. The repaired broad final gate is owned by compact-015.

## Result

Made sparse lq/gq endpoint trims constant-work and cross-range restrictions update cardinality from removed widths, with one overlap-safe gq suffix move and width-safe arithmetic across Int::Limits.

Validation:

- Independent verifier passed corrected snapshot Wc6f84789daffd552; coordinator comparison returned equal=true.
- Release Int::Basic and Int::Dom passed; public checks cover events, deltas, holes, assignment, clone independence, and signed-limit cases.
- UBSan public wide-domain probe removed more than INT_MAX values without undefined behavior and produced min=2, max=10, size=3, event=2.
- Disposable 2/64/1024-range measurements confirmed constant endpoint work; 15 fixed-model rows preserved semantics and showed no credible attributable regression, with symmetric black-hole timeouts.
