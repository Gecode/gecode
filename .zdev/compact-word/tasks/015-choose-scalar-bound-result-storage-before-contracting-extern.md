+++
schema_version = 1
id = "compact-word-015"
key = "word-before-pair-contraction"
area = "compact-word"
status = "done"
complexity = "standard"
afk = true
priority = "normal"
blocked_by = []
+++
# Choose scalar bound result storage before contracting external pairs

## Outcome

External lq/gq updates that finish as bounds or inline words avoid allocating and copying a replacement pair buffer solely to release it immediately.

## Context

In gecode/int/var-imp/int.cpp, lq_full and gq_full can call contract_capacity in the two-survivor or general reduction branches before their common normalize_word call. A below-quarter surviving prefix or suffix that fits a word therefore allocates/copies contracted pairs and immediately frees them. finish_direct already chooses single-pair/word normalization before external contraction and is a useful local precedent. Read ScalarBounds and DeltaObserver in test/int/basic.cpp and the existing fault-overlay allocation probes. Preserve the brief's established external growth/contraction policy and clone-primary compaction.

## Boundaries

- Scope is scalar external lq_full/gq_full finalization and its focused checks. Use current arbitrary-base eligibility and base behavior unchanged. The later admission task owns policy comparison and the nq_sparse omission; do not wait for it or introduce another rule.
- Retain 1.5 growth and strictly-below-25-percent contraction for results that remain external, including allocation-failure tolerance. Preserve exact bound deltas, cardinality, canonical iteration, clone independence and the 64-byte variable.
- No general capacity redesign or broad measurement campaign. Allocation removal is independently demonstrable; isolated timing regressions are diagnostic inputs to the combined result, not an automatic cancellation rule.

## Done when

- [x] Both upper- and lower-bound updates select their final bounds/word/external representation before any optional pair contraction; eligible word results release their old buffer without a contraction allocation, including two-survivor and general-survivor paths.
- [x] Results remaining external still contract only under the established threshold and retain correct behavior when that optional allocation fails; unchanged range-count endpoint trims preserve their existing storage behavior except where the current admission policy admits the final word.
- [x] Existing semantic and advisor checks pass for reflected upper/lower cases, and focused allocation evidence distinguishes no contraction attempt for word results from a permitted attempt for external results.

## Validation

- Add only missing ScalarBounds cases that begin with a large external domain/capacity and finish below the contraction threshold as a two-run or multi-run word, reflecting upper and lower bounds; reuse the existing range, cardinality and exact-delta checks.
- Extend the current fault/allocation probe to observe whether the fail point was reached, since contract_capacity swallows MemoryExhausted and absence of a thrown exception alone is insufficient. Include a still-external below-quarter control and a threshold control, then run the focused scalar/Int::Basic checks and existing fault checks with assertions or sanitizers.

## Result

Selected bounds or inline-word storage before optional contraction in scalar external bound updates, avoiding discarded pair-buffer allocations.

Validation:

- Independent Sol-low verification passed at snapshot We0b8f8865bea4bbe.
- Assertion builds passed 17 Int::Basic/Int::Dom tests across five iterations and all 24 fault tests.
- Forty allocation-probe combinations verified word avoidance, external contraction success/failure, threshold behavior, exact deltas, endpoint trims, clone independence, and 64-byte layout.
