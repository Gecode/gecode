+++
schema_version = 1
id = "compact-006"
key = "iterator-tells"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-005"]
+++
# Implement and tune dedicated iterator tells

## Outcome

Range- and value-iterator tells use alias-safe dedicated merge paths for measured hot shapes, including `inter_r` and `inter_v`, while any retained full-result fallback is demonstrably rare.

## Context

The iterator contract is the stable interface, but the prototype showed that broad scratch materialization and a common commit layer hurt `sports-league`, `multi-bin-packing`, and `black-hole`. It also showed distinct dependent-iterator and unread-source overwrite failures. Work in the six `narrow`, `inter`, and `minus` range/value tell families, guided by [the domain-storage review](../background/domain-storage-review.md) and prototype commit `2bceecd9ba`.

## Boundaries

- Implement `inter_r` and `inter_v` directly and profile the remaining non-scalar families and result shapes before adding further specializations.
- Treat dependent-input detachment and in-place write-frontier safety as separate obligations.
- Use stack storage for small detached inputs and `Region` only when aliasing or result size requires it; keep common independent and small-result paths allocation-free where measurement supports that.
- Freeze fallback coldness per designated model/restoration run across all six range/value iterator-tell families. Call share is generic full-result calls divided by all range/value iterator-tell calls. Processed-element share is input plus output elements handled by the generic full-result path divided by the corresponding input plus output elements handled by all six families.
- A run is cold only when both shares are below 0.5% and 1%, respectively. A run with iterator-tell calls but zero fallback calls is cold. A run with zero iterator-tell calls is uninformative and must be reported rather than counted as cold. Contributors to any informative run that fails either aggregate threshold must receive dedicated paths until the run passes.
- A generic full-result materialize-and-commit path may remain only for unusual dependent or highly fragmented shapes after every informative designated run satisfies both coldness thresholds.
- Do not redesign the propagators that supply these iterators in this task.

## Done when

- [x] All six range/value tell families preserve canonical ordering, cardinality, outer bounds, deltas, and exact `ME_INT_*` behavior for empty, unchanged, bounds-changing, interior, and assigned results.
- [x] Direct range and value intersection handle common independent and dependent cases without routing through the generic full-result fallback.
- [x] Range/value narrow and minus use direct in-place, stack-detached, or merge paths for the contributors required to bring every informative designated run below both frozen fallback thresholds.
- [x] `test/int/basic.cpp` covers duplicate value inputs and public range/value order, while sparse and shared cases in `test/int/dom.cpp` and `test/int/rel.cpp` cover dependent input, narrowing order, and results that grow toward unread source pairs.
- [x] Instrumentation records aggregate fallback call share and processed-element share for each designated model/restoration run, identifies contributors to a failed run, and shows that every retained fallback satisfies both coldness thresholds; zero-iterator runs are reported separately and temporary counters remain only until the final gate.
- [x] Intermediate runtime and allocation results are recorded for every designated model without averaging away an individual regression.

## Validation

- Run operation-level profiles for each iterator family over one-, two-, medium-, and highly fragmented inputs, with independent, dependent, duplicate-value, and self-overwrite cases.
- Run the designated models at all three restoration settings and compare solutions, nodes, failures, runtime, aggregate fallback call share, aggregate fallback processed-element share, region use, and growth with the pinned baseline.
- Run focused ordering/narrowing regressions, the complete integer test set, and temporary differential sequences with the invariant checker enabled.

## Result

Replaced all six range/value iterator tell families with direct alias-safe pair-buffer writers, eliminated generic full-result fallback, and made temporary diagnostics genuinely opt-in.

Validation:

- Independent algorithm review plus 180,000 randomized differential operations, duplicate/dependent/>16-range overwrite probes, Release/Debug operation harnesses, focused Basic/Dom/Rel checks, and all 25,806 integer cases passed.
- All 15 designated model/restoration rows were informative and cold with zero fallback calls and processed elements; Region use occurred only for black-hole large-source snapshots beyond the 16-pair stack boundary.
- Fresh diagnostics-off Release and Debug builds contained no diagnostic definitions, symbols, profile output, or harness target; explicit-ON builds covered both libraries and template call sites and produced the required profiles.
- The corrected diagnostics-off task-start campaign preserved all semantic tuples, produced 8 credible and 7 high-CV inconclusive rows, and showed no apparent regression above 3%; black-hole improved credibly by 3.30-3.39% across restoration settings.
- Fresh independent verification passed snapshot Wc2559df816f73165, including raw timing/coldness recomputation, minute-format parser handling, guard behavior, snapshot safety, and brief alignment.
