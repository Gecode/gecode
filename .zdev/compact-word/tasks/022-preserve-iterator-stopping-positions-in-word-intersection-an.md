+++
schema_version = 1
id = "compact-word-022"
key = "preserve-word-input-stop"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Preserve iterator stopping positions in word intersection and subtraction

## Outcome

Word intersection and subtraction preserve established input consumption as well as domains, events and dependent-owner visibility.

## Context

The full-feature review found that inter_ranges and minus_ranges in gecode/int/var-imp/int.hpp exhaust word inputs while pair/XOR adapters can stop earlier. For dependent intersection of {0,2,4} with a shared-cursor input [0,4],[100,110], the established Inter adapter stops on [0,4], but the word loop exhausts both ranges. Read gecode/iter/ranges-inter.hpp and ranges-diff.hpp and the stopping checks in test/int/basic.cpp, which currently use bounds storage. This is distinct from parent compact-049.

## Boundaries

- Keep aligned admission, allocation-free genuine word narrowing and the public API unchanged. Do not repair compact-049 in the child or require narrow_r replacement inputs to obey intersection semantics.

## Done when

- [x] Reproduce the word-mode consumption mismatch with a shared-cursor input and establish expected stopping positions from the pair/XOR algorithms before editing.
- [x] Repair word inter_r and minus_r for dependent and independent inputs; preserve short-circuit behavior, unchanged-owner visibility during consumption, domains, events and exact applicable deltas.
- [x] Add focused permanent cases for covering ranges, endpoint ties and irrelevant prefixes/suffixes in actual word mode, with bounds/external controls; keep unrelated test matrices unchanged.

## Validation

- Run existing Int::Basic and Int::Dom, focused consumption/advisor cases, supported differential checks and the independent replacement oracle. Run assertion-enabled ASan/UBSan on affected word paths; no timing campaign or new fault campaign unless allocation behavior changes.

## Result

Preserved established iterator stopping positions in word intersection and subtraction while retaining domains, events, deltas, and owner visibility.

Validation:

- Independent verification passed Int::Basic/Int::Dom, focused cursor and advisor probes, supported differential, replacement oracle, and assertion-enabled ASan/UBSan; frozen snapshot comparison was equal.
