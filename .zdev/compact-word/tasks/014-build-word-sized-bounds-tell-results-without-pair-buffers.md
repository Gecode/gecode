+++
schema_version = 1
id = "compact-word-014"
key = "bounds-direct-word-tells"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Build word-sized bounds tell results without pair buffers

## Outcome

Bounds-origin narrow_r, inter_r and minus_r build eligible one-word results locally and commit without temporary pair allocation, including dependent iterator input.

## Context

Read the compact-word brief and task-009 evidence for the combined candidate objective. In gecode/int/var-imp/int.hpp, narrow_ranges_nonword(false) allocates even for a small fragmented result before finish_direct immediately converts it to a word; dependent narrowing spills beyond two ranges, bounds intersection spills beyond sixteen, and bounds subtraction calls ensure_capacity(2) before discovering a word result. Start with narrow_ranges/inter_ranges/minus_ranges and commit_word/replace_word_ranges in int.cpp and int.hpp. Existing semantics and advisor checks are in test/int/basic.cpp (IteratorTellDelta and IteratorTellOrdering); allocation checks use misc/compact-inline-word/drivers/fault-overlay.patch. A local mask for an initially word-sized bounds domain can eliminate these round trips. This is one contribution to the coherent candidate; local performance observations inform the combined evaluation.

## Boundaries

- Preserve narrow_r replacement semantics, including replacements outside the original bounds or word window; do not turn it into intersection. Preserve narrow_v intersection, canonical iteration, exact events/deltas, and owner visibility through dependent iterator consumption, including its final increment.
- Use the current arbitrary-base word admission behavior unchanged. The later admission task compares both policies on the coherent result; it supplies no prerequisite for this task. Do not change nq_sparse admission here.
- Keep the large-span bounds and external-pair paths available; do not expand this into a new buffering framework. Do not impose new iterator exhaustion or irrelevant-suffix behavior. Keep the 64-byte variable, Space ownership, clone independence, and established external capacity policy.

## Done when

- [x] For bounds of span at most 64, eligible fragmented results of narrow_r, inter_r and minus_r commit without allocating a pair buffer for both independent and dependent input, including more than sixteen runs; contiguous and singleton outcomes remain bounds and empty outcomes fail correctly.
- [x] Replacement escape from the local mask preserves every consumed prefix and the still-unconsumed escaping range without restarting or copying a single-pass iterator; same-cardinality changed replacements still produce the correct change notification.
- [x] Focused existing tell tests and fault probes distinguish the eliminated allocations from external fallback allocations, and preserve values, cardinality, events, advisor deltas and dependent owner visibility.

## Validation

- Extend only the existing iterator-tell coverage with the missing bounds-origin many-run cases and replacement escape cases; reuse existing delta/ordering helpers. Exercise widths 1 and 64 and supported integer endpoints without invalid shifts.
- Extend the existing fault-overlay allocation checks for independent/dependent narrow, intersection and subtraction, arming the pair-buffer fail point after setup; verify eligible tells do not reach it and external fallback remains correct. Run Int::Basic/Int::Dom and the focused fault checks with matching headers/libraries and assertions or sanitizers. Do not duplicate the later combined performance campaign.

## Result

Built word-sized bounds tell results directly in local masks, eliminating eligible temporary pair-buffer allocation while preserving iterator and replacement semantics.

Validation:

- Independent Sol-low verification passed at snapshot W726e46926bb83b9b.
- Assertion builds passed 17 Int::Basic/Int::Dom tests across five iterations and all 24 fault tests.
- Focused coverage passed 480 bounds-tell combinations, iterator stop/escape checks, six allocation-bypass probes, replacement failure/retry, clone independence, and 64-byte layout.
