+++
schema_version = 1
id = "compact-word-050"
key = "inline-copied-traversal"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-049"]
+++
# Investigate and repair copied two-word inline traversal

## Outcome

Copied inline traversal has a measured local repair or a bounded explanation of the remaining cost.

## Context

Read .zdev/compact-word/brief.md and misc/compact-inline-word/task048/README.md. Reconstruct the round10 repaired source using its ordered patches and task047 fix; do not apply its baseline-relative patch to production HEAD. Use fresh matching current and pre-task experimental controls. Preserve historical evidence and the existing collector rules. Task045 reports eight/21-run copied traversal failures near 22.5/33.4x pair forward and 16.9/24.8x backward. These historical ratios are not measurements of round10. Rebase the experiment on the preceding task's retained candidate, or unchanged round10 if it retains no change. Start with general forward/backward cursor code in gecode/int/var-imp/int.hpp and task044/task045 copied traversal fixtures.

## Boundaries

- Keep production unchanged; retain a replayable experimental patch or a justified no-change result. Preserve 64-byte IntVarImp, copied cursor semantics, exact events/deltas, replacement/dependent-input contracts, independent clones and existing allocation policies. No adoption, threshold waiver, B069 retry or broad propagator redesign.

## Done when

- [x] Measure copied forward/backward traversal for two-, eight- and 21-run inline shapes with one-word, bounds and wide-external controls; establish copied snapshot/runs-across-63/64 behavior before timing.
- [x] Inspect complete callers and executed work, test at most one targeted cursor repair, and report candidate/pre-task/current/pair comparisons without replacing an older nonpass.
- [x] Validate the complete DomEq panel and three queens controls for the resulting candidate; retain a replayable correct variant or a justified no-change result.

## Validation

- Reuse existing focused correctness probes and affected Int::Basic/Int::Dom tests; add coverage only for a specific missing semantic case. Use assertions/ASan/UBSan for representation changes and existing faults for allocation changes.
- Freeze sources, matching builds and loaded libraries. Use established collectors, separate sessions and unchanged decision rules; retain all nonpasses and inspect complete callers/executed work before attributing costs.

## Result

Retained one replayable selective-half copied-cursor decoder repair and complete bounded cost evidence; production unchanged and runtime benefit/non-regression unresolved.

Validation:

- Independent whole-task PASS at W43174d7c0ed3d114; post-review and fresh pre-completion comparisons equal.
- All four variants passed Release and assertion/ASan/UBSan probes, five-iteration affected suites, 13 consumers, cursor/boundary/event/dependency/clone/arithmetic checks and queens semantics.
- Ordered replay matched 1297 files; 24 reproduction plus 93 candidate decisions audited across 205 separate sessions, all INCONCLUSIVE; frozen identities, 11573 historical files and full artifact inventory verified.
