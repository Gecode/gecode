+++
schema_version = 1
id = "compact-word-061"
key = "accept-timing-policy"
area = "compact-word"
status = "open"
complexity = "advanced"
priority = "low"
blocked_by = ["compact-word-060"]
+++
# Approve the prospective measurement rules and collection scope

## Outcome

The user has explicitly chosen the prospective measurement contract and bounded pilot scope, with formal qualification authority kept separate.

## Context

Read design-timing-policy's proposal and the brief's current follow-up. This is a human decision task, not permission to choose tolerances on the user's behalf. Approval of this task bundle authorizes preparing these choices, not any proposed numeric change. The repeated A/A failures may reflect an overly sensitive rule, short decision-clock work, host effects or an interaction; no one cause has been established. The selected contract is the sole authority for implement-timing-policy and later measurements.

The October20 reassessment identifies a wording ambiguity in task060: duration floors are said to apply to every calibration launch, but calibration starts at work one and scales short runs. Explicitly distinguish exploratory calibration attempts from successful calibration, warmups and measured samples in the chosen contract. State which short launches trigger rescaling or failure and how they consume the existing proposed budget; do not invent extra retries or choose a new floor here.

## Boundaries

- Do not silently treat previous broad implementation authorization as approval of changed clocks, tolerance, sample duration, unsupported-row treatment or statistical acceptance.
- No measurements, production code changes or historical reclassification in this task.
- Do not authorize task035, adoption, merge, or retirement of mandatory regressions by aggregate wins.

## Done when

- [ ] Record explicit user decisions on the proposal's numerical rules, decision clocks, duration (including exploratory versus successful calibration, warmup and sample floors), pair/order design, retries and total pilot budget, including whether the unchanged protocol is retained.
- [ ] Record approved handling of missing/error/unsupported rows and the distinction between A/A admission, targeted comparisons, integrated screening and full qualification. Any unsupported exclusion remains visible rather than a passing row.
- [ ] Make the chosen contract durable in the existing experiment documentation and update the brief by reference; make it unambiguous which future collectors it governs.
- [ ] If the user has not chosen, leave this task open and identify the unresolved choices; do not complete it with merely a recommendation.

## Validation

- Reconcile each decision against the original proposal and the user's actual response.
- Check that each downstream collector can apply the contract without inventing a number or a new retry policy; no new tests expected.
