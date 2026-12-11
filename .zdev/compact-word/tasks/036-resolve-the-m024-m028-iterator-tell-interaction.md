+++
schema_version = 1
id = "compact-word-036"
key = "resolve-iterator-tell-interaction"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-034"]
+++
# Resolve the M024/M028 iterator-tell interaction

## Outcome

The bounds and scalar iterator-tell interaction is explained, with a small measured repair retained only if it clears the focused regressions.

## Context

Task034 found the integrated candidate about 1.65x slower than XOR on M024 and M028. M028 passes in the task030-only contrast but fails in task031-only and combined; M024 is a task031-only repeat conflict. Start from task034 raw sessions and tasks030-031.

## Boundaries

- Trace the four existing builds before changing production code.
- Keep any repair local to established iterator-tell and bounds machinery; do not introduce a new representation or broad capacity policy.
- Add no new tests unless a specific semantic defect is found; reuse existing iterator semantic checks and focused runners.

## Done when

- [x] Branch and retired-work differences for M024 and M028 are measured across assessment, task030-only, task031-only and combined builds.
- [x] A supported local repair clears the focused regressions without breaking iterator semantics, or the negative result and remaining cause are recorded.
- [x] Any retained change is screened against directly affected ancillary controls.

## Validation

- Run existing iterator semantic checks.
- Run frozen focused M024/M028 comparisons against relevant controls and preserve raw sessions.
- Run affected assertion or sanitizer checks if production code changes.

## Result

Traced M024/M028 one-range iterator tells and recorded a verified negative result: no supported local production repair clears the focused XOR regressions.

Validation:

- Independent verifier recomputed all ten focused decisions and confirmed frozen repeat handling, pins, paths, and semantic signatures.
- Source and disassembly verification confirmed narrow_r reaches set_interval before depends and does not execute task030 scalar lq/gq helpers.
- All 19 Basic/Dom registrations and the 660-case semantic matrix passed; production remained unchanged.
