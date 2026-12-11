+++
schema_version = 1
id = "compact-word-076"
key = "assemble-untimed-followups"
area = "compact-word"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-word-059", "compact-word-064", "compact-word-065", "compact-word-066"]
+++
# Assemble the three prepared non-cursor patches without timing

## Outcome

Task072 has one reproducible, semantically checked assembly of the existing clone, reset and endpoint patches, clearly labelled assembled and runtime unqualified.

## Context

This extracts untimed preparation from task072; task072 retains measured selection and cursor-variant integration. Read the brief's October20 reassessment, task059/README.md and task052/reconstruction.json for the baseline, then task064/README.md, task065/README.md and task066/README.md for the component proofs and focused checks. Reconstruct through misc/compact-inline-word/task059/check.py; apply task064/clone.patch, task065/reset.patch, then task066/endpoint.patch to that source, never to branch HEAD. The patches remove redundant external-clone normalization, use cached rank for an eligible maximum on negative two-word resets, and avoid normalization for an ineligible external endpoint result. Their source changes are confined to gecode/int/var-imp/int.cpp and gecode/int/linear/int-dom.hpp. Task069 observes no two-word support work in the model panel, so the reset change is not an explanation of P0802. Keep the input patches intact.

## Boundaries

- Retain a task-local composite patch and concise replay/check record under misc/compact-inline-word; private source/build output belongs under an ignored task-owned build directory. Do not install the assembly in production source or select it on performance grounds.
- Combine exactly064,065,066. Exclude067/068, new support-storage designs, new representations, policy changes and unrelated refactors. If composition requires a new algorithmic repair or contradicts a component's invariant, stop with the specific interaction and retain the independent patches; do not start an automatic variant search.
- Preserve the task046 pair-vectorization repair, Space-local ownership, exact-live clones, growth/contraction policy, exact events/deltas, dependent-input visibility, rank/cutoff arithmetic, and64-byte owners/24-byte general cursors.
- Use one substantial local process at a time at nice15 and one build job. No timing, benchmarks, model-population collection, profiler, performance counters or task069 recollection. Reuse matching caches only across verified unchanged source/interface boundaries; report missing prerequisites rather than silently using mismatched libraries or broad rebuilding.
- Use existing semantic fixtures, adding a case only for a concrete uncovered interaction. Do not create another collector, evidence registry or generic validation framework.

## Done when

- [x] A fresh source reconstructs through task059 and the three patches compose in the stated order. One retained composite patch replays to the same changed source files; the record explains the two changed modules and each component's independent purpose.
- [x] Focused untimed before/after checks cover external clone independence and exact-live allocation, external endpoint no-op/collapse/admission, exact notifications and failure handling, and both arithmetic instantiations of the negative-reset rank/cutoff/consume-maximum contract. Reuse the task064–066 fixtures and local complete DomEq matrix; verify that patched bodies execute rather than relying on cached public posting.
- [x] Existing assertion/ASan/UBSan and relevant allocation-fault probes exercise the combined changed seams with matching headers/configuration/libraries. Owner/cursor layouts remain64/24. Report Darwin leak and nonlocal-platform limits honestly; do not claim whole-suite or fresh model coverage.
- [x] The handoff states assembled, runtime unqualified; names its exact baseline and component order; links concise validation results; and leaves067/068 independent. It records that no measurement, selection, adoption or task035 qualification follows.
- [x] Task072 can consume the retained assembly without redoing this preparation, while still comparing components or rejecting the combination under its existing performance requirements.

## Validation

- Use task059's reconstruction and the existing component replay/check machinery on fresh private destinations; inspect the composite diff and run git diff --check.
- Run the specified existing focused untimed fixtures serially in Release and assertion/sanitizer modes, with relevant fault cases. Reuse valid matching prerequisites; record unavailable checks instead of a pass. Do not run the large screen or full correctness campaign here.
- Independently review the stable-admission and reset proofs across the combined changes. Full integrated correctness and performance remain the responsibilities of072–074/035 at their stated boundaries.

## Result

Assembled exactly task064, task065 and task066 into one reproducible candidate patch for task072; assembled and runtime unqualified.

Validation:

- Independent verifier PASS at W7554eed1d9e7442c; fresh 1297-file reconstruction and ordered/composite replay match.
- Eight fixtures before/after in Release and assertion/ASan/UBSan, seven Basic registrations per mode and nine fault registrations passed serially at nice15; layouts remain64/24 and local patched DomEq/reset bodies execute.
- Actual library/configuration bindings, Ruff, ty and whitespace checks passed. Historical SDK-byte equality, baseline analyzer warnings, Darwin leak and nonlocal-platform limitations remain explicit. No timing or benchmark collected.
