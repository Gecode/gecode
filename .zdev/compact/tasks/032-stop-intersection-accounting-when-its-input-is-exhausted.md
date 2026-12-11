+++
schema_version = 1
id = "compact-032"
key = "avoid-discarded-cardinality-scans"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Stop intersection accounting when its input is exhausted

## Outcome

Intersection computes its result size without scanning a discarded domain tail; destructive scalar cuts avoid disproportionate accounting when a measured simpler path helps.

## Context

The September 11 audit of b39c9a0100 found that independent inter_ranges in gecode/int/var-imp/int.hpp computes kept widths, subtracts them from source widths, then scans every remaining source pair after input exhaustion solely to finish removed cardinality. Keeping the first two of R ranges therefore still reads the discarded tail. Array ownership permits constant-work disposal, unlike XOR list disposal. In int.cpp, lq_full also sums K discarded ranges even when only two survive; compact-029 already handles endpoints and one-survivor collapse. Start with these bodies and existing Int domain/iterator/delta tests.

## Boundaries

- Keep the current representation, cached cardinality, ownership, capacity policy and all tell-specific events/deltas. Preserve dependent input visibility, single-pass consumption, rescue safety and direct result adoption.
- Accumulate kept cardinality for intersection and stop accounting once the input is exhausted. Verify unsigned-width arithmetic over supported integer limits and classify no-change from the actual intersection result.
- For scalar cuts, investigate binary boundary location plus summing the smaller side only if the retained-small-prefix case warrants it. Preserve O(1) endpoint/one-survivor paths and avoid adding lookup overhead to every cut. A checked no-change scalar conclusion is valid.

## Done when

- [x] Demonstrate the intersection change on tiny kept prefixes of increasingly large domains: work depends on visited source/input/output and any contraction copy, rather than the discarded tail.
- [x] Check unchanged, empty, one-range, two-range, split/displaced, rescue-overflow and dependent intersections; domains, sizes, events/deltas and clone independence agree with the baseline.
- [x] Record the scalar accounting decision with complexity and matched small/large probes; include required suffix movement in gq costs.
- [x] Retain the smallest supported correction and record parent-relative and XOR results with exact reproduction commands. Remove diagnostic counters and probes.

## Validation

- Reuse focused assertion-enabled domain, iterator and advisor checks; add only a missing public-semantic regression exposed by this change.
- Run the complete integer selection and affected pair-buffer/clone fault tests for retained changes. Use the brief protocol for targeted model checks, including bounds-heavy and early-exhaustion cases; the full matrix remains compact-015.

## Result

Stopped discarded-tail cardinality accounting in intersection and fixed two-survivor scalar cuts while preserving compact-domain semantics.

Validation:

- Independent verifier reproduced constant-time intersection and two-survivor lq/gq scaling through 16,384 ranges against immediate parent and pinned XOR.
- Assertion-enabled Int::Basic and Int::Dom::Range checks passed at elevated iterations.
- Fault::IntVar::PairBuffer and Fault::Clone checks passed.
- git diff --check passed and only task-owned production files changed.
