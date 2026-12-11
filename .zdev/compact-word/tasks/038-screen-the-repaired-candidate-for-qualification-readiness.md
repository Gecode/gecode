+++
schema_version = 1
id = "compact-word-038"
key = "screen-repaired-candidate"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "low"
blocked_by = ["compact-word-036", "compact-word-037"]
+++
# Screen the repaired candidate for qualification readiness

## Outcome

One integrated candidate has a verified READY or NOT READY screen that task035 can use as its procedural prerequisite.

## Context

Task035 already requires a ready integrated screen before full qualification and remains attended. Reuse task034 runners and hard-stop policy after the two focused investigations; negative investigations are evidence and need not contribute production changes.

## Boundaries

- No production tuning during collection.
- Do not rerun terminal B069; preserve it as historical unresolved evidence. Its new-campaign policy remains an attended task035 decision.
- A NOT READY result completes this screen but does not authorize task035; name only the smallest next work supported by fresh evidence.

## Done when

- [x] Combined semantics and structural gates pass for the pinned candidate and matching controls.
- [x] All 104 ancillary rows and every known nonpassing model family are screened under existing per-row rules.
- [x] M007, M008, M023, M029, M032, M049, M063, M077, task031-only M024, B234 and B279 are repeated under their frozen settings, and M080 receives a matched confirmation.
- [x] The result is explicitly READY only if every fresh required row passes; any fresh fail, missing, unstable, inconclusive, timeout or repeat conflict yields NOT READY and is preserved as non-passing.

## Validation

- Audit exact row coverage, raw-session references, solution and search equivalence, and separate-session decisions.
- Verify actual clone-capacity accounting and separate runtime, instruction and memory measures.
- Independently verify the READY or NOT READY decision before task completion.

## Result

Completed the integrated readiness screen and recorded an independently verified NOT READY decision with retained and fresh hard stops.

Validation:

- Independent verifier audited all 13 fresh ancillary cells, B234/B279, task034 full coverage, and task036 M024 evidence with no findings.
- Effective coverage is 242 pass, 71 fail, 4 inconclusive, and 1 repeat conflict across 318 ancillary comparisons; active models are 39 pass and 14 fail.
- Semantic, structural, correctness, frozen-setting, search-equivalence, measurement-field, link, and B069 historical-only checks passed.
