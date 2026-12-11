+++
schema_version = 1
id = "compact-013"
key = "scalar-packed-paths"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Tighten scalar packed-domain mutation paths

## Outcome

Common scalar operations avoid generic sparse work when bounds or direct packed-array mutation is sufficient.

## Context

Compact-011 profiling found that range-domain nq performs a binary sparse lookup and generic classification, while sparse nq shifts pairs element by element. These paths are independently implementable from the iterator rewrite and primarily affect All Interval and Queens.

## Boundaries

- Add the direct bounds/range nq path and use a single overlap-safe bulk move for packed pair shifts.
- Keep binary lookup for genuinely sparse domains; previously rejected linear and hybrid lookup policies remain out of scope.
- Do not introduce a new representation, capacity policy, or maintained microbenchmark.

## Done when

- [x] Range-domain nq handles bound removal, interior split, no-op, and failure without sparse binary lookup.
- [x] Packed singleton deletion and split shifts use overlap-safe bulk movement rather than element-by-element loops.
- [x] Focused IntVar tests preserve scalar tell and modification-event behavior.
- [x] All Interval and Queens retain identical solutions, nodes, and failures.
- [x] Focused measurements against the immediate pre-task commit show the expected retired-instruction reduction without a material regression in representative controls.

## Validation

- Run focused IntVar scalar tell, transition, and event tests.
- Run optimized All Interval, Queens, and bounds-heavy control comparisons against the immediate pre-task commit; retain compact-011 and XOR as broader diagnostic references.
- Run the complete integer test set.

## Result

Added direct range-domain scalar exclusion and overlap-safe packed pair movement.

Validation:

- The complete integer suite passed.
- All Interval and Queens retained identical search results; median retired instructions improved about 2.20% and 33.01%, with runtime improvements about 1.37% and 9.81%.
- The ft06 bounds-heavy control retained identical results without a material regression.
- Independent verification passed at snapshot We26fef2fd4cf7675.
