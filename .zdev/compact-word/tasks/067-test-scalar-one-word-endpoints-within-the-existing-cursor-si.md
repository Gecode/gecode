+++
schema_version = 1
id = "compact-word-067"
key = "experiment-one-word-cursor"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-059"]
+++
# Test scalar one-word endpoints within the existing cursor size

## Outcome

One bounded cursor-layout experiment establishes whether scalar one-word endpoints can eliminate real packing work while preserving two-word and external traversal.

## Context

Read task054/README.md, task050's traversal drivers and patch, task046's pair-first advancement repair, and the current brief. For {0,2,4,63}, the actual copied helpers already eliminate the copy, initialization stores and repeated mode dispatch. They still pack/extract endpoints (ORR/LSR on arm64) and decode runs; current's one-word path does not pack endpoints. Do not optimize an imaginary copy cost. The candidate general range cursor is24 bytes and supports bounds, copied inline snapshots and borrowed external pairs. Start in candidate gecode/int/var-imp/int.hpp range iterator layout/init/advance rather than specializing a benchmark wrapper.

## Boundaries

- Keep the24-byte general cursor and64-byte owner, stable mode/copy behavior and task046 external vectorization. No heap allocation, self-pointers, extra per-owner fields or generic iterator hierarchy.
- One small scalar-endpoint/layout variant, plus at most one focused correction; no exhaustive layout search. If it cannot fit safely, retain a concise supported negative result.
- Do not broaden to value-iterator/propagator rewrites or change fixture inputs to favor the new layout.

## Done when

- [x] Retain a candidate-relative patch or a concrete layout/generated-code obstacle; source-level cosmetic deletions do not count as removed executed work.
- [x] Inspect complete copied forward/backward callers and actual consumers; report whether ORR/LSR packing, decode work, stack use, mode branches and external pair vectorization change.
- [x] Show identical canonical ranges and sums in bounds, one-word, two-word and external modes, including full-word runs, empty/exhausted iterators, signed bases and runs crossing bit63/64.
- [x] Prove default construction, copy construction, assignment/self-assignment, reinitialization and copied-inline snapshot independence after owner mutation remain valid.
- [x] Retain the variant with untimed evidence for compare-followup-candidate, even when code-generation benefit is mixed; no timing conclusion yet.

## Validation

- Reuse task044 operations and task050/task054 traversal/copy probes, including2/8/21-run,128-run and {0,2,4,63} cases (checksum138).
- Run assertion/ASan/UBSan against the changed layout and existing dependent-input/event cases.
- No permanent new tests unless these probes miss a changed semantic contract; validate complete consumers as well as helper assembly.

## Result

Retained one task052-relative scalar one-word endpoint variant and complete replay/codegen evidence. Endpoint packing disappears, but padding maintenance remains and complete int DomEq grows; no correction pass, adoption or performance conclusion.

Validation:

- Independent verifier PASS on W63700f58ea7ac651; final canonical snapshot comparison equal. All 56 untimed semantic executions passed at verified nice 15, with all 28 before/after outputs identical; assertions/ASan/UBSan clean.
- Independent 1297-file reconstruction/replay, 24-byte cursor/64-byte owner, union lifetimes, signed/all-mode transitions, snapshots, dependent inputs/events, complete local DomEq, fresh trace producer and cached-library ABI boundaries verified.
- Complete current-binary disassembly checked; external vectorization retained and larger int DomEq frame/spills disclosed. Ruff, ty and formatting pass; same two baseline clang-tidy warnings retained. No timing/profiling/model campaigns. Unified-patch context whitespace retained verbatim.
