+++
schema_version = 1
id = "compact-044"
key = "compare-cheaper-inline-bitsets"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-041", "compact-042"]
+++
# Compare inline word domains with direct updates and cached runs

## Outcome

A complete disposable inline-word candidate determines whether removing known construction, scalar-update and iterator overhead makes allocation-free small domains a supported alternative.

## Context

compact-040 retained a 64-byte domain and 16-byte range cursor but still allocated pairs on first bounds split, buffered IntSet prefixes, used general recount/rescan commits for scalar nq, and decoded endpoints in accessors. The [aligned-bitset plan](../background/bitset-alternatives-plan.md) proposes materially different direct paths. Start with a single aligned uint64_t word and signed aligned base; both bounds must occupy the same word. This differs from arbitrary-base span<=64 eligibility, so compare populations explicitly. The allocated candidate is a separate experiment, not a prerequisite.

## Boundaries

- Use bounds, inline word and existing pair fallback only. No allocated multiword mode or generic container. Keep the 64-byte domain, allocation-free bounds, cached size, authoritative bounds and complete public event/delta/ordering/clone contracts.
- Use the prerequisite hot-path findings for mode organization and cached cursors. Preserve current 16-byte range cursors where the measured layout supports it; the brief permits comparing 24 bytes, but any later retention belongs to integration with explicit consumer evidence.
- Start with aligned one-word eligibility and cheap low-six-bit addressing. Investigate arbitrary-base span-64 coverage only if the demand report warrants it; distinguish extra eligible domains from lower operation overhead.
- Preserve dependent-input visibility and all six tell-family contracts. Generic unknown-length input may need bounded scratch/fallback; IntSet construction must use its already known metadata instead of speculative prefix buffering.
- Keep experiments and probes disposable, production and maintained tests unchanged. Retain only concise indexed background/cheaper-inline-bitset-result.md with reconstructible algorithms/layout, measurements, unresolved costs and a candidate/reject disposition. Do not reintroduce compact-040 and call its previous negative result completion.

## Done when

- [x] Implement the complete domain surface: constructors and clone, all queries, forward/backward range/value iterators, all scalar tells, and all six range/value tell families with both dependency settings.
- [x] Eligible IntSet construction forms the word directly after one metadata eligibility check; wide IntSet input retains the original pair-copy loop. The first eligible interior bounds split directly creates the word without allocating or writing pairs, and word clones copy by value.
- [x] In word mode, a known-present interior nq clears one bit, decrements cached size and sends the exact scalar delta/event with no popcount, endpoint scan or general classification. A hole returns before stores. Endpoint deletion scans only its changed end, handles assignment, and uses size-versus-width for bounds collapse.
- [x] lq/gq count only necessary removed/result bits and scan the affected endpoint; eq tests membership and commits assignment directly. Bulk mask updates return before recounting/stores when unchanged, and otherwise repair cardinality/endpoints once after preserving input dependence.
- [x] Cache each run once at iterator initialization/increment; accessors do not repeat bit scans or reload owner mode. Keep pair-only internal loops direct. Compare actual consumers and value iteration over long runs, not just a synthetic endpoint sum.
- [x] Use efficient population count, leading/trailing-zero and mask operations with verified code generation; compare median rank selection/regret algorithms only according to measured query demand. Guard zero scans, full-word masks, negative/limit bases and word boundaries.
- [x] Measure all fixed-work families including first split, split/collapse, no-op nq, short/long runs, clones and external unchanged paths, then fresh targeted models/restoration settings matching the allocated candidate. Document measured reorganization of each residual cost and numerical comparison with current compact and XOR.
- [x] Record supported candidate or explicit rejection under the same experiment screen: targeted instruction saving of at least 10% with credible wall-time support, no systematic bounds regression and no credible targeted-model loss above 5% versus current compact. Full-domain semantics and qualified measurements, not allocation removal alone, justify the disposition; remaining XOR debt stays visible.

## Validation

- Reuse current/pinned-XOR fixed-work and targeted-model comparisons, exact solution/search checks, and the brief's alternating 9-to-15/stability rules; no full 303-row campaign here.
- Run the existing focused integer/consumer, differential, assertion and sanitizer checks for all operations, aligned and arbitrary-base distinctions, zero/full words, signed limits, ordering, aliases and exact deltas.
- Use disposable failpoints to prove eligible construction/first split/update/clone allocate no auxiliary storage, while wider replacement and pair clone/growth retain correct ownership/failure behavior.
- Independently verify final source organization, code generation, measurements/disposition and unchanged production.

## Result

Rejected the complete aligned inline-word candidate after semantic, fault, code-generation, fixed-work, and targeted-model qualification.

Validation:

- Independent verifier passed at snapshot We88be4eee008601e.
- Differential and ASan/UBSan outputs matched current; focused integer and allocation-fault suites passed.
- All required fixed/tell/model families and exact three-side identities were verified; no 303-row campaign ran.
