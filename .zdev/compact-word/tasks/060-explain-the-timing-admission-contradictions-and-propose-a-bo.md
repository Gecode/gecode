+++
schema_version = 1
id = "compact-word-060"
key = "design-timing-policy"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Explain the timing-admission contradictions and propose a bounded protocol

## Outcome

A concrete prospective timing-policy proposal explains the observed A/A failures and gives the user precise choices without reclassifying historical data.

## Context

Read the brief's current follow-up and task053's audit/run.py, task028/runtime.py::summarize, task028/ancillary.py calibration/escalation, and task058's non-collection result. Inspect the saved quiet rerun if present (the brief names it); recovery of its small inputs may arrive from recover-followup-start, but this task can begin from existing records. Quiet word traversal had ratio of separate medians about 1.01247 but seven faster/two slower pairs; its paired median ratio was about 0.99875. Endpoint native work was about 55.8ms inside a 2.147s process. Recalculate from available raw samples rather than treating these approximate numbers as acceptance facts. The old collector's 500ms floor applies to process duration while some decisions use native time. task053 flags any stable directional A/A session regardless of effect size. The quiet-run replay.py is not an offline replayer: it writes records and invokes freeze()/run(). Read saved JSON/JSONL directly and reuse analysis-only functions; do not execute or import that launcher.

## Boundaries

- Analysis and a decision-ready proposal only: no fresh timing collection, threshold/clock change, new acceptance result, or host-bias diagnosis without evidence.
- Use saved data and small existing analysis helpers; do not design a general statistics package.
- Separate measurement validity, discovery comparisons and formal non-regression/adoption. Do not weaken the last category by changing the first.

## Done when

- [x] Show paired log-ratios or paired ratios alongside the existing ratio-of-medians for the same matched trials, label order, CVs and stopping point; explain why signs and aggregate ratios can disagree.
- [x] Quantify the illustrative sign-only probability: either direction at least 7 of 9 is 92/512 under independent fair signs; explain why CV filtering, shared host effects and adaptive stopping prevent calling this the actual protocol false-positive rate.
- [x] Describe the measured native and process work boundaries for each of the four A/A probes, identify whether setup dominates, and distinguish a too-short native sample from evidence of a broken clock.
- [x] Produce one recommended finite protocol with concrete proposed parameters plus meaningful alternatives: decision clock by workload, effect-size/uncertainty rule for A/A, pair count, minimum decision-clock duration, order balancing, CV handling, retry/escalation budget, and 1.03–1.07 repeat handling. All proposed numerical changes remain unapproved.
- [x] Specify how full screen row coverage, unsupported/error rows, separate references and terminal B069 are handled without silently dropping obligations. State which existing formal thresholds stay unchanged and which choices require explicit approval.
- [x] List the exact questions for accept-timing-policy, with the cost and false-rejection/false-acceptance tradeoffs in plain language and a finite estimated collection budget.

## Validation

- Replay available raw inputs with original summarize/run logic before comparing prospective calculations; keep original labels and outputs intact.
- Use hand-checkable synthetic paired samples to demonstrate the median/sign discrepancy and direction symmetry; no permanent test suite is expected for this analysis.
- Check the proposal against task035 and the parent brief's frozen final acceptance protocol; flag conflicts rather than resolving them implicitly.

## Result

Added a read-only saved-data replay and a decision-ready unapproved timing-policy proposal, preserving historical admissions and formal acceptance.

Validation:

- Independent verification PASS at W48402572145ac458; all eight attempts and eighteen sessions replay exactly with original calculations, hashes, stopping rules and classifications.
- Synthetic median/sign discrepancy, label symmetry, finite binomial sums, table values, costs, stop rules and 250-launch ceiling independently checked; all 750 coverage records and frozen boundaries preserved.
- No builds, workload runs, profiling, fresh measurements, historical changes or validation writes. Optional cached Ruff formatting/lint issues and ty list invariance at analyze.py:144 remain disclosed; no lint/type-check pass claimed.
