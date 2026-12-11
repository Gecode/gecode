+++
schema_version = 1
id = "compact-word-048"
key = "repair-two-word-domeq-enumeration"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-047"]
+++
# Repair the two-word complete DomEq enumeration regression

## Outcome

A correct repaired two-word experimental candidate removes the D-two-ll current-control regression without sacrificing the existing focused consumer and queens results.

## Context

Read misc/compact-inline-word/task046/README.md, results.md and prototype.patch. Baseline means cb3a077377310a621a460f7af5b78e276fe93192 plus task044's final candidate.patch, task046's pair-first prototype.patch and Task 1's range-list fix. Repaired means that baseline plus the enumeration repair. Current means b4843ba20229bced1d77c831f70bb2e4a50090b5 plus Task 1's fix. Use fresh matching builds and semantic checks for all three; the unfixed historical binaries are not comparison controls. The October 2 diagnostic split puts the added D-two-ll time in assignment/support enumeration, with identical per-status work: 31 positive resets, 90 positive advances, 220 negative resets, 320 negative advances and 360 support records. Initialization and tells are nearly unchanged. Repeated two-word decoding is a leading explanation, not an isolated cause; confirm it before choosing a local repair. Begin with IntVarImpFwd/IntVarImpBwd and SupportSet/PosSupportIter/NegSupportIter in gecode/int/linear/int-dom.hpp.

## Boundaries

- Repair only the named enumeration mechanism in an isolated source archive/build. Preserve the complete reproducible repaired patch and focused evidence under misc/compact-inline-word; production retains the current domain representation.
- Preserve 64-byte IntVarImp, 24-byte forward/backward cursors, cached queries, copied snapshots, ordered traversal, exact support/rank arithmetic, dependent tells, exact events/deltas and independent clones. Keep current allocation/growth/contraction and eager normalization policy.
- Reuse existing drivers and session rules. No new benchmark framework, broad propagator redesign, allocated multiword storage, qualification, adoption, merge, threshold waiver or B069 retry.

## Done when

- [x] A local repair is justified by executed-work and complete-caller evidence, and the repaired source can be reconstructed from exact frozen pins and a patch.
- [x] D-two-ll passes the existing complete-status non-regression rule against source-matched current. Report a remaining regression as unresolved repair work, not a completed fix.
- [x] All 16 existing int/long-long DomEq cases and wide forward/backward traversal have matched semantics and separate repaired/baseline and repaired/current decisions; repaired/baseline non-regression passes. Preserve every non-pass and conflicting repeat.
- [x] Queens1/1, 8/2 and 32/33 retain matching solution/search work and pass repaired/baseline non-regression checks; report current comparisons separately.
- [x] Required correctness checks pass and the report distinguishes repaired local behavior from integrated qualification readiness. Task035 remains gated until a later READY integrated screen and exact candidate/host-session approval.

## Validation

- Before timing, run existing Int::Basic/Int::Dom and affected consumer checks, assertions/ASan/UBSan, copied-cursor/replacement/subset/stopping/event/delta/clone probes and the two-word oracle. Run existing faults only if allocation/ownership changes.
- Use unchanged task044 drivers and task046's existing collector bindings/session rules. Measure the original complete Space::status region, not instrumented phase code, and keep semantic verification, setup and destruction outside it. Freeze source/build/loaded-library identities, retain separate sessions and use the existing nine/15-pair, variance, symmetric escalation and repeat rules.
- Inspect the complete generated callers and verify layout/copy contracts; retain targeted evidence only. Historical failures and task035's NOT READY gate are not relabeled by this repair.

## Result

Repair long-long two-word support enumeration in the archived experiment; retain baseline integer implementation and all current-control nonpasses.

Validation:

- Independent verifier PASS at W8add703c17c13792, with unchanged final snapshot. Recomputed 72 sessions and 42 decisions; all 21 baseline checks PASS, including 16 DomEq cases, both wide traversals and three queens settings. D-two-ll/current PASS ratio 0.8360559432191013, nine stable faster pairs. Fresh 298 correctness/semantic executions, assertions/ASan/UBSan, matching loaded libraries, 64/24/24 layout, exact 1297-file reconstruction and 1983 byte-identical historical files. Other current comparisons remain 11 PASS, nine INCONCLUSIVE and one D-two-int FAIL at 1.438225083956704. No adoption, qualification or B069 retry; task035 remains gated.
