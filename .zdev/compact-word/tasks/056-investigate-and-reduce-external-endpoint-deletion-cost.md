+++
schema_version = 1
id = "compact-word-056"
key = "external-endpoint-cost"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-052", "compact-word-053"]
+++
# Investigate and reduce external endpoint deletion cost

## Outcome

The external isolated endpoint regression has a checked explanation and one evaluated local repair or a supported no-change result.

## Context

Task052 C-fixed-external-isolated_endpoint/current fails at 1.150714x. Read task052/README.md and task051/README.md for the distinct isolated and complete lifecycle boundaries. The fixture in misc/compact-inline-word/drivers/qualified-fixed-work.cpp deletes the minimum with IntView::nq(s,0), advancing the first range's minimum without deleting a range. Start at nq dispatch, nq_external and nq_sparse in the reconstructed candidate's gecode/int/var-imp/int.cpp/int.hpp, including normalization and notification. The external fixture has 64 ranges across 16384 values; scanning, suffix movement and allocation must be established from executed work, not assumed from constructor or clone ratios.

## Boundaries

- Keep production and pair-only control sources unchanged. Preserve exact events/deltas, dependent-input visibility, eager normalization, independent clones and the established growth/contraction and clone policies.
- Preserve the isolated mutation/event boundary and separate complete lifecycle costs. No blanket clone slack, movable window, broad propagator rewrite or new allocation framework.
- Test at most one local word-candidate endpoint/finalization repair. A common pair-only fix belongs in the parent area; report that placement instead of changing the parent within this task.

## Done when

- [x] Trace the actual timed endpoint calls and emitted code; distinguish scanning, suffix movement, normalization, notifications and allocation costs using separate diagnostics.
- [x] Freeze the finite isolated and lifecycle endpoint comparisons for external/bounds/word shapes against unchanged task052 baseline/current/pair/XOR, then collect once only when admitted.
- [x] Evaluate at most one justified local repair; verify affected endpoint events/deltas, boundary and no-op behavior, storage transitions, allocation failure/retry and independent cloning using existing checks.
- [x] Retain a replayable experimental patch or a supported no-change/parent-follow-up result, with separate runtime, instruction and allocation conclusions. Update the brief.

## Validation

- Reuse existing Int::Basic/Int::Dom tests and focused semantic probes. Add a permanent test only for a concrete missing semantic case; use assertions/ASan/UBSan for representation changes and existing faults for allocation or ownership changes.
- Freeze source, compiler options, matching headers/libraries, loaded executables and measured boundaries. Keep time, instructions, allocations and complete consumer/search costs separate; retain every adverse or inconclusive result.

## Result

Supported no-change. Exact64 endpoint deletion preserves capacity/pointer and exact delta; wide one-range normalization passes. Zero scoped pair-buffer requests; runtime cause unresolved; 24 cells uncollected.

Validation:

- Independent whole-task verifier PASS at W2a84a75437eaf0ac; exact snapshot equality before completion.
- Both untimed Release and assertion/ASan/UBSan bindings, reused fault/semantic identity, complete route controls, checker, 24-cell manifest, preservation, graph and diff passed.
