+++
schema_version = 1
id = "compact-041"
key = "measure-aligned-bitset-demand"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Measure the workload that aligned bitset domains must serve

## Outcome

A bounded measurement report identifies the aligned word counts, query and iterator demand, and mutation histories needed to judge the two bitset alternatives against current compact and XOR.

## Context

The September 14 brief and [aligned-bitset plan](../background/bitset-alternatives-plan.md) prioritize a traditional allocated bitset with one to four ordered 64-bit words, and a separate cheaper inline word. compact-033 measured spans and scalar outcomes but not metadata-query demand or the cost of repeated iterator accessors. compact-037/040 rejected particular inline organizations; compact-015 finished under a performance waiver. Extend the existing disposable measurement tools only for these missing facts. Start at IntVarImp queries/tells and IntVarImpFwd/Bwd in gecode/int/var-imp.hpp and var-imp/int.hpp, using the existing model and differential runners.

## Boundaries

- Measurement only: leave production and maintained tests unchanged. Reuse compact-028/033/040 methods and the completed compact-015 baseline; do not repeat the full 303-row campaign or create a new framework.
- Distinguish cardinality N, inclusive span S, run count R, and aligned covering word count W. Compute negative-value alignment correctly; S<=64 does not imply W=1.
- Separate call-weighted demand from live/clone populations, changed/no-op/failed tells, and construction/clone/first-update histories. Keep instrumentation out of timed builds and avoid address-reuse lifetime errors.
- Retain a concise report under background/aligned-bitset-demand.md, indexed from brief.md. Record source/build identities and reconstruction instructions without retaining raw dumps, source copies or temporary prototypes. No new maintained tests are expected.

## Done when

- [x] Measure Alpha and reified black-hole at 1/1, 8/2 and 32/33 plus existing bounds-heavy and wide-range controls. Report W=1,2,3-4,5-8,>8 and R distributions at relevant calls, initial creation and cloning; distinguish aligned one-word eligibility from arbitrary-base span-64 eligibility.
- [x] Measure missing demand for size/range/assigned/membership/median/regret and forward/backward range/value iteration, including repeated min/max/width accessor use per emitted range. State instrumentation limitations and avoid treating changed compiler behavior as real workload demand.
- [x] Quantify no-op tells, internal versus endpoint deletions, first bounds splits, threshold crossings, and split/collapse or clone-first-update histories sufficient to choose representative cost probes. Reuse existing trustworthy counts instead of collecting them again.
- [x] Identify a small fixed-work matrix spanning aligned boundaries, few long runs, alternating bits, zero interior words and cross-word runs. Map previous compact/XOR deficits and waived model rows to the candidate checks, with exact baseline/source and model identities.
- [x] The report recommends the initial four-word experiment and identifies whether two/eight words, arbitrary-base inline coverage or an optional R admission guard merit investigation; unsupported ideas remain explicitly unmeasured.

## Validation

- Check counters against small hand-computable histories, including negative values, [63,126], [-1,0], clone/destruction and address reuse.
- Confirm exact model solution/search equivalence and run focused existing Int::Basic/Int::Dom checks for instrumented builds.
- Independently review the report against counters and source; verify production and maintained tests remain byte-identical.

## Result

Measured aligned word/run populations, query and iterator demand, and mutation/restoration histories; retained a reproducible report recommending the initial four-word experiment.

Validation:

- Hand-computable alignment, negative-value, clone/destruction, and address-reuse counter cases checked.
- Alpha and reified black-hole solution/search equivalence confirmed at 1/1, 8/2, and 32/33.
- Focused instrumented Int::Basic and Int::Dom checks passed.
- Independent verifier passed; production sources and maintained tests remain byte-identical.
