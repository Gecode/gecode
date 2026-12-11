+++
schema_version = 1
id = "compact-048"
key = "qualify-two-inline-word-variants"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-047"]
+++
# Qualify both inline-word variants without losing their evidence

## Outcome

Matched fixed-work and model measurements show whether either native-path inline-word variant qualifies, with both variants and all decision evidence retained regardless of disposition.

## Context

Use the two candidates produced by the preceding task and compare each independently with the same current compact and pinned XOR controls. The key question is whether native path separation removes compact-044's iterator and pair-fallback regressions while retaining the direct word wins. Measure aligned and arbitrary-base coverage separately, especially the boundary-crossing black-hole domains documented in aligned-bitset-demand.md.

## Boundaries

- Use the existing compact benchmark protocol and runners where possible; do not create a new general benchmark framework or run the full 303-row final campaign before a candidate passes the focused gate.
- Trace every pair-only or bounds-only parity breach to generated code and source organization. Correct and remeasure it when attributable to the implementation; otherwise reject that candidate with the residual evidence. The parity gate is candidate/current instructions at or below 1.02 and no credible candidate/current wall-time loss above 3 percent.
- Measure aligned and arbitrary-base variants independently. Do not combine them, pool sessions, or select favorable samples.
- Retain both exact patches, every raw TSV or JSON session including superseded sessions, manifests, runner sources, build identities, selected generated-code extracts, and reports under misc/compact-inline-word/. Exclude build trees, binaries, full compiler output, and routine passing logs. No evidence cleanup is part of this task.
- Do not integrate a candidate into production in this task. Record a supported-candidate or explicit-rejection disposition and propose production integration separately if warranted.

## Done when

- [x] Current compact and both independent candidate patches share the recorded clean compact baseline. Pinned XOR uses its separately recorded revision. All four builds use identical toolchains, flags, instrumentation overlays, and manifests.
- [x] Focused fixed-work covers construction, bounds, clone-first updates, direct interior/hole/endpoint deletion, split/collapse, all six iterator tell families, short and long range/value iteration, real iterator consumers, and R64/R512 ineligible pair controls.
- [x] Every pair-only or bounds-only result outside the strict parity gate is traced to generated code and source organization, corrected and remeasured when attributable, or retained as a documented reason to reject that candidate.
- [x] Alpha and reified black-hole run at 1/1, 8/2, and 32/33 restoration settings with identical solutions and search statistics; B1 and A15 controls and coverage counters distinguish aligned from arbitrary-base eligibility.
- [x] Each candidate is judged by an explicit gate table: bounds-only and ineligible-pair operations must meet the 1.02 instruction and 3 percent credible wall parity gate; fragmented IntSet construction must use at most 0.90 current instructions with no credible wall regression for the aligned R16 shape in both variants and the boundary-crossing span-64 R2 shape in the arbitrary-base variant; first split, interior nq, and split/collapse are supporting rows rather than substitutes for construction; every listed targeted-model setting must have no credible candidate/current instruction or wall loss above 5 percent. XOR ratios remain diagnostic debt rather than a qualification baseline. Inconclusive rows block qualification but still permit an explicit rejection disposition.
- [x] A durable indexed report contains the complete raw selection rules, every qualifying and inconclusive result, generated-code explanation, source/build hashes, retained artifact paths, and separate disposition for each variant.

## Validation

- Run the retained fixed-work, iterator-tell, consumer, coverage, and targeted-model campaigns for all four frozen sides with checksum and semantic equivalence checks.
- Repeat unstable or boundary results according to the frozen credibility protocol, preserving superseded sessions rather than overwriting them.
- Independently verify raw-to-summary calculations, pair and bounds parity, source and binary identities, generated-code conclusions, model semantics, artifact reconstruction, the explicit gate table, and both dispositions.
- Do not add maintained tests unless the implementation exposes a real missing public-semantic regression; keep candidate-specific differential and fault overlays in the tracked experiment evidence.

## Result

Qualified both retained inline-word variants against current compact and pinned XOR and rejected each on construction, parity, iterator/consumer, and targeted-model gates while preserving all evidence.

Validation:

- Independent verifier recalculated selected and superseded raw sessions, summaries, CVs, checksums, identities, eligibility counters, and gate dispositions.
- Four-side Alpha, reified black-hole, B1, and A15 semantics/search evidence matched; focused fixed-work, tell, consumer, bounds, R64/R512, and corrected coverage campaigns were retained.
- Snapshot Wa67afae4dae4bc0c remained equal; SHA256SUMS passed and production source plus prior candidate patches remained unchanged.
