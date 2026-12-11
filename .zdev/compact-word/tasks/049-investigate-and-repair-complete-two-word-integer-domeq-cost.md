+++
schema_version = 1
id = "compact-word-049"
key = "two-word-int-consumer"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-048"]
+++
# Investigate and repair complete two-word integer DomEq cost

## Outcome

A bounded two-word integer consumer experiment produces a validated repair or a supported no-change decision.

## Context

Read .zdev/compact-word/brief.md and misc/compact-inline-word/task048/README.md. Reconstruct the round10 repaired source using its ordered patches and task047 fix; do not apply its baseline-relative patch to production HEAD. Use fresh matching current and pre-task experimental controls. Preserve historical evidence and the existing collector rules. D-two-int/current still fails at 1.438225083956704; round10 deliberately restores the primary int support iterators to baseline. Start with gecode/int/linear/int-dom.hpp and the existing complete 16-case DomEq panel. Do not copy long-long quotient arithmetic into int without proving its overflow/rank contracts.

## Boundaries

- Keep production unchanged; retain a replayable experimental patch or a justified no-change result. Preserve 64-byte IntVarImp, copied cursor semantics, exact events/deltas, replacement/dependent-input contracts, independent clones and existing allocation policies. No adoption, threshold waiver, B069 retry or broad propagator redesign.

## Done when

- [x] Reproduce and attribute the complete D-two-int cost; compare at most one mechanism-led repair with pre-task experimental and current controls.
- [x] Report all 16 DomEq cases, wide forward/backward traversal and queens 1/1, 8/2 and 32/33. Preserve the task048 long-long gain and distinguish local improvement from every unresolved control comparison.
- [x] Retain a correct replayable candidate with explicit regressions, or restore the experimental baseline with a supported no-change explanation and smallest next discriminating question.
- [x] Coordination adds the allocated combined-screen task ID from this bundle to task035 dependencies before any qualification collection; qualification still requires READY and exact candidate/host authorization.

## Validation

- Reuse existing focused correctness probes and affected Int::Basic/Int::Dom tests; add coverage only for a specific missing semantic case. Use assertions/ASan/UBSan for representation changes and existing faults for allocation changes.
- Freeze sources, matching builds and loaded libraries. Use established collectors, separate sessions and unchanged decision rules; retain all nonpasses and inspect complete callers/executed work before attributing costs.

## Result

Retained one replayable experimental integer negative-support repair with lower instruction work; all 42 matched timings remain inconclusive and production is unchanged. Added task052 as a qualification dependency.

Validation:

- Independent whole-task verifier PASS at W7ad7c7b64e81b4c5; coordinator comparison equal=true.
- All 306 required correctness and semantic commands passed, including Release/assertions/ASan/UBSan; ordered 1297-file replay and frozen build/library identities verified.
- Independently recomputed 42-row/105-session panel and two-row/three-session reproduction audits; unchanged gates, explicit nonpasses and no pooling.
