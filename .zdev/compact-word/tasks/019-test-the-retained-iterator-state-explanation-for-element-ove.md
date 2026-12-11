+++
schema_version = 1
id = "compact-word-019"
key = "investigate-element-iterator-state"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Test the retained-iterator-state explanation for Element overhead

## Outcome

Establish whether iterator state escaping to memory explains the external Element value-only regression, and identify a supported narrow fix or reject that hypothesis.

## Context

Read misc/compact-inline-word/task010/README.md, especially Generated code, Residual pruning contrast and Retention and remaining question, and task017/README.md. Task017 external value-only Element remains 23.2–23.4% slower than pairs. Dependency specialization reduced code size; force-inlining narrowing and prune_val did not repair elapsed time. The path is gecode/int/element/int.hpp propagate/prune_val through ToRanges<IterIdxUnmark>, narrow_r(false), gecode/int/var-imp/int.hpp narrow_ranges_nonword<false>, and int.cpp finish_direct. Earlier emitted loops retain iterator/support-list fields in memory. Inspect the current compiler output rather than applying historical patches blindly.

## Boundaries

- This is diagnosis with one temporary local-state prototype, not production integration. Preserve support-list updates, iterator consumption, replacement semantics and owner visibility. No support-list redesign or admission change.
- Do not repeat the rejected forceinline-only experiments. Keep instrumentation/prototypes out of production and preserve earlier evidence.

## Done when

- [x] Reproduce the external value-only symptom on pinned current child and pair builds with the existing scalar relation oracle, and verify that the relevant domains remain external before and after propagation.
- [x] Use optimization remarks and complete caller/callee code to locate the state traffic and its cause. Evaluate one local-state contrast; require reduced emitted loop loads/stores before attributing a timing change to register retention.
- [x] Compare complete status calls with bounds, actual-word and external index/value/both controls. Explain remaining costs or state which attribution remains uncertain, without equating static stack references with executed spills.
- [x] Retain a reproducible diagnostic report and prototype patch when useful; specify a narrow implementation follow-up only if supported, otherwise reject the mechanism or name the smallest unresolved question. Leave production source unchanged.

## Validation

- Use task010/task017 Element scalar-oracle and existing Int::Basic, Int::Dom and Int::Element tests for the prototype; use the independent replacement oracle where pinned XOR is unsupported. Add no permanent tests unless a missing semantic case is found.
- Reuse the existing sequential, reversed-order complete-consumer measurement method with all samples and matching builds. Permit one targeted repeat for uncertainty, then stop. No broad model campaign is required.

## Result

Rejected the bounded Element local-state iterator prototype; preserved reproducible evidence and left production/permanent tests at baseline.

Validation:

- Independent verifier confirmed source restoration, iterator/support semantics, codegen load reduction, exact raw sample ordering/work, and the measured complete-call regressions.
- Baseline, candidate, and pair passed 132 focused tests, scalar/replacement oracles, and 29,184 iterator boundary comparisons.
