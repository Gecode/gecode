+++
schema_version = 1
id = "compact-word-037"
key = "attribute-operation-model-slowdowns"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-034"]
+++
# Attribute the large operation and model slowdowns

## Outcome

The dominant costs in one large operation regression and one model regression are independently narrowed to measured mechanisms or bounded unresolved results; any repair is conditional on a measured local cause.

## Context

Task034 recommends M092 or M095 and B140 or B230 as representatives. Use M092 and B230 first, with M095 and B140 only as same-family controls. Determine separately whether excess work is in domain mutation, clone traffic or caller behavior.

## Boundaries

- Do not assume the operation and model families share one cause or one repair.
- Do not repeat rejected clone-headroom or live-window variants unchanged.
- Avoid permanent benchmark infrastructure and broad tuning.

## Done when

- [x] Matched semantic work and per-node instructions, allocation and copy costs either locate the dominant mechanism for each representative or bound the unresolved mechanism by recording what was ruled out and the next discriminating check.
- [x] A bounded repair is retained only for a measured local cause and is screened on its represented family; otherwise the negative attribution result is recorded.
- [x] The operation and model families have separate evidence-backed conclusions.

## Validation

- Preserve matched raw sessions for each measured representative and control.
- Run existing correctness and clone-lifetime checks for any production change.
- Report runtime, instructions, allocation and copy measures separately.

## Result

Attributed M092 and B230 separately and recorded verified bounded negative results; no production repair was supported or retained.

Validation:

- Independent verifier recomputed all local timing medians, checksums, solutions, and search statistics.
- Setup-subtracted mutation counters and clone census confirmed M092 grow-and-copy cost, zero M092 clones, and balanced B230 clone lifetimes.
- Sampled profiles support pair-style mutation as the dominant B230 path while preserving the unresolved candidate-versus-pair instruction gap.
