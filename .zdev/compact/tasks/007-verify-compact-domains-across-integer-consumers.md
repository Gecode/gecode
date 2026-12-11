+++
schema_version = 1
id = "compact-007"
key = "consumer-integration"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "normal"
blocked_by = ["compact-006"]
+++
# Verify compact domains across integer consumers

## Outcome

Tracing, singleton-set interop, sparse branching and replay, support-value mapping, and iterator-heavy propagators preserve behavior and avoid representation-induced hot-path regressions.

## Context

Direct consumers include `gecode/int/trace/`, `gecode/int/branch/view-values.cpp` and related branch selectors, `gecode/int/support-values.hpp`, `gecode/set` singleton integer relations, and propagators that traverse integer ranges. The prototype found branch-choice and support-value probes mostly silent in its lagging models, so audit them without assuming they need changes. The unrelated generic `Gecode::RangeList` remains in use by tracing, cached views, and set support and is outside the storage replacement.

## Boundaries

- Change a consumer or propagator only for a demonstrated correctness issue or measured compact-domain cost.
- Do not replace the generic `Gecode::RangeList`, redesign propagators, or expose private pair storage through a new public API.
- Preserve space-independent branch choices, sparse ordinal mapping, tracing output, set/int relation semantics, and clone/recompute replay.
- Add focused tests only for uncovered public behavior.

## Done when

- [x] Forward and backward public iterators produce the same canonical ranges and values consumed by tracing and set/int integration.
- [x] Sparse value and range branch choices map ordinals to the same values before and after cloning and sequential recomputation, with stable single-thread node, failure, and solution counts.
- [x] A bounded two-thread sparse clone/recompute and work-stealing smoke run returns equivalent solutions and valid search without requiring deterministic node or failure counts.
- [x] Support-value mapping remains correct for sparse domains and does not require copying or exposing the private pair buffer.
- [x] Representative iterator-heavy GCC, element, distinct, arithmetic, and bin-packing paths pass their existing suites; any production changes are justified by a reproduced issue or profile.
- [x] The audit records which consumers required no change and why, rather than adding speculative adapters.

## Validation

- Run integer branch and assignment tests, set/int integration tests, and tracing-focused tests on bounds, sparse, and assigned variables.
- Run single-thread deterministic clone/recompute searches that exercise sparse value and range branching and compare choices, solutions, nodes, and failures with the baseline.
- Run one bounded two-thread sparse search smoke case through the parallel path and compare solution validity rather than node ordering.
- Re-run `sports-league`, `multi-bin-packing`, and `black-hole` profiles after any consumer or propagator change.

## Result

Audited integer-domain consumers without production changes: tracing, singleton-set integration, support mapping, sparse branch choices, clone/recompute replay, and iterator-heavy propagators remain correct through their existing public iterator and independent-map interfaces.

Validation:

- Pinned baseline and candidate sequential probes were byte-identical across four value/range branch modes and restoration settings 1/2, 8/2, and 32/33: each returned 2,520 valid unique solutions with matching hashes, choice fingerprints, node counts, and zero failures.
- Independent two-thread 32/33 searches used two active workers with genuine cross-worker steals and returned equivalent complete 2,520-solution sets; parallel node and choice order were not treated as deterministic.
- The exact 786-case arithmetic, assignment, branch, distinct, element, GCC, bin-packing, and set/int selection passed five iterations in both implementation evidence and independent verification.
- Direct inspection confirmed tracing retains its separate generic RangeList snapshot, branch choices archive space-independent PosMin maps, SingletonView and SupportValues use public iterators, and no consumer adapter or model reprofile was warranted.
- Fresh independent verifier passed work-context snapshot Wdb11f051ad03344e, and the mandatory post-verification comparison returned equal:true.
