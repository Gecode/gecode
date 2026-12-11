+++
schema_version = 1
id = "compact-045"
key = "integrate-supported-bitset-domain"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-043", "compact-044"]
+++
# Integrate the supported bitset domain alternative

## Outcome

The compact branch contains the simplest bitset design justified by complete candidate evidence, or a checked decision to keep current pairs when neither alternative qualifies.

## Context

The [aligned-bitset plan](../background/bitset-alternatives-plan.md) deliberately separates allocated and inline experiments because inline dispatch can lose even when one-word allocated storage wins. Use both prerequisite result notes and the September 14 brief. Current compact production remains the control until this task; compact-015's completed waiver cannot approve new source. Adoption may change private storage and, when explicitly justified here, grow a range cursor from 16 to at most the investigated 24 bytes while preserving the 64-byte domain object.

## Boundaries

- Choose the smallest supported alternative; do not automatically combine modes or require an inline win before allocated adoption. Combine only if both occupy demonstrated useful regions and a matched comparison shows the combination beats the best single alternative without new control regressions.
- Preserve exact semantics, ordered maximal ranges/values, cached cardinality, inline bounds, independent Space storage, allocation/failure contracts, and clone-first compaction. No sparse packing/index hierarchy, eager live rebasing, generalized container or new benchmark framework.
- Keep the four-word/default aligned policy unless the candidate investigation supplies explicit support for another bounded limit/admission rule and its sparse-clone memory behavior. Freeze policy before final measurements; no benchmark-specific thresholds.
- This task authorizes a supported 16-to-24-byte public range-cursor change only when its complete consumer/stack and model evidence is better than the smaller alternative; document resulting dependent iterator/value cursor sizes. No unrelated public API cleanup.
- Retain one production implementation, no feature switches or candidate instrumentation. Promote only missing public-behavior regression cases. Update brief.md, focused source comments and affected iterator documentation; any MPG change remains an uncommitted verified draft under the area rule.
- If neither candidate qualifies, make no production change and record a concise indexed selection result. Negative completion must rely on the complete prerequisite experiments, not an abbreviated replay or a changed gate.

## Done when

- [x] Record an explicit comparison of allocated, inline and current pairs covering layout, mode cost, query/tell/iterator demand, conversion, clone work, actual storage and targeted model results. Reject unsupported alternatives and explain the smallest selected design.
- [x] If adopting a candidate, reconstruct or carry the chosen algorithm into fresh production source without depending on disposable directories; reconcile differences from the measured candidate and revalidate actual loaded code. The final implementation covers all source consumers, ordinal mapping, tracing and set/int interoperation.
- [x] A combined candidate is tested against the better single candidate with the same frozen workload/parameters before selection; if its extra mode does not earn its cost, retain the simpler candidate.
- [x] Before source adoption, require at least one credible targeted whole-model improvement versus current compact, a material measured reduction in the targeted work, no systematic bounds regression, and no credible designated targeted-model regression above 5% versus current compact under the brief rules. Compare XOR on the same rows and carry any unresolved deficit explicitly to full validation.
- [x] For adoption, validate unchanged domain footprint and allocation-free bounds, measured iterator/value-cursor/stack sizes, real allocated capacity against the structural XOR gate, exact clones and retained working allocations. Report shared pool/high-water traffic separately rather than charging a whole refill to one domain.
- [x] If adopting a candidate, run complete integer and affected-consumer/fault validation on the production-shaped choice and fresh targeted model sessions at all restoration settings. Remove all temporary diagnostics, and update the brief to describe actual selected invariants and remaining final-validation work.
- [x] Record selected source baseline and a clear adopted-versus-no-change result for the final-validation task. Leave completed compact-015 and its waiver unchanged; do not claim that targeted adoption passed the new full acceptance campaign.

## Validation

- Independently review candidate selection and every adopted algorithm/layout/conversion change against the actual production diff.
- Run complete Int tests, relevant Set::Int/tracing/branching/extensional/linear consumers, assertion/sanitizer differential cases and applicable clone/allocation fault checks. Add maintained tests only for uncovered public semantics.
- Use fresh uninstrumented matched current-parent/candidate/XOR builds and qualified targeted model comparisons; repeat near-boundary sessions according to the brief.
- Verify the final tree contains one backend and accurate brief/documentation, or verify production byte identity for a checked no-change decision.

## Result

Selected current compact nullable pairs and rejected both bitset candidates and a combined mode after the complete prerequisite comparison.

Validation:

- Independent verifier passed at snapshot W845d7984613c2b62.
- Every selection ratio and residual XOR statement cross-checked against the complete allocated and inline reports.
- The tree is byte-identical to production baseline 6e3624eafef05467aa03428bdbfe5aab03b13355 outside .zdev; no 303-row campaign ran.
