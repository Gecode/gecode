+++
schema_version = 1
id = "compact-035"
key = "compare-cardinality-and-small-tell-work"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-033"]
+++
# Revisit cardinality and fixed work in small tells

## Outcome

A workload-based comparison identifies the cheapest cardinality policy and a bounded simplification for hot small-result tells.

## Context

Both representations answer size in O(1): XOR uses width minus holes; compact loads cached _size. compact-002 selected cached size by fallback after mixed isolated results (15–17% trim loss, about 27% query gain), without a model-weighted choice. Current independent narrow_ranges(false) in int.hpp stores/canonicalizes/recounts every emitted pair, including unchanged output; inter/minus already have aligned no-store handling. compact-030 rejected a generic aligned-prefix phase after roughly 5–6% small-case regressions. Element and domain-linear consumer rerouting is already implemented.

## Boundaries

- Use disposable variants and retain no representation change until integration. Compare current cached cardinality with holes accounting in the complete relevant query/tell surface. A bounds-only hybrid is a second candidate only if evidence shows that simple holes accounting misses the measured issue.
- Select at most one measured hot replacement seam for a terminal one-range shortcut or trusted canonical/subset input path. Prove input order, subset, consumption and dependence before removing work. Preserve intentional narrow_v intersection and shared-view handling.
- Inspect actual optimized hot bodies and calls. Do not infer register spills from local arrays, globally disable vectorization, duplicate a writer hierarchy or repeat the rejected aligned-prefix experiment unchanged.

## Done when

- [x] Compare query-heavy, endpoint-heavy, unchanged, one-/two-range and wide-range cases with the measured call mix; report complete model/restoration results separately from microbenchmark gains.
- [x] For any proposed tell shortcut, identify the exact eliminated work and prove event/delta, cardinality, input-consumption and alias behavior. A checked no-change result is valid.
- [x] Recommend a metadata policy and any supported independent hot-path correction with emitted-code evidence, tradeoffs and reproducible commands. Keep remaining XOR gaps explicit.
- [x] Leave production unchanged; record enough layout/arithmetic and call-site details for integration without preserving a second backend or temporary harness.

## Validation

- Use existing focused domain, scalar, iterator, advisor and affected consumer checks, plus disposable differential checks. Promote tests only when an adopted change exposes a missing public-semantic case.
- Preserve long-scan controls and compare alternatives against the same current compact build and XOR. Full acceptance remains compact-015.

## Result

Retained cached cardinality, rejected a bounds-only hybrid, and rejected the terminal-one-range narrow_ranges shortcut after it recorded zero hits in all six measured workloads.

Validation:

- Independent verifier audited the complete query/tell surface, exact six workload identities, reconstructible counters, microcontrols, emitted code, and retained XOR gaps.
- Current and shortcut variants each passed 7 Int::Basic, 10 Int::Dom, 73 Int::Element::Int::Int, and 548 Int::Linear::Int checks.
- Current and shortcut fault variants passed Fault::IntVar::PairBuffer and Fault::Clone::AdvisorCopy.
- Verified report .zdev/compact/background/compact-035-investigation-report.md has SHA-256 dea822cea85fac5be8cae6e906e35bd9fe889bbaff0187811b49a6adec2e487b and is indexed from the area brief.
