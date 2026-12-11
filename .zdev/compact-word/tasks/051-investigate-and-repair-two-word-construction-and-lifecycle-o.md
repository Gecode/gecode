+++
schema_version = 1
id = "compact-word-051"
key = "two-word-construction-lifecycle"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-050"]
+++
# Investigate and repair two-word construction and lifecycle overhead

## Outcome

A bounded construction/lifecycle experiment identifies and tests one concrete overhead mechanism.

## Context

Read .zdev/compact-word/brief.md and misc/compact-inline-word/task048/README.md. Reconstruct the round10 repaired source using its ordered patches and task047 fix; do not apply its baseline-relative patch to production HEAD. Use fresh matching current and pre-task experimental controls. Preserve historical evidence and the existing collector rules. Task045's eight-run construction/status/checksum/destruction is 1.883x current; 21-run mutation wins disagree with complete lifecycle losses. Refresh these costs on the preceding retained candidate. Start with IntVarImp construction/result installation in gecode/int/var-imp/int.cpp and int.hpp and the unchanged task044/task045 construction/lifecycle callers.

## Boundaries

- Keep production unchanged; retain a replayable experimental patch or a justified no-change result. Preserve 64-byte IntVarImp, copied cursor semantics, exact events/deltas, replacement/dependent-input contracts, independent clones and existing allocation policies. No adoption, threshold waiver, B069 retry or broad propagator redesign. Keep admission policy fixed; prepared-array APIs, blanket clone slack and movable windows are outside this task.

## Done when

- [x] Reproduce two/eight/21-run construction and complete lifecycle costs separately from inner mutation, using bounds/one-word/external controls.
- [x] Inspect actual timed callers and allocations, test at most one local construction or finalization repair, and retain all resulting current/pair/XOR decisions with exact measured boundaries.
- [x] Validate affected tells, aliases, events/deltas, transitions and independent clones plus the complete DomEq/queens controls; retain a replayable correct candidate or a supported no-change result.

## Validation

- Reuse existing focused correctness probes and affected Int::Basic/Int::Dom tests; add coverage only for a specific missing semantic case. Use assertions/ASan/UBSan for representation changes and existing faults for allocation changes.
- Freeze sources, matching builds and loaded libraries. Use established collectors, separate sessions and unchanged decision rules; retain all nonpasses and inspect complete callers/executed work before attributing costs.

## Result

Completed the bounded constructor-mask investigation; retained the exact task050 candidate unchanged because no stable runtime cause or benefit justifies added constructor logic.

Validation:

- Reproduced all 54 construction/inner/lifecycle comparisons and all 57 complete consumer comparisons; all 111 decisions remain INCONCLUSIVE in 212 separate sessions, with no unfinished rows or performance qualification.
- Independent whole-task verifier PASS: ordered reconstruction matches 1297 files, all 451 focused validation invocations and 12 complete queens checks pass; source/build/library bindings, caller dumps, saved analysis and preservation checks pass.
- Independent verifier reported no findings or validation writes; coordinator comparisons of Wfa3ad7b628e20c01 were equal after review and immediately before completion. Production and historical evidence remain unchanged.
