+++
schema_version = 1
id = "compact-word-042"
key = "install-known-word-results"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-039"]
+++
# Install word results using known state and result metadata

## Outcome

A coherent word finalization candidate uses existing result facts and trusted subset contracts to reduce complete tell cost without weakening checked replacement behavior.

## Context

Task039 measured M029 at 1.379x XOR time and 1.554x instructions with zero allocation/escape and one commit/notification. It did not locate all 71 extra instructions. Read ../../../misc/compact-inline-word/task039/README.md and task013/README.md. In int.cpp, commit_result/adopt_result already know endpoints, size and event before commit_word derives them again; narrow_word_subset in int.hpp already excludes empty/equal results. Native SupportSet::tell in gecode/int/linear/int-dom.hpp is a real trusted consumer.

## Boundaries

- Public narrow_r retains off-word and absent-bit replacement escape. Do not assume all input ranges are disjoint or change dependent-input visibility. Private trusted calls must document and enforce their existing ownership/subset preconditions.
- Preserve bounds, word and external semantics and footprints. No broad propagator redesign, SupportSet payload overlay replay, intrinsic-dispatch framework or unconditional extra loop bookkeeping.

## Done when

- [x] Measure a small word-origin finalization path for proven changed subsets separately from checked generic replacement. Avoid redundant mode/base/equality checks only where caller contracts prove them unnecessary.
- [x] Reuse exact endpoints/cardinality/event from canonical commit_result/adopt_result outputs instead of encoding then decoding them. Distinguish known multi-run installation from paths that still need collapse detection, and preserve freeing/ownership behavior.
- [x] Test cardinality-equals-span contiguity detection where popcount and endpoints are already needed. Separately test task039's suggested result-metadata variant; do not add per-range cardinality tracking generally unless complete callers show its benefit with overlap/coalescing preserved.
- [x] Evaluate checked M029 and neighboring M025/M028/M030 paths and native SupportSet tells, including no-op, empty, singleton, contiguous and fragmented results. Inspect target-generated bit operations, frames and calls; use existing Support helpers and place any genuinely needed portable bit primitive there.
- [x] Compare complete fragmented and long-run DomEq consumers for int and long long, keeping bounds/external/mixed controls. Identify rather than assume any remaining traversal cost; positive native traversal can be proposed separately if finalization leaves a measured bottleneck.
- [x] Retain the correct candidate and its component contrasts for screen-common-path-combination, including mixed results. Report unresolved cost rather than assigning the whole M029 gap to popcount, notification or static code size.

## Validation

- Reuse Basic/Dom, exact event/delta, replacement, alias/stopping and native support probes, including the independent replacement oracle where XOR is unsuitable.
- Run assertion ASan/UBSan on touched transitions and existing fault tests for changed allocation/free paths; add permanent tests only for a real uncovered semantic case.
- Measure complete tells/consumers with matching headers/libraries and separate instruction and wall-time evidence; no full model qualification.

## Result

Retained trusted subset and canonical word-result finalizers plus cardinality-equals-span detection; rejected general per-range metadata. M029 improved from about 193 to 168 instructions; complete DomEq remains unresolved and touching/overlapping adoption regresses 8–10%. Components retained for task045, without qualification.

Validation:

- Independent verifier passed snapshot W0c3df08c4c68f220; all source and 366 evidence paths unchanged after review.
- 75 registrations × 5 iterations, assertion ASan/UBSan, exact replacement/event/delta/alias/stopping probes, 24 faults and 45 task041 failure/retry cases passed.
- Matched build identities, 1962 samples in reversed sessions, 49 complete symbol bodies and reported mixed performance independently verified.
