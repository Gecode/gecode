+++
schema_version = 1
id = "compact-word-064"
key = "remove-clone-renormalization"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-059"]
+++
# Remove redundant normalization from canonical external clones

## Outcome

A minimal candidate-relative patch removes clone-time normalization that cannot change a stable eagerly normalized external domain, or demonstrates a concrete counterexample to that premise.

## Context

Read the current follow-up brief and reconstruction instructions. In the retained candidate, gecode/int/var-imp/int.cpp's clone constructor (around lines1087–1100 in task052/src-candidate) copies inline payloads or allocates/copies exact-live external pairs, then calls normalize_word(home) on the external copy. Audit every successful stable external installation first: constructors, commit_result, adopt, finish and scalar deletion in int.hpp/int.cpp. Eligible results should already become inline; a clone cannot make an ineligible value set eligible. consistent() alone does not prove this invariant. Temporary writer buffers and failed intermediate states are not stable domains. The checked-in one-word clone is related but not identical; do not accidentally edit the wrong source.

## Boundaries

- Keep exact-live clone allocation, source/destination independence and failure/ownership behavior unchanged. No clone slack, live-window change or blanket memcpy refactor.
- Work on the reconstructed experiment and retain a small reproducible patch, not production adoption. Common parent-only fixes require the existing parent workflow.
- No runtime speedup claim without the later paired comparison.

## Done when

- [x] Document the stable-installation audit and whether any reachable external mode can still satisfy inline eligibility at clone entry.
- [x] If the invariant holds, remove only the redundant work and retain the patch plus an actual generated clone-caller comparison. If it does not, retain the smallest reproducible counterexample and leave the necessary normalization in place; do not waive the invariant.
- [x] Show bounds, one-word, two-word and external clones preserve values/cardinality, retain independent storage and the same actual external capacity/bytes.
- [x] Record source/build inputs and instructions needed by compare-followup-candidate to apply this variant independently.

## Validation

- Reuse existing clone, canonicalization, allocation/fault and assertion/ASan/UBSan probes; add one focused regression only if the audit exposes an uncovered reachable state.
- Exercise a wide external clone, an inline-eligible result after a tell, and source/clone mutation independence; allocation failure must not expose a half-installed domain.
- Inspect the complete clone caller to confirm removed normalization survives optimization as removed work. Do not collect timings in this task.

## Result

Retained the one-call removal of redundant external-clone normalization as an independently replayable candidate-relative patch, with the stable-installation audit and focused evidence; no production adoption or runtime speedup claim.

Validation:

- Independent verifier PASS at Wbbb9e6779b92dcfb; full stable-installation audit and fresh 1297-input reconstruction/patch replay passed.
- Release and assertion/ASan/UBSan/fault checks passed sequentially at verified priority 15: actual private library loading, values/cardinality, independent mutations, exact-live capacity/bytes, seven Basic and nine Clone/PairBuffer registrations, allocation failure and retry.
- Complete clone caller preserves allocation/copy/mode paths and removes normalization plus two argument moves (99 to 96 instructions). Formatting, Ruff, ty, focused clang-tidy and whitespace checks passed. Apple arm64 only; Darwin leak detection disabled; no timing, profiling or benchmark collection.
