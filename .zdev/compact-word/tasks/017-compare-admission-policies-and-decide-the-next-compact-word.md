+++
schema_version = 1
id = "compact-word-017"
key = "compare-admission-and-decide"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-016"]
+++
# Compare admission policies and decide the next compact-word step

## Outcome

Choose or defer aligned versus arbitrary-base admission from coherent complete-consumer and model evidence, and record whether separate full acceptance is justified.

## Context

Read the coherent-repairs report and the area brief. Historical aligned.patch is a reference, not a patch to apply blindly over the evolved implementation. Admission must be assessed where construction or mutation changes eligibility and at cloning, rather than inferred from constructor coverage. In current int.cpp, normalize_word covers some updates while nq_sparse and the clone constructor can preserve eligible external pairs. Compare policies on otherwise identical coherent sources, including the {0,65,67} minus {0} path. The task009 external element value-only result is a separate control-cost question.

## Boundaries

- Implement only the admission comparison and directly necessary consistency repairs; no allocated multiword representation, broad propagator redesign, runtime policy switch or full acceptance/adoption.
- Choose from total consumer/model cost, allocation demand and implementation simplicity. Do not require a standalone percentage win or simultaneous time/instruction improvement, and do not discard another axis solely because an unrelated control regression persists.

## Done when

- [x] Build arbitrary-base and aligned variants from the same coherent source with matching flags. Define the negative-base alignment rule explicitly and audit construction, first split, scalar and iterator span-changing tells, replacement, bounds collapse and cloning against each policy. Make clone admission deliberate and apply the same clone rule to both variants except for eligibility.
- [x] Make policy application consistent at the audited transitions, including nq_sparse {0,65,67} deleting 0, and representation selection before contraction. If a deliberate deferred-admission rule is retained, name the exact rule and exercise it identically in both policies; do not present eligible-but-external domains as admitted.
- [x] Check shifted copies of identical fragmented domains across 64-value boundaries, negative bases, spans 63/64/65, long runs, limit-adjacent values, bounds and external controls. Observe actual representation, conversions and pair capacity/allocation demand alongside exact semantic results and source/clone independence.
- [x] Compare complete linear/element consumers and Alpha 1/1 plus black-hole positional 0 at 1/1, 8/2 and 32/33 with the bounded reversed-order method from the preceding tasks. Measure selected transition/clone paths with setup outside timing. Reuse existing pair/XOR controls where identities and work still match.
- [x] Record a justified policy preference or uncertainty and a concrete next decision. A remaining repairable symptom may justify one named bounded follow-up with a discriminating test and stopping condition; otherwise retain the reproducible candidate evidence and reject unsupported production paths. Recommend separate full acceptance only when focused evidence and correctness support it, explicitly retaining unresolved common-fix/XOR limitations as acceptance gates. Update the brief with the decision under its Development and decision rules, without rewriting historical results.

## Validation

- Use existing focused domain/consumer tests and supported-subset XOR checks; use an independent oracle for replacement semantics. Add only focused missing transition cases to existing coverage. Run assertion/sanitizer and existing pair-buffer failure/retry checks for changed allocation or clone behavior. Reuse earlier coherent-candidate evidence for unchanged code and focus new validation on admission differences.
- Run timings sequentially in reversed orders, report absolute time and uncertainty, and use instructions/codegen to explain work rather than as a pass/fail substitute. Allow one targeted longer repeat for uncertain cells, then state the evidence limit. Verify retained candidate reconstruction without adding permanent backend machinery.

## Result

Selected aligned eager admission after coherent arbitrary-versus-aligned comparison; retained shared consistency repairs and reconstructible evidence without recommending full acceptance.

Validation:

- Independent verifier passed production semantics, policy isolation, reconstruction, raw-data counts, and the bounded final checker.
- Both policies passed Release, ASan/UBSan, focused tests, and separate fault-injection suites; layouts remain 64/24/24 bytes.
- 760 consumer rows, 160 model rows, and 60 microtiming rows were validated; aligned improved black-hole by 10.5-15.2% versus arbitrary while retaining explicit allocation and consumer costs.
