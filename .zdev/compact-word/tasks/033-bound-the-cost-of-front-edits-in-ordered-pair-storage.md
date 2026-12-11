+++
schema_version = 1
id = "compact-word-033"
key = "ordered-front-movement"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-029"]
+++
# Bound the cost of front edits in ordered pair storage

## Outcome

A small ordered-storage experiment either removes relevant repeated suffix movement or establishes the remaining architectural limit precisely.

## Context

Task028 drop_first/split_first/delete_first at 128 ranges cost 3.61x/5.64x/4.743x XOR. gq_full and nq_sparse move the suffix, so repeated front erasure can move quadratic total bytes; clone slack alone cannot fix this. compact-038 rejected a movable window from older profiles with less than 0.4 moved pair per tell. Read that report and the new diagnosis before deciding whether its workload assumption still holds.

## Boundaries

- No unordered swapping, linked overflow, chunked trees, general gap container or larger object. A larger redesign requires a separately reviewed follow-up.

## Done when

- [x] Separate lookup, erased-width accounting, allocation and survivor movement in current scalar and iterator paths. Record scaling and model contribution; do not confuse a synthetic worst case with the cause of all model regressions.
- [x] Evaluate at most one minimal contiguous live-window/headroom design if current cost or scaling warrants it. Define allocation base, live begin/end, usable front/tail capacity, freeing, rebasing, clone reset and all writer accesses within the 64-byte object. Prefer shifting the smaller side when capacity permits; preserve sorted order and plain forward/backward traversal.
- [x] Demonstrate behavior under repeated front deletion, front/middle/tail splits, alternating split/prune, collapse and dependent writers. Count all shifts, rebases and allocations across whole sequences; do not claim constant-time arbitrary insertion or hide a new quadratic rebase pattern.
- [x] Retain a correct useful variant for combination or report a quantified no-change result. Explicitly list remaining failing ancillary operations and what broader design would be needed; a low model hit rate does not turn a frozen ancillary failure into a pass.

## Validation

- Reuse order, iterator-copy, clone, dependent tell, event/delta and allocation-failure checks; assertion/sanitizer runs are required for changed pointer/ownership rules.
- Measure small/large iteration and clone controls as well as mutations, with diagnosed model histories. Preserve existing traces and use bounded disposable scaling probes; no new maintained container-test framework.

## Result

Rejected the single contiguous live-window prototype after it removed repeated front shifts but regressed complete queens searches and merely converted adverse shifts into equal-byte rebases.

Validation:

- Corrected word-to-external transition passed assertion-enabled and ASan/UBSan differential runs with baseline output hash
- Complete sequence, dependent writer, Int::Basic, Int::Dom, 64-byte layout, clone, and all 24 fault checks passed
- Retained raw counters, operation timings, model timings, exact runner scripts, and explicit mapping of all 44 remaining ancillary failures
- Measured 65016-byte front-delete shift removal, 32-rebase adverse history, endpoint/split/clone costs, and roughly 4 percent slower queens searches
- Fresh independent verifier passed unchanged snapshot W4196ad87abedbafe with no findings
