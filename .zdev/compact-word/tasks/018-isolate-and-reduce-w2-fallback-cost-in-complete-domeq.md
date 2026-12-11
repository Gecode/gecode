+++
schema_version = 1
id = "compact-word-018"
key = "isolate-domeq-fallback-cost"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Isolate and reduce W2 fallback cost in complete DomEq

## Outcome

Determine whether one bounded fallback dispatch/state change improves complete bounds and external DomEq cost while preserving the native word path; retain a supported candidate or a reproducible negative result.

## Context

Read the brief's final task017 synthesis and misc/compact-inline-word/task013/README.md and task017/README.md. Task017 bounds/int costs about 7.3 us per status versus 4.9 us for pairs; external/int costs about 2.1 us versus 1.15 us. These comparisons establish a symptom, not its cause. In gecode/int/linear/int-dom.hpp, SupportSet carries both rank and physical-mask state, support recording dispatches on mode, positive rank updates test word mode, and fallback iterator code still includes word decoding. Begin with SupportSet, PosSupportIter, NegSupportIter and complete DomEq generated bodies. The retained source uses aligned eager admission.

## Boundaries

- Keep admission, the word algorithm and physical support semantics fixed. No broad propagator redesign, public API, backend switch or new benchmark framework.
- Test one stated fallback mechanism using a small candidate. If it cannot improve complete cost without correctness or word-control regressions, stop and report the result; do not pursue unrelated optimizations.

## Done when

- [x] Pin the current aligned baseline and pair control; identify the targeted fallback work in complete generated callers and record iterator sizes, Region storage and frame/code sizes before and after.
- [x] Compare bounds and external DomEq for int and long long, plus actual aligned-eligible word and mixed controls. Observe modes rather than treating the historical zero-crossing fragmented fixture as a word control.
- [x] Preserve assignments, supported domains, events/deltas, traversal and tell contracts. Record a retain/reject/inconclusive decision with complete-call time and explanatory work evidence; a helper-only win is insufficient.
- [x] Preserve reproducible source and focused evidence in the existing experiment directory, with a concise synthesis for the brief. A retained production change meets the brief's correctness gates and the unchanged word controls; a negative experiment leaves the baseline implementation intact.

## Validation

- Reuse task013 support/tell and complete-event oracles and task017 focused domain/linear checks. Add no permanent tests unless a missing semantic case is discovered. Run assertion/sanitizer checks for state/lifetime changes and existing fault checks only if allocation/ownership changes.
- Use the existing complete-consumer runner, matched builds and two reversed-order rounds, sequentially with no competing jobs. Report all samples and uncertainty; allow at most one targeted longer repeat. Do not run a full model campaign.

## Result

Rejected the bounded SupportSet payload-overlay experiment; preserved reconstructible evidence and restored production source to the aligned baseline.

Validation:

- Independent verifier confirmed exact brief synthesis, baseline restoration, candidate lifetime correctness, reconstruction, modes, generated-code claims, and raw timing arithmetic.
- Baseline, candidate, pair, sanitizer, and diagnostic checks passed; 300 timing rows reproduce the measured candidate regressions.
