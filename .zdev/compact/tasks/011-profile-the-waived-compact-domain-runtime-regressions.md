+++
schema_version = 1
id = "compact-011"
key = "profile-runtime-regressions"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-008"]
+++
# Profile the waived compact-domain runtime regressions

## Outcome

The named waived sports-league and black-hole regressions are reproduced against the production-shaped compact implementation, their model-level leading causes and restoration sensitivity are ranked from profile evidence, and the task ends with either a bounded verified fix or a concrete evidence-backed recommendation.

## Context

Compact-008 recorded credible regressions above 5% for sports-league at (c_d,a_d)=(1,1), (8,2), and (32,33), and black-hole at (1,1) and (32,33). The user waived those rows so release cleanup could proceed, but asked for a dedicated profiling investigation. Start from the diagnostics-free implementation committed by compact-008 and compare it with the pinned feature/compact-baseline branch under the frozen manifest and credibility rules. Read the result in `006-implement-and-tune-dedicated-iterator-tells.md` for the earlier tell experiments and inspect `gecode/int/var-imp/int.hpp` as the primary source seam. Existing public semantic coverage lives in `test/int/basic.cpp`, `test/int/dom.cpp`, and `test/int/rel.cpp`; `test/int/compact-domain-operations.cpp` is historical temporary evidence and must not be restored to the candidate. Earlier diagnostic counters indicated that minus_v traffic dominates both models, but bounded variants did not remove the black-hole regression; treat that as a hypothesis and negative evidence, not a settled cause.

## Boundaries

- Do not reopen compact-008 or reinterpret its explicit waiver; this task owns the deferred investigation after release cleanup.
- Do not restore feature-specific counters, model runners, or microbenchmarks to the candidate branch. Keep profiles and experimental harnesses disposable or on the dedicated baseline infrastructure.
- Keep permanent changes within compact integer-domain storage, tells, or directly affected consumers. Propose separately reviewed derived work for unrelated propagator redesign, public API changes, or a wider representation change.
- Preserve exact solutions, nodes, and failures for deterministic single-thread comparisons, and do not weaken or retune the frozen inputs or credibility rule after observing results.

## Done when

- [x] The five waived rows are freshly reproduced against matched production-shaped baseline and candidate builds, with revisions, compiler, flags, machine, repetitions, paired direction, variance, solutions, nodes, and failures recorded.
- [x] Profiles for at least one sports-league row and one black-hole row distinguish time spent in iterator tells, scalar tells, cloning/recomputation, allocation, and directly affected consumers closely enough to rank model-level causes; comparative evidence across the other restoration settings either confirms the same cause or explains why it does not generalize.
- [x] The investigation tests the leading bounded hypotheses against both models and records positive and negative results without keeping experimental instrumentation in the candidate tree.
- [x] A narrow supported fix is implemented and passes the affected rows and focused semantic checks, or the task result states why no bounded fix is supported and gives a concrete recommendation. Propose derived work only when the evidence identifies a specific separately scoped change.
- [x] The final candidate diff contains no temporary profiling tools or counters and no unrelated solver changes.

## Validation

- Run matched Release measurements for the five named rows using the compact-001 frozen protocol and pinned baseline.
- Capture sampling or call profiles for representative sports-league and black-hole runs, and cross-check the dominant costs with bounded comparative experiments.
- If source changes, run focused integer Basic, Dom, and Rel tests plus the affected model rows with exact semantic comparison.
- Inspect the final diff for temporary instrumentation, harnesses, unrelated propagator changes, and changes to the frozen measurement protocol.

## Result

Reproduced and profiled all five waived runtime regressions, rejected the bounded scalar lookup experiment, and concluded that no supported compact-local source change or specific derived consumer task is justified.

Validation:

- Matched Apple clang 21 Release builds reproduced all five rows with exact solutions, nodes, failures, nine paired directions, and credible low-variance timing.
- Comparative sports-league and black-hole samples ranked GCC, Extensional, Distinct, Channel, and scalar nq work while showing improved clone/copy and minor allocation/growth cost.
- Disposable nq lookup bypass preserved semantics but showed no supported black-hole gain and a sports-league loss; no experiment was retained.
- Independent verifier passed clean snapshot Wf69640fe3ddc440d with no findings and confirmed no profiling artifact, counter, historical harness, source change, or derived task was justified.
