+++
schema_version = 1
id = "compact-word-066"
key = "guard-endpoint-normalization"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-059"]
+++
# Guard impossible inline normalization after wide endpoint deletion

## Outcome

A minimal external-deletion variant avoids an unnecessary normalization call for provably ineligible wide results while preserving bounds collapse and exact deltas.

## Context

Read task056's README, the current brief and candidate int.cpp around296,1011 and1074. After an ME_INT_BND external deletion, the caller invokes normalize_word, whose early checks reject wide spans; testing aligned128 eligibility at the caller may avoid this call. One-word eligibility implies two-word eligibility in this candidate. This is not a proven explanation of the historical ~1.1507 endpoint ratio: the callee already has a cheap frameless reject, and whole-caller frame/code layout can dominate. task056's exact fixture has64 ranges [256k,256k+127], k=0..63, cardinality8192; deleting0 leaves min1,size8191,64 ranges and capacity64, with no search, memmove, allocation or contraction.

## Boundaries

- Do not skip the separate one-range-to-bounds collapse, which remains required even when aligned128 eligibility is false.
- Do not include construction or cloning in the isolated mutation boundary, change deletion search/compaction, or alter capacity policy.
- Preserve event/delta and failure semantics; retain the patch separately for measured comparison rather than asserting a win.

## Done when

- [x] Implement the cheapest justified caller guard or retain a concrete emitted-code reason why the proposed guard cannot improve the call path without additional cost.
- [x] Demonstrate the exact64-range fixture keeps the buffer/capacity, yields ME_INT_BND with the exact removed-endpoint delta, and a repeated deletion is a no-op.
- [x] Demonstrate {[0,0],[256,511]} deleting0 still becomes wide bounds; also cover results that actually normalize to one-word and two-word mode.
- [x] Inspect the full sparse/deletion caller and callee before/after, including register/frame effects, so a moved check is not mistaken for eliminated work.
- [x] Retain commands/patch and distinct untimed allocation/event proof for comparison.

## Validation

- Reuse task056's release and assertion/ASan/UBSan fixtures with active call-scoped allocation counters; do not infer zero allocation from inactive counters.
- Run endpoint, no-op, singleton/failed result and source/clone independence checks appropriate to the changed path.
- No permanent new test unless a concrete missing collapse/delta case is found; no timing collection.

## Result

Retained the independent aligned-128 caller guard for external endpoint normalization, preserving separate bounds collapse, inline admission, storage policy and exact notifications, with replayable fixture source and full caller evidence.

Validation:

- Independent verifier PASS at W2c89d98f3e209a7f. Fresh 1297-file reconstruction and isolated endpoint patch replay pass; no sibling patch is stacked.
- Baseline/guarded Release and assertion/ASan/UBSan checks pass: exact64 pointer/capacity/suffix, events/deltas/no-ops, independent clones, wide bounds collapse, signed one/two-word admission, both scalar overloads, singleton failure and absent values. Active fault instrumentation confirms 50 zero-request scopes and two one-request failing/retry positive controls.
- Deletion 876/882 and two-word 1678/1683 cases and two Basic registrations pass; actual private libraries and unchanged cache inputs verified. Full assembly shows 11 changed slots, unchanged 0x90 frame/callees and a bypassed call/reload on wide results. Format/analyzer/lint/type and explicit whitespace checks pass. Work serial at priority 15, no timings; runtime benefit, Darwin leaks and other platforms remain unvalidated.
