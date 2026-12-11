+++
schema_version = 1
id = "compact-word-020"
key = "investigate-admission-model-tradeoff"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Explain aligned admission's model and memory tradeoff

## Outcome

Determine which observed representation, propagation or restoration costs explain aligned admission's black-hole advantage and quantify its model-level memory cost, or bound what remains unexplained.

## Context

Read misc/compact-inline-word/task017/README.md, audit.md and reconstruction patches. Aligned beats repaired arbitrary admission by 10.5–15.2% on black-hole 0 but still trails pairs at 1/1 and 8/2. Alpha overlaps between policies. The constructor corpus admits 20 versus 56 words and uses 184 versus 112 construction/clone pair requests; these are fixture totals, not model memory. Historical fragmented/long-run DomEq fixtures cross alignment boundaries and use external storage under aligned. No whole-model peak allocation was measured. Use the frozen task017 policies to isolate admission from later fallback changes.

## Boundaries

- Research only: preserve aligned as the experimental production policy and leave source unchanged. No third admission policy, allocated multiword design, array preparation work or adoption decision.
- Reuse existing model runners and temporary instrumentation. Limit model scope to Alpha 1/1 and positional black-hole 0 at 1/1, 8/2 and 32/33; do not turn noisy transition microtimings into a repeat campaign.

## Done when

- [x] Reconstruct the two task017 policies and pinned pair control with matching build inputs; verify matching solutions and search statistics before comparing work.
- [x] Measure actual mode populations, transitions, pair allocation/capacity demand and clone/recomputation work at a few defined lifecycle points. Relate those observations to complete consumer/propagator work without inferring modes from fixture labels.
- [x] Report model peak RSS/footprint where available and domain/Space allocation measurements separately. Keep raw process peaks unnormalized, distinguish cumulative requests from live/high-water storage, and state unavailable measurements explicitly.
- [x] Use a bounded uninstrumented replay to confirm the direction on this host, keeping instrumentation outside timing. Explain which evidence supports a mechanism and which is only correlation; report inconclusive attribution honestly.
- [x] Retain a concise source-backed report that recommends keeping aligned or reopening a specific admission question, names the remaining 1/1 and 8/2 pair regressions, and supplies the next discriminating test only where justified.

## Validation

- Reuse task017 reconstruction, admission and semantic preflights as applicable. Verify instrumented and uninstrumented searches have identical solutions/statistics and that counters account consistently for the measured work. No new permanent tests are expected.
- Run timed jobs sequentially in two reversed rounds using the existing bounded native runner; allow at most one targeted repeat. Use the compact brief's structural-memory definitions without claiming this bounded diagnostic passes full acceptance.

## History

### Previous completion

Kept aligned admission as the experimental policy after a bounded model-work and memory study found 10.1-15.7% black-hole median gains over repaired arbitrary admission, tied to reduced negative-word seek work while preserving unresolved pair regressions and acceptance limits.

Validation:

- Independent verifier PASS against snapshot W4ee7694a4c184c9b; post-verification comparison equal.
- 188 selected tests and applicable semantic probes passed for all three variants; instrumented and uninstrumented solutions and seven search statistics matched.
- Retained checks covered 120 timing rows, 12 diagnostic searches, 24 process-memory observations, counter identities, memory distinctions, build provenance, and unchanged production source.

## Result

Kept aligned admission as the experimental policy after a bounded model-work and memory study found 10.1-15.7% black-hole median gains over repaired arbitrary admission, tied to reduced negative-word seek work while preserving unresolved pair regressions and acceptance limits.

Validation:

- Fresh independent verifier PASS against corrected snapshot W274cacf1f816914c; post-verification comparison equal.
- 188 selected tests and applicable semantic probes passed for all three variants; instrumented and uninstrumented solutions and seven search statistics matched.
- Retained checks covered 120 timing rows, 12 diagnostic searches, 24 process-memory observations, counter identities, memory distinctions, build provenance, patch round trips, all staged additions, and unchanged production source.
