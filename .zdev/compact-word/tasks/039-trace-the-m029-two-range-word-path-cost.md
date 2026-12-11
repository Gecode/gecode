+++
schema_version = 1
id = "compact-word-039"
key = "trace-m029-word-path"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-038"]
+++
# Trace the M029 two-range word-path cost

## Outcome

The fresh M029 candidate/XOR slowdown is bounded to executed word-path work, with a local repair component retained only when measured evidence supports it.

## Context

Task038 confirms M029 fails against XOR at a 1.377 time ratio and 1.554 instruction ratio. The driver starts from fragmented [0,1] union [4,5] and supplies two ranges, so narrow_ranges stays in word mode and reaches commit_word; depends does not select the nonword branch. Use task030-only and task031-only builds only if the trace implicates a component interaction, because no retained M029 measurements exist for them.

## Boundaries

- Trace the executed word path before changing production code. Use temporary counters to measure path hits and generated-code inspection only to explain possible instruction sources; state the attribution limits of each.
- Keep any repair local to narrow_ranges word handling, commit_word, or their immediate caller; do not introduce a new representation or capacity policy.
- Do not add generic tests or a permanent benchmark framework. Evaluate a repair component under the brief's combined-evaluation rules rather than requiring it to clear unrelated hard stops.

## Done when

- [x] Candidate/XOR path hits and retired-instruction difference are measured for M029, static generated-code differences are reported separately with their attribution limits, and fresh task030-only/task031-only measurements are added only if the trace implicates either component.
- [x] A specific local mechanism is identified, or the bounded unresolved result records causes ruled out, trace limitations, and one next discriminator.
- [x] Any retained repair records semantic and cost effects for M029, the independent two-range M025 control, and attribution-selected neighboring dependent controls M028 and M030; otherwise production remains unchanged.

## Validation

- Preserve matched focused sessions and semantic signatures under the existing per-row rules.
- Run the existing iterator semantic matrix and focused M025, M028, M029, and M030 controls for any retained component.
- Run assertion or sanitizer checks only if production code changes.

## Result

Bounded M029 slowdown to the executed two-range word path; no evidence-supported production repair retained

Validation:

- Matched M029 repeat: 9 stable pairs, matching signatures, 1.379x time and 1.554x retired instructions
- Independent verification passed at snapshot Wc7ba7fe4ddbddde5
