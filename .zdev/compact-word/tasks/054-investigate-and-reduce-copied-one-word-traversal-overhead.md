+++
schema_version = 1
id = "compact-word-054"
key = "copied-one-word-traversal"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-052", "compact-word-053"]
+++
# Investigate and reduce copied one-word traversal overhead

## Outcome

One bounded experiment explains copied one-word traversal cost and retains a correct replayable local repair or a supported no-change result.

## Context

Read the area brief and task052/README.md for the coherent experimental baseline and controls. C-word-forward/current is 1.379738x and C-word-backward/pair is 3.417630x, with stable failure decisions. Start at task050/traversal.cpp's copied_forward/copied_backward over {0,2,4,63}, then the reconstructed candidate's IntVarImpFwd/IntVarImpBwd initialization, copying and one-word decoding. Production HEAD differs from the combined experimental candidate; reconstruct the ordered task052 inputs before inspection. Consume the measurement task's actual result.

## Boundaries

- Keep production unchanged. Work on disposable candidate sources and retain an ordered replayable patch; preserve the 64-byte owner, existing candidate cursor sizes, snapshot ownership, ordered ranges, signed/rank/residual arithmetic and allocation-free inline storage.
- Keep Space construction, stabilization, checking and destruction outside traversal timing. No admission-policy change, public API, cursor hierarchy or new allocator.
- Test at most one local repair based on inspected callers. New finite sessions are permitted only when the measurement prerequisite admits them; no old row retries or acceptance waiver.

## Done when

- [x] Inspect complete forward/backward copied callers and generated code; distinguish snapshot initialization/copy work from run decoding and relate each claimed cost to executed instructions.
- [x] Freeze a finite comparison manifest before collection: copied one-word forward/backward against the unchanged task052 baseline, current, pair and XOR, plus existing bounds, two-word and external traversal controls needed to detect a changed dispatch cost. Execute it once only if timing is admitted.
- [x] Test at most one local initialization/copy/decoder repair, validate semantics, and retain a replayable candidate or explain why no repair is justified. Report uncertain timing honestly.
- [x] Check copied snapshots after owner mutation, exhaustion, assignment/mode transitions, signed blocks, integer limits and bit boundaries with existing probes. Check affected complete DomEq consumers for both int and long long.
- [x] Update the brief with the actual result, patch ordering if retained, unresolved mechanisms and the next discriminating question.

## Validation

- Reuse existing Int::Basic/Int::Dom tests and focused semantic probes. Add a permanent test only for a concrete missing semantic case; use assertions/ASan/UBSan for representation changes and existing faults for allocation or ownership changes.
- Freeze source, compiler options, matching headers/libraries, loaded executables and measured boundaries. Keep time, instructions, allocations and complete consumer/search costs separate; retain every adverse or inconclusive result.

## Result

Supported no-change result: copied state is register-resident; packing and decoding survive, with timing cause unresolved. All 48 cells remain uncollected under task053 not-usable.

Validation:

- Independent whole-task verifier PASS at Wf8ca052ddd7da55e; exact checkout equality before completion.
- 22 untimed Release and assertion/ASan/UBSan executions, identity/preservation, finite coverage, zdev check and diff check passed.
