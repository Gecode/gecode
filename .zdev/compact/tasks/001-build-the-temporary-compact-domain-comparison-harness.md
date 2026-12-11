+++
schema_version = 1
id = "compact-001"
key = "comparison-harness"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Build the temporary compact-domain comparison harness

## Outcome

The compact work has one temporary, repeatable harness that freezes the semantic, operation-level, search-restoration, and real-model comparison protocol before domain code changes.

## Context

The current `IntVarImp` implementation spans `gecode/int/var-imp.hpp`, `gecode/int/var-imp/int.hpp`, and `gecode/int/var-imp/int.cpp`; existing coverage is spread across the integer, branch, set/int, tracing, and search tests. Build the smallest feature-specific runner and logical operation driver needed by `brief.md`. Reuse the calibrated instances and lessons in [the domain-storage review](../background/domain-storage-review.md), but lock a fresh protocol before candidate results are visible.

## Boundaries

- Do not change or instrument the integer-domain representation or production public API in this task; representation-specific allocation, growth, clone-capacity, and fallback counters belong to the tasks that introduce those mechanisms.
- Reuse existing test and example infrastructure where practical; do not create a maintained benchmark framework for this one feature.
- Keep all feature-specific runners and logical operation drivers easy to identify and remove at final sign-off.
- Do not retain raw run output or machine-specific result dumps in the repository.

## Done when

- [x] The temporary runner fixes one Release build configuration per checkout with the same compiler and flags, `-threads 1 -seed 1 -solutions 1 -interrupt false`, one warm-up, and nine alternating baseline/candidate measurements per case.
- [x] The fixed model manifest is `job-shop ft06` as the bounds-heavy control, `qcp 20-187-0`, `sports-league 18`, `multi-bin-packing 6-18-6-24_1`, and `black-hole 2`, each at `c_d=1,a_d=1`, `c_d=8,a_d=2`, and `c_d=32,a_d=33`.
- [x] The runner records revision, compiler and build mode, machine, options, repetitions, solutions, nodes, failures, median wall time, peak RSS, and sample variance or coefficient of variation for every case.
- [x] A runtime result is called credible only when the median direction holds in at least seven of nine alternating pairs and both sides have coefficient of variation at most 3%; otherwise the runner expands to fifteen pairs and reports the result as inconclusive if it still misses that rule.
- [x] The logical operation driver covers bounds and sparse construction, queries and scalar/iterator tells, forward and backward iteration, cloning, and first update after cloning over one-, two-, medium-, and highly fragmented shapes without depending on either private representation.
- [x] The temporary files that the final gate must remove are explicitly identifiable.

## Validation

- Build the current implementation in the fixed Release configuration and smoke-test every logical operation and model command.
- Run each manifest command twice and confirm stable solutions, nodes, and failures before accepting the timing loop.
- Run one shortened end-to-end comparison against two checkouts of the same revision and confirm the runner reports no false semantic difference and emits all required fields.

## Result

Added a removable compact-domain operation driver and two-checkout comparison runner with a frozen model/restoration protocol.

Validation:

- Independent verifier built two isolated same-revision copies and passed the exact four-shape operation driver.
- All 15 smoke cases passed two stable semantic preflights per side, one alternating measured pair, RSS collection, and complete statistical reporting with no false semantic difference.
- Identical-checkout, mismatched-build-context, and malformed-output rejection checks passed; the managed checkout remained unchanged.
