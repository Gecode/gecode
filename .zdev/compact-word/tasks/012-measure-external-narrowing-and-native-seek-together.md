+++
schema_version = 1
id = "compact-word-012"
key = "evaluate-external-seek-interaction"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-010", "compact-word-011"]
+++
# Measure external narrowing and native seek together

## Outcome

Produce an intermediate external-narrowing/native-seek interaction baseline for the later coherent evaluation, using isolated variants regardless of whether later changes already exist in the working branch.

## Context

The brief's Development and decision rules govern this work and supersede historical task009 thresholds. Read the area brief and misc/compact-inline-word/task009/README.md, especially the independent external element regression and limitations of the XOR differential. Use task009 element.cpp, collect-codegen.py, the qualified-fixed-work and model drivers as the existing measurement seams. E denotes the completed external narrowing repair; W1 denotes the native negative-support seek experiment. Their individual reports and reproducible candidates are inputs even if an isolated timing result was negative. Task008 remains rejected and is not part of these candidates.

## Boundaries

- Use separate source/build variants and matched headers, libraries and flags; no runtime backend flags, new benchmark framework or full acceptance campaign. Preserve historical evidence.
- Correctness is a hard gate. A performance regression in one axis does not cancel investigating the other; neither an individual 20% gain nor improvement in both time and instructions is a retention prerequisite.

## Done when

- [x] Pin current child, E alone, W1 alone and E+W1 on a common source baseline; record how each is reconstructed, including retained patches when a production path was reverted. If a component has no correct reconstructible implementation, name the missing cell and smallest required follow-up; do not label a reduced matrix as the planned combined experiment.
- [x] Check supported-subset behavior against pinned XOR and replacement behavior with an independent expected-domain/event oracle; compare exact deltas on the applicable cases. Report unresolved parent compact-049 separately without a cross-area task dependency or an exact-parity claim.
- [x] Measure the four cells sequentially with reversed process order using negative-support output/position checks, complete linear and element consumers, Alpha 1/1, black-hole positional 0 at 8/2, and bounds/external controls. Reuse valid component measurements only when source/build/work match.
- [x] Report absolute elapsed time, uncertainty, instructions as diagnostic evidence, allocation behavior where relevant, and generated caller code explaining interactions. Identify which candidate or retained experiment should feed the next combination without demanding that either axis win alone.
- [x] Name any component that remains unimplemented, unavailable or semantically invalid; do not label its combination tested. Preserve valid combinations and identify the smallest missing repair or reconstruction step. Reuse unchanged component validation when its source and conditions still match.

## Validation

- Run existing Int::Basic/Int::Dom and affected Element/domain-linear selections plus the retained differential and consumer checks before timing. No new permanent tests are expected; extend an existing diagnostic only for a demonstrated missing semantic comparison.
- Use at least two reversed rounds for the focused comparison; permit one longer targeted repeat for overlapping spreads, then report unresolved timing uncertainty. Do not repeatedly tune or remeasure to force a win.

## Result

Completed the four-cell B/E/W1/E+W1 interaction baseline; correctness passes, while E+W1 slows black-hole 0 at 8/2 by 19.4–20.5% versus E and remains only a retained experiment.

Validation:

- All four Release cells and W1-only assertion/ASan/UBSan composition passed 188 selected tests and retained semantic gates.
- Retained 2,040 matched timing rows across reversed rounds, focused consumers, controls, Alpha 1/1, black-hole 0 at 8/2, and one bounded longer repeat.
- Independent verifier passed snapshot We23a3e2c93d48297 and the corrected final integrity gate.
