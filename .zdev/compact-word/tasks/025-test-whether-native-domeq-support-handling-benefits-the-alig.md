+++
schema_version = 1
id = "compact-word-025"
key = "ablate-aligned-native-domeq"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-024"]
+++
# Test whether native DomEq support handling benefits the aligned candidate

## Outcome

A matched removal experiment establishes whether current native DomEq handling should be retained or replaced by ordinary rank/range support handling under aligned admission.

## Context

Read task016, task017, task018 and task020 reports under misc/compact-inline-word. Native W1/W2 work was compared under the earlier policy; aligned was selected with that machinery already present. Alpha has no DomEq calls. Compare the current aligned candidate with a temporary variant restoring only the pair/E rank-and-range implementation in gecode/int/linear/int-dom.hpp. Keep supported-value narrow_r tell-back, not XOR's older removal-based implementation. Current generic cursors already decode word domains. This compares native traversal, support recording and tell-back together, not W1 and W2 separately.

## Boundaries

- Keep aligned admission, representation, transitions and cloning fixed. One removal contrast only; no new policy, payload overlay, runtime switch or propagator redesign. Leave production unchanged and retain a reproducible patch plus a retention recommendation for the later candidate-selection task.

## Done when

- [x] Build matched current/native, current/generic and pair controls; verify actual support modes and existing semantic, alias, event and assignment oracles in both integer widths.
- [x] Compare complete bounds, external, mixed and genuinely aligned-word DomEq cases; compare Alpha 1/1 and black-hole 0 at 1/1, 8/2 and 32/33 using existing native methods.
- [x] Record iterator/Region payload, complete caller code and complete-call timing without equating smaller state or instruction counts with faster execution.
- [x] Retain all samples and recommend native, generic or unresolved from model and consumer tradeoffs; report every regression and make no adoption claim.

## Validation

- Reuse existing focused DomEq/support/alias tests and assertion-enabled ASan/UBSan for the changed consumer. Use at most two reversed measurement rounds plus one targeted uncertainty repeat, with builds and other benchmarks stopped; no new permanent tests unless a real semantic gap is discovered.

## Result

Measured native versus generic DomEq support handling and retained native handling for the aligned candidate.

Validation:

- Independent verification confirmed fresh matched provenance, all semantic and sanitizer gates, exactly 300 consumer and 120 model rows with required ordering and work identity, byte-reproducible summaries, and a supported retain-native recommendation; frozen snapshot comparison was equal.
