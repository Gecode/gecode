+++
schema_version = 1
id = "compact-word-069"
key = "attribute-complete-consumers"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-059"]
+++
# Refresh complete-consumer and operation-population attribution

## Outcome

A small current-candidate attribution report identifies which representation costs survive in complete DomEq, Element and the known model regressions, without confusing operation counts with time shares.

## Context

Read task040's census, task049 logical counts, task051 construction study, task054–057 complete-caller findings and the current brief. The old nine-model census found extra aligned128 opportunities in queens (12831/16714 calls, including many no-ops) but none in the other eight models. B140 kakuro/decompose had heavy DomEq work without pair allocation; B164 gcc was mostly bounds/no-op work. These are leads, not measurements of the final candidate. P0802 at restoration8/2 had matching work (484 nodes,232 failures,109491 propagations) and an unresolved regression. Linear::SupportSet is not Element's linked support structure. Read gecode/int/linear/int-dom.hpp and gecode/int/element/int.hpp separately.

## Boundaries

- Use existing diagnostic counters and actual generated callers; extend instrumentation only for a named missing discriminating count. No new profiler framework, full model census or unrelated propagator redesign.
- Use untimed/counting runs before admission; if hardware sampling or timing is unavailable, state that time shares remain unknown. Do not derive wall-time causality from static body size or counts.
- Keep fixed model variants, restoration distances, search and compiler settings; instrumented binaries are not performance-decision binaries.

## Done when

- [x] For complete int/long-long DomEq, distinguish reset/seek/advance, no-cutoff resets, support marking, rank-bitset allocation/clearing, result extraction and dependent tells across bounds/one-word/two-word/external shapes.
- [x] For P0802, B140 and B164 plus queens and a high-volume qcp control, establish actual represented shapes and operation populations, changed versus no-op calls, and construction/clone/mutation contributions using the existing manifest. Resolve aliases to exact model arguments before running.
- [x] Inspect complete DomEq and Element caller bodies for surviving mode dispatch, frame/spill changes, division, vectorization and mask/range conversion. Do not attribute Element costs to Linear::SupportSet.
- [x] Identify whether two-word rank support allocation/conversion is material enough in executed work to justify experiment-two-word-support; state yes/no/unknown with the evidence and uncertainty.
- [x] Report whether P0802's issue is plausibly construction/restoration, mutation, propagation or still unresolved, and provide at most one next discriminating experiment for any unresolved mechanism.

## Validation

- Compare complete solution/search counters against the retained baseline/control records; rerun small semantic checks when instrumenting code.
- Check counters are active and exclude construction/cloning from isolated mutation counts; keep native/process clocks and logical counts distinct.
- No new permanent tests expected; verify instrumentation does not alter modes, values, search or allocation policy.

## Result

Completed the fixed five-model task052-candidate counting study and complete DomEq/Element caller analysis. Queens executes 12831 two-word owner calls but none of the selected models uses two-word Linear::SupportSet work; this panel does not justify that prototype. P0802 attribution and all time shares remain unresolved. Retained the unique current-control input after one reviewed artifact-only correction.

Validation:

- Independent full review and focused recheck PASS bound to Wa8746677d6ba4a24; final canonical snapshot equal. All 10 model launches and 6 focused checks completed, zero retries/failures/timeouts. Four 48-case DomEq matrices and two 2304-case rank probes pass with active all-mode/int/LL counter controls and clean halting ASan/UBSan diagnostics.
- All five complete solutions and seven search counters match retained candidate/control records; P0802 retains 484 nodes, 232 failures and 109491 propagations. Counter lifetimes/outcomes/phases reconcile; compiled producer closure, actual loaded libraries, source/configuration hashes, 1297-file baseline and 64/24-byte layouts verified; no sibling experimental patches applied.
- Complete uninstrumented DomEq and selected Element bodies inspected; counts and static frames are not time shares. All substantial work serial at verified nice 15, necessary single-job builds only, frozen counting/watchdog limits honored. No timings, benchmarks, hardware sampling, full suite, B069, qualification or adoption. Task052/task058 remain NOT READY.
- Ruff/ty/format checks pass with two inherited allocator analyzer warnings retained. Current-control record durably retained byte-identical at SHA256 f49dcfb7a863488609670c78e5e7165669ffd4b0450df7c706303f1f187190c0; correction/recheck launched no builds or solver workloads. Raw semantic output and unified-patch whitespace preserved.
