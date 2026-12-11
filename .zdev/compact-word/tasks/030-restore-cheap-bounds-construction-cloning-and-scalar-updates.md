+++
schema_version = 1
id = "compact-word-030"
key = "cheap-bounds-state"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-029"]
+++
# Restore cheap bounds construction, cloning and scalar updates

## Outcome

Bounds-only variables have a short coherent execution path, with any useful state-layout alternative retained for combined evaluation.

## Context

Current lq_full/gq_full test word mode before bounds mode, then reach common normalization guards; _size is maintained separately from dom. Constructors/copies initialize external fields even for bounds. XOR updates endpoints with less bounds-state work. Read the preceding diagnosis, task028 M001/M007/M013/M099/M100, and compact-035 before changing representation. A previous holes/hybrid proposal was rejected; simply moving work into size() is not a repair.

## Boundaries

- Keep word admission and pair capacity policy fixed for this contrast. No new public variable type, backend selector or generic state abstraction.

## Done when

- [x] Implement and measure a direct bounds path for successful lq/gq, preserving the existing no-op/failure guards, assignment and exact scalar deltas for int and long long. Compare an early return in the full helper with only the small caller specialization justified by generated code; do not inline the sparse body everywhere.
- [x] Audit the fields actually needed by bounds creation, copying, queries and mode transitions. Test at most one additional coherent state/initialization alternative if diagnosis predicts material remaining cost. Prove every reader and transition before omitting inactive-field stores; preserve constant-time size/assigned queries, 64-byte layout and defined C++ union access. Any changed cardinality meaning must cover the whole query/tell surface and avoid adding a mode branch to every common accessor.
- [x] Measure creation, copy, endpoint updates and queries both alone and in complete affected consumers, including no-ops, assignments, word and external controls. Retain correct useful variants for the combined task; if a mechanism fails, record the result and remaining cost without claiming a win.

## Validation

- Run existing Int::Basic/Int::Dom and exact event/delta probes, signed limits, mode-transition and clone checks; use assertion/sanitizer checks for altered state. Add only a missing public-semantic regression test.
- Compare code size, executed instructions, actual stores and elapsed time with the assessment candidate, pair and XOR. Reuse the preceding diagnosis controls; do not require a fixed isolated percentage win.

## Result

Retained guarded bounds lq/gq dispatch with exact deltas, improved endpoint work, and documented mixed isolated/model results.

Validation:

- Exact int/long long scalar events, deltas, and one-notification behavior; focused public-semantic regression test
- Int::Basic/Int::Dom, signed limits, mode transitions, clones, layout, and differential checks
- Assertion, ASan, and UBSan checks
- Matched Release codegen, instruction, timing, and complete-search controls
- Independent verifier passed snapshot W26443aaead2de686
