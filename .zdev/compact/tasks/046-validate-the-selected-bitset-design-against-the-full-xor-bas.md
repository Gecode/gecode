+++
schema_version = 1
id = "compact-046"
key = "validate-bitset-domain-performance"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-045"]
+++
# Validate the selected bitset design against the full XOR baseline

## Outcome

A fresh full semantic, runtime, instruction and memory comparison gives the selected bitset design an explicit acceptance or non-acceptance verdict, with remaining regressions recorded as actionable follow-up work.

## Context

The [aligned-bitset plan](../background/bitset-alternatives-plan.md) leaves the full frozen 303-row campaign until after selection. compact-015 is completed and its remaining losses were waived on September 14; those samples and that waiver cannot accept changed source. Use the same brief manifests, normalized solution-content checks, restoration settings, 9-to-15 credibility, timeout/batch escalation and near-boundary rules. This is a new evaluation task, not a reopening or rewriting of compact-015.

## Boundaries

- For an adopted source change, use fresh pinned candidate and XOR builds with identical tools/flags and no instrumentation. Do not reuse earlier candidate acceptance timings or change manifests/exclusions to avoid losses.
- If the integration task makes a checked no-production-change decision, verify that fact and record that no new candidate exists; do not rerun the unchanged 303-row campaign or reinterpret the old waiver as success.
- This task measures and reports, rather than silently tuning production during a frozen run, waiving a failure or automatically reverting unrelated work. Failures lead to precise diagnosis/follow-up proposals under normal zdev rules.
- Retain concise indexed background/bitset-final-validation.md with classifications and reproducibility details. Keep raw runs and temporary tools out of maintained source/background; no new maintained tests are expected.

## Done when

- [x] Record the actual source/build/compiler/CPU identities, structural layout and exact frozen A/B commands before examining results. If there is no adopted candidate, record verified production identity and the inherited waived debt instead.
- [x] For changed source, complete all 303 required model/restoration rows under the brief protocol, checking solution content and search tuples before interpreting performance. Report passes, credible regressions, conflicting boundary sessions and inconclusive rows separately; censored/time-limited results are not passing samples.
- [x] For changed source, repeat the relevant short-iteration, first-split, no-op, front-deletion, bounds, clone/first-update and wide controls. Report retired instructions and stable wall time against XOR, and explain the difference from prior compact-parent improvements without averaging away regressions.
- [x] For changed source, confirm complete regression/fault validation for the exact final source and the structural storage gate, including bitmap capacity and whole-word clone intervals; report RSS, shared allocation/reuse/high-water and retained working storage separately.
- [x] For a new candidate, record ACCEPT only when every required semantic/structural check and runtime gate passes. Otherwise record NOT ACCEPTED with exact failing/inconclusive cases, source-supported localization where available, and bounded investigation/correction instructions; propose derived follow-up tasks where warranted. Completing this measurement task must not imply acceptance or erase the original waiver.
- [x] The final report distinguishes an accepted new candidate, a fully evaluated but unaccepted candidate requiring follow-up, and a checked no-change decision. Remove temporary instrumentation and report the remaining decision/work honestly.

## Validation

- Apply the brief's full frozen comparison protocol with alternating order, fresh binaries, timeout/batch escalation, matching semantic content and separate repeat sessions for boundary conflicts.
- Run the existing full repository Release/Debug regression and applicable fault checks for the exact adopted source, reusing valid identical-source results only when their build conditions match.
- Independently review row classifications, structural memory and source identities, acceptance verdict and remaining follow-up instructions; check documentation and source for temporary tool residue.

## Result

Closed final bitset validation as CHECKED NO CHANGE, retaining current pairs and the inherited compact-015 XOR debt without rerunning the unchanged campaign.

Validation:

- Independent verifier passed at snapshot Wab0711c28d6d37fc.
- Production identity, nullable-pair layout, and absence of bitset/instrumentation residue were independently confirmed.
- Historical 303-row and fixed-work classifications remain unresolved waived debt; no campaign, build, benchmark, or regression rerun occurred.
