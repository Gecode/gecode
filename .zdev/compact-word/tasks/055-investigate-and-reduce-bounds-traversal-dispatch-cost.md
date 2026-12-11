+++
schema_version = 1
id = "compact-word-055"
key = "bounds-cursor-traversal"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-052", "compact-word-053"]
+++
# Investigate and reduce bounds traversal dispatch cost

## Outcome

The bounds-only copied traversal regression has a checked mechanism and one evaluated local repair or a supported no-change result.

## Context

Task052 C-bounds-forward/XOR fails at 1.262002x. Read its README and task050/traversal.cpp; the fixture is the allocation-free interval [0,63]. Compare the task052 reconstructed candidate with its current, pair and XOR pins. Start at forward/backward cursor initialization, copying, exhaustion and accessors, then complete bounds DomEq callers. Keep this investigation distinct from word decoding; the final screen combines any overlapping cursor repairs.

## Boundaries

- Keep production unchanged and preserve allocation-free bounds, exact events/deltas, cursor ownership, owner/cursor layout contracts and all word/external semantics.
- Use the existing traversal-only and complete DomEq timing boundaries. No blanket representation redesign, public switch or admission-policy change.
- Test at most one caller-supported local bounds dispatch repair. Use new finite sessions only when measurement is admitted; retain every nonpass.

## Done when

- [x] Inspect actual copied bounds forward/backward callers and generated code against the controls; attribute any excess work or leave its cause explicitly unresolved.
- [x] Freeze and execute once, when admitted, bounds forward/backward comparisons against unchanged task052 baseline/current/pair/XOR and existing word/two-word/external controls affected by the proposed change.
- [x] Evaluate at most one local repair, verify copied/exhausted cursor behavior and complete bounds DomEq for int and long long, and retain a replayable patch or a supported no-change result.
- [x] Record interaction or patch overlap with the one-word task for combination, without treating separate component timings as evidence for the combined source. Update the brief.

## Validation

- Reuse existing Int::Basic/Int::Dom tests and focused semantic probes. Add a permanent test only for a concrete missing semantic case; use assertions/ASan/UBSan for representation changes and existing faults for allocation or ownership changes.
- Freeze source, compiler options, matching headers/libraries, loaded executables and measured boundaries. Keep time, instructions, allocations and complete consumer/search costs separate; retain every adverse or inconclusive result.

## Result

Supported no-change: bounds copied traversal bypasses word decoding and copy stores; complete DomEq costs are distinct. Runtime cause unresolved; all 112 cells uncollected.

Validation:

- Independent whole-task verifier PASS at W5538a2b1352d7fe8; exact checkout equality before completion.
- Matched 22 reused semantic executions, source/library identities, caller routes, exact brief append, 112-cell manifest, preservation, zdev check and diff check passed.
