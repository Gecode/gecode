+++
schema_version = 1
id = "compact-026"
key = "buffer-dependent-small-results"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-019"]
+++
# Buffer small dependent tell results before allocating

## Outcome

Dependent narrow/inter/minus tells with small complete results use bounded automatic storage while keeping the source domain readable, and larger results spill safely into adoptable final storage.

## Context

Dependent narrow_ranges in gecode/int/var-imp/int.hpp allocates on its first changed output even when only one range remains. Dependent inter and minus compose their iterators through this path. Reuse the ownership/completion work from compact-019 and use compact-024 shape evidence; depends=true permits an input iterator to reread the old domain until it is exhausted.

## Boundaries

- Keep the existing unchanged-prefix handling and consumption order. Use a small per-call complete-result buffer, not a full-source snapshot or shared static storage. Select its size from measured shapes and bounded stack cost; no new container abstraction or deferred patch-log mechanism.
- On local overflow, allocate Space-owned final storage, retain the required unchanged prefix/output, and continue consuming the input without mutating old source storage. At completion adopt allocated output directly; use inline bounds for one-range results. Do not copy an allocated complete result back.
- Preserve caller and view alias contracts, including MinusView materialization and its independent forwarding. Do not remove wrapper materialization simply because the domain writer now has local buffering.
- Keep sorted canonical ranges, narrow_v intersection semantics, exact events/deltas, exact-live clone policy, and current growth policy. Make no live-shrink policy change here.

## Done when

- [x] Changed dependent results fitting the local buffer require no auxiliary result allocation when existing final capacity suffices; a one-range result uses inline bounds without temporary allocation. Unchanged results retain their no-allocation/no-write behavior.
- [x] Local overflow and larger changed results stream once into allocated final storage and adopt it without complete-result copy-back; old-domain observations remain valid through input exhaustion.
- [x] Focused public cases cover one-range results, local overflow with early/late changes, input rereading the same variable, empty results, exact events/deltas, order, and source/clone independence. Add only missing semantic coverage; buffer-size boundaries and allocation counts stay in disposable probes.
- [x] Disposable measurements report stack cost, allocation/copy reductions and common-path instructions for observed small and large dependent shapes. Relevant view/propagator controls retain identical semantics.

## Validation

- Run assertion-enabled dependent iterator, view, domain and affected consumer tests, plus applicable allocation/clone fault checks.
- Run bounded alias/differential and allocation-count probes and the relevant model controls; remove diagnostics and leave broad final acceptance to compact-015.

## Result

Buffered dependent tell results in a two-pair local array, reusing existing compact-domain capacity for small results and spilling once to a Space-owned buffer for direct adoption.

Validation:

- Independent verifier passed against immutable snapshot Wf0571a5e9926ec5f; coordinator comparison equal=true.
- Six-family 6,000-trial parent/candidate differential matched events, domains, iterator state, and clones with checksum 13289307915256649207.
- Shape accounting confirmed 16-byte local storage, zero allocation for singleton and two-range results, and one directly adopted allocation for late overflow.
- Fault injection covered initial spill and later reallocation; source and clone remained valid and retry succeeded.
- Five-sample retired-instruction medians were +0.22% for small dependent tells and -0.61% for overflow tells.
- All 15 control rows matched the immediate parent in search results; the three four-propagation XOR differences predate compact-026.
- Debug Basic repeated five times, targeted Dom, affected consumers, rebuild, and git diff --check passed.
