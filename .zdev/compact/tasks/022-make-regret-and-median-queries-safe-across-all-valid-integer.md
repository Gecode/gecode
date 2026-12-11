+++
schema_version = 1
id = "compact-022"
key = "full-width-domain-queries"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-013"]
+++
# Make regret and median queries safe across all valid integers

## Outcome

Regret and median queries return the correct mathematical result without signed overflow anywhere within Int::Limits.

## Context

Current regret_min/max in gecode/int/var-imp/int.hpp cast signed endpoint differences only after subtraction; the baseline cast each endpoint before subtracting. A valid two-singleton domain at Int::Limits::min and max reproduces UBSan overflow. The range case of med in int.cpp also overflows min()+max() near either limit; that defect is inherited from the pinned baseline, not introduced by compact storage. SparseQueries in test/int/basic.cpp is the focused public test seam.

## Boundaries

- Restore unsigned endpoint subtraction for both regrets. For range median, use safe unsigned distance or widened arithmetic while preserving the lower-median convention and negative rounding.
- Keep sparse median's ordinal meaning, the public API, cached cardinality and layout unchanged; do not widen all domain fields or redesign integer arithmetic.
- Wait for compact-013 to finish its current user-owned edits in int.cpp/basic.cpp before changing these overlapping files. This dependency resolves current file ownership; the query defects are already present in compact-012.

## Done when

- [x] Focused public tests cover both regrets on the two extreme singleton values, a wide-gap sparse domain and ordinary bounds/assigned cases. Expected widths are computed without overflow.
- [x] Range median tests cover a positive interval near Limits::max, a negative interval near Limits::min, a range spanning both limits, and odd/even negative midpoints; results remain inside the domain and match the lower median.
- [x] The new regret regression fails on the audited compact code while the original baseline passes it. The median regression identifies the inherited failure separately. Both pass after the correction.
- [x] An appropriately instrumented UBSan build of the affected library and test caller reports no overflow on the new cases; optimized query controls show no material performance regression.

## Validation

- Run the focused Basic query checks with assertions and UBSan, instrumenting int.cpp as well as inline callers.
- Run Int::Basic, Int::Dom and Int::Rel on the corrected Release build and existing median/regret branch selections.
- Use a bounded disposable query comparison; no permanent benchmark or private-layout test is expected.

## Result

Made regret and range-median queries overflow-safe throughout Int::Limits while preserving lower-median semantics, sparse ordinal behavior, API, cardinality, and layout.

Validation:

- Independent verifier passed snapshot W7dc83172f2292ff2; coordinator comparison returned equal=true.
- Three-way probes reproduced the compact pre-fix regret UBSan overflow and inherited pinned-baseline median failure; corrected inline and int.cpp paths passed fully instrumented UBSan runs.
- Release Int::Basic, Int::Dom, Int::Rel, and dense/sparse/large branch selections passed.
- Eight alternating 50-million-query samples had identical checksums and a 1.000 user-time ratio.
