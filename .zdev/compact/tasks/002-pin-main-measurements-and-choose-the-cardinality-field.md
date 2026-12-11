+++
schema_version = 1
id = "compact-002"
key = "baseline-and-cardinality"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-001"]
+++
# Pin main measurements and choose the cardinality field

## Outcome

A dedicated no-domain-change baseline is pinned and the compact representation has one measured choice between retained `holes` metadata and cached domain cardinality.

## Context

The brief explicitly calls for a temporary baseline branch and separate worktree based on area base `e1ec3da365f6c927d937b5ae9266d892a1cb9807`, while forbidding two complete production backends. The current object stores inline `RangeList`, `_lst`, and `holes`; the compact object must fit its pointer, count, capacity, inline bounds, and selected cardinality metadata into the same practical footprint. Compare only compiler layout and the isolated arithmetic used by representative compact updates before the pair-buffer rewrite.

## Boundaries

- Create or use the dedicated `feature/compact-baseline` branch and a separate pinned worktree whose domain code remains at the area base plus the completed comparison infrastructure and baseline-only counters.
- Compare object layouts and isolated update arithmetic for `holes` and cached cardinality; do not implement or retain two complete domain backends.
- Use the same bounds, split, trim, intersection, and cardinality-query cases for both field alternatives and remove the rejected experiment code.
- Reject footprint growth before comparing arithmetic. If exactly one alternative preserves the baseline `IntVarImp` footprint, select it. If both preserve it, select an alternative only when it has no credible regression above 3% on any fixed logical-operation case and improves at least one case by 3% or more; if neither dominates, select cached cardinality. If neither alternative preserves the footprint, select neither and stop for a brief-level representation decision before pair-buffer work begins.
- Record concise conclusions in the task result and update the compact brief so later tasks have one authoritative metadata choice; do not add a permanent benchmark report.

## Done when

- [x] The baseline branch and worktree are pinned, build successfully, contain the shared temporary infrastructure and baseline node-allocation counters, and contain no compact pair-buffer or tell changes.
- [x] Current-main semantic, layout, logical-operation, node-storage, clone, and fixed-manifest baselines are recorded with the environment and restoration matrix fixed by the preceding task.
- [x] Compiler-checked layouts exclude every footprint-growing alternative and select either `holes` or cached cardinality without increasing the baseline `IntVarImp` footprint.
- [x] When both alternatives fit, the per-operation 3% dominance rule resolves mixed query/update results and cached cardinality wins when neither dominates; when only one fits, it wins without a performance tie-break.
- [x] The compact brief records the selected field and rationale, and the rejected variant is absent from the candidate tree.

## Validation

- Inspect the baseline branch diff from the area base and confirm it contains only the shared temporary infrastructure, baseline-only counters, and zdev records, not pair-buffer or tell changes.
- Build and run the focused integer tests on the baseline worktree.
- Run the fixed logical and model baseline protocol and the bounded field comparison, applying the tie-break only among footprint-valid alternatives; if neither alternative fits, report the blocker instead of completing the task.

## Result

Pinned feature/compact-baseline at 802ef9eb (shared harness 496d6183), recorded guarded RangeList allocation baselines, and selected cached cardinality without growing the 64-byte IntVarImp footprint. An unbiased retained field probe found credible 15–17% trim regressions and about 27% repeated-cardinality improvements, so neither alternative dominated and the approved cached-cardinality fallback applies. Corrected the Darwin peak-RSS parser after detecting zero-valued reports.

Validation:

- Baseline diff from exact area base e1ec3da365 contains only the shared comparison harness and guarded baseline counters; focused four-shape semantics pass with bulk/clone/freelist counts 828/72/141.
- Apple clang 21 arm64 Release -O3 layouts are current IntVarImp 64/8, compact holes 64/8, and compact cached-cardinality 64/8; retained v2 probe has 20 fixed cases, nine alternating raw samples per side, equal normalized checksums, mutation-only update timing, and cached fallback under the 3% rule.
- Corrected 15-case smoke and full fixed-model reports have equal semantic tuples, matching pinned build contexts, 9 or 15 full samples per side, complete classifications, and positive darwin-time-lp RSS medians from 3,375,104 to 8,568,832 bytes.
- Fresh independent verifier rebuilt baseline/candidate drivers and the retained v2 field probe, audited malformed and zero RSS rejection, found no leaked experiment or counter symbols in the candidate, and returned pass at snapshot Wfb070eda0a2195ab.
