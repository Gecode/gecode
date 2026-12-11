+++
schema_version = 1
id = "compact-030"
key = "reduce-iterator-consumer-work"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-028"]
+++
# Reduce measured iterator and consumer overhead without losing wide-range speed

## Outcome

Hot consumers and iterator tells perform only the domain work they require, with cheap small-domain execution and efficient long contiguous scans.

## Context

Commit 6dfa15fd2f already changed Element and domain-linear consumers to produce trusted supported ranges directly through narrow_r, avoiding redundant intersection/difference. The generic independent writers now have bounded rescue/direct adoption and aligned no-write paths from compact-019/025; dependent small results use compact-026 buffering. Do not repeat those fixes. In the September 7 endpoint-sum probe, a 1-range compact scan used about 28 instructions versus XOR's 18 with normal optimization, but 17 versus 18 when only vectorization was disabled; at 64 ranges normal compact scanning was much faster. The small-loop reversal is compiler/consumer behavior in that fixture, not proof that the pointer iterator is intrinsically slower. Source-level local[16] buffers and writer flags suggest possible register pressure, but their current hotness and emitted spill cost remain unproved.

## Boundaries

- Use the new current profile to select one or two genuinely hot consumer/tell paths, starting with gecode/int/element/int.hpp, gecode/int/linear/int-dom.hpp, iterator adapters and gecode/int/var-imp/int.hpp. Audit subset and alias guarantees before changing operation families. Preserve deliberate narrow_v intersection semantics and view materialization where required.
- For a demonstrated short-loop problem, inspect actual optimized consumer code and compare small/wide shapes with and without vectorization as a diagnostic control. Preserve long-range SIMD opportunities; do not globally disable vectorization or change iterator APIs based on the synthetic probe.
- If writer setup is hot, measure actual stack frames, spills, calls and branch/state paths before changing local buffer size, helper boundaries or loop phases. Investigate a small unchanged/aligned phase followed by the existing structural path without replaying a single-pass input. Preserve bounded rescue, alias safety and linear total movement. No general writer/container hierarchy.
- Do not expand rescue buffers merely to cover adversarial inputs, rewrite generic adapters wholesale, or add speculative backward-iterator tuning. Keep sorted order, exact events/deltas, allocation policy and clone independence.

## Done when

- [x] Record current path frequency and generated-code evidence for each chosen cause. Distinguish intrinsic cursor work, consuming-loop vectorization, redundant set operations, and generic mutation state; do not infer spills or cache misses from source complexity.
- [x] For each retained consumer simplification, prove the result is already a subset of the domain and preserve input order/consumption and depends behavior. For each retained writer/loop change, show reduced measured work on its common shape without losing correctness or material wide-range performance.
- [x] Existing domain/iterator/view/consumer tests pass; add only a missing semantic regression directly required by a retained change. Diagnostic small/large-loop tests and private-buffer checks remain disposable.
- [x] Compare immediate-parent and XOR instruction/runtime results on the selected consumers and representative controls. Retain only supported corrections; if no hot cause is confirmed, finish with a bounded checked diagnosis rather than manufacture an optimization.

## Validation

- Run focused assertion-enabled iterator, view, delta and affected propagator checks, disposable alias/differential cases, and affected fault tests for ownership changes; then complete integer tests for a retained implementation.
- Measure both small shapes and long scans with matched compiler flags and fixed semantic work. Separate microbenchmark gains from model results and remove temporary variants.

## Result

Completed a checked no-change diagnosis for iterator consumers: an aligned-prefix narrow_r refinement improved unchanged 64-range inputs but regressed one-range and early-divergence paths by about 5-6%, with no frame, call, or spill reduction. Existing Element/Linear rerouting and pointer iteration remain the supported implementation.

Validation:

- Independent verifier passed immutable clean snapshot W866c41450e6f63c4.
- Matched parent/candidate/XOR probes covered unchanged and first-divergence 1-, 2-, and 64-range shapes with identical checksums; optimized disassembly and vectorization controls supported no retained change.
- Focused assertion-enabled Int domain, Element, Linear, iterator/event/delta, and PairBuffer fault checks passed; no diagnostics or production/test changes remain.
