+++
schema_version = 1
id = "compact-word-016"
key = "evaluate-coherent-repairs"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-012", "compact-word-013", "compact-word-014", "compact-word-015"]
+++
# Evaluate word support and transition repairs as a coherent candidate

## Outcome

Produce a reproducible, semantically checked combination of the consumer and transition changes with evidence sufficient for an admission comparison.

## Context

Read the preceding interaction report and the E, W2, T and C outcomes. E is the external narrowing repair; the primary coherent candidate is E+W2+T+C. W2 carries physical-bit support and its tell path; T handles allocation-free bounds transitions; C chooses representation before external contraction. The current child can remain external after deleting 0 from {0,65,67}; this is a useful path check, not evidence that span eligibility implies actual admission. Begin with gecode/int/var-imp/int.cpp/int.hpp, the affected linear consumer, and the existing task009 diagnostics. Parent compact-049 remains a separately owned common fix.

## Boundaries

- Avoid a full factorial matrix. Start from the preceding E/W1 matrix and compare its relevant baseline with E+W2+T+C, where W2 includes the native traversal prerequisite. Add only a targeted ablation needed to explain an observed interaction.
- Do not keep an incorrect candidate active or treat a local slowdown as automatic abandonment. Preserve reproducible experimental source if production paths are reverted. Keep pair growth/contraction policy and the 64-byte layout.

## Done when

- [x] Construct the primary coherent E+W2+T+C candidate whenever E is correct and reconstructible, even if its isolated timing was negative. Omit E only if the interaction task documented it as unavailable or semantically invalid, naming the resulting incomplete composition and missing repair. State exactly which W2/T/C outcomes are implemented; preserve runnable correct candidates and never label a missing component as tested.
- [x] Verify support-position/bit correspondence, resulting tells, events/deltas, dependent inputs, replacement semantics, and independent clones in the combined candidate using existing focused coverage and only demonstrated missing cases. Confirm intended zero-allocation transitions and unchanged external failure/retry behavior.
- [x] Label each comparison with its exact component composition and compare the coherent candidate with the relevant E/W1 baseline, current pair and supported XOR control on complete consumers and the bounded Alpha/black-hole-0/control matrix from the interaction task. Separate semantic/search checks from sequential in-process timing and diagnostics.
- [x] Resolve interaction defects within the named seams and deliver a reconstructible, correctness-qualified baseline for the admission comparison. Mixed or negative performance remains valid experimental evidence and is not a completion blocker. If missing source, reconstruction failure or semantic invalidity prevents that baseline, identify the smallest repair and remain in rework or report the actual blocker; do not complete this task merely with an explanation and unlock an unrunnable admission comparison. An unrelated external performance regression alone does not veto admission experimentation.
- [x] Name any unimplemented, unavailable or invalid component and never label it tested. Reuse unchanged component validation when source and conditions match. Any declared omission must preserve a runnable, correctly labelled baseline under the composition rule above; otherwise resolve the prerequisite before completing this task.

## Validation

- Run the existing focused integer/consumer suite, supported-subset differential, independent replacement oracle and exact-delta probes; use assertion-enabled ASan/UBSan and existing allocation-failure harness for newly combined ownership/transition behavior. Reuse component validation for unchanged source; rerun only the combined seams and ownership/transition cases affected by integration, rather than repeating each component campaign.
- Inspect complete generated callers and report elapsed spreads and absolute work. Reuse the existing runners with small task-local adaptations; no repeated long-instance campaign or broad regression expansion.

## Result

Qualified the complete E+W2+T+C composition as the runnable admission baseline, with combined sanitizer/fault coverage and bounded five-cell performance evidence.

Validation:

- Independent Sol-low verification passed at snapshot W18dafa7ed9df4c29 after byte-for-byte replay verification.
- Release, ASan/UBSan, 640 composition cases, supported differential/replacement/delta probes, and all 24 fault tests passed.
- Collected and audited 950 consumer, 500 control, and 100 model rows with matched work, reversed order, retained outliers, and reproducible summaries/codegen.
