+++
schema_version = 1
id = "compact-word-024"
key = "qualify-refreshed-semantic-base"
area = "compact-word"
status = "done"
complexity = "advanced"
priority = "low"
blocked_by = ["compact-word-022", "compact-word-023"]
+++
# Qualify the child after the parent subtraction repair

## Outcome

A refreshed and pinned compact-word candidate has no outstanding known subtraction or iterator-consumption mismatch and passes the repository correctness gates.

## Context

Parent compact-049 already owns the exact-delta repair for [0,10] minus [0,2],[100,110]. Read its live record in the feature/compact worktree, not the stale child copy. Before admitting this task, coordination must confirm its verified commit and complete the managed child refresh under zdev's rebase/recovery workflow. This is an external prerequisite, not a cross-area blocked_by entry. If unavailable, leave this task open and report the prerequisite; do not duplicate or implement the parent repair here.

## Boundaries

- No performance tuning, adoption or full runtime campaign. Do not treat a clean rebase as semantic verification or unsupported XOR replacement as a passing oracle.

## Done when

- [x] Record refreshed child, parent and XOR pins after managed refresh, including the parent fix; verify the word-specific stopping repair and permanent fault-test correction survived integration.
- [x] Affected subtraction/consumption/advisor cases pass across bounds, word and external domains, including irrelevant ranges and endpoint ties; supported differential and independent replacement checks pass.
- [x] Run the complete integer tests, set/int and tracing integrations, repository full suite and stock fault suite on the refreshed candidate; record actual failures rather than marking missing evidence passed.
- [x] Update the brief's current assessment and next work to reflect this semantic base while preserving historical outcomes; record remaining consumer and qualification work without claiming acceptance.

## Validation

- Use the parent brief's existing correctness commands and the child focused assertion/sanitizer checks. Add no permanent tests beyond a concrete integration gap. Validate zdev records and check the fresh source/control pins.

## Result

Qualified the compact-word child on repaired parent semantics with corrected stopping expectations and refreshed current assessment.

Validation:

- Independent verification passed exact pin checks, supported child/parent/XOR differential and cursor parity, replacement controls, focused sanitizer/assertion and fault checks, allocation/layout/clone/consumer probes, complete integer and Set::Int integration, CMake/CTest, and the 54,221-case full suite; frozen snapshot comparison was equal.
