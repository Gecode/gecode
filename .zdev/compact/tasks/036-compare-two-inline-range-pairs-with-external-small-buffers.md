+++
schema_version = 1
id = "compact-036"
key = "compare-inline-range-pairs"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-033"]
+++
# Compare two inline range pairs with external small buffers

## Outcome

A complete small-domain prototype determines whether two inline pairs remove enough allocation and clone work to improve real workloads.

## Context

The current bounds mode is inline, but the first split allocates two external pairs. The September 11 review found frequent two-range calls and roughly three-to-four-range sparse clones. In gecode/int/var-imp.hpp, pointer/count/capacity occupy 16 bytes, equal to two complete pairs; a union and rearranged mode/count fields may preserve the recorded 64-byte footprint. This is a layout hypothesis, not a verified implementation. A pointer cursor could still traverse complete inline or external pairs after initialization.

## Boundaries

- Build one disposable two-inline-pair variant over complete canonical ranges, with larger domains using contiguous Space-owned storage. Preserve authoritative outer bounds and allocation-free bounds. Do not add a generic small-vector container.
- Prove actual layout and alignment before extending the prototype. If it cannot preserve the object footprint on the measured ABI without disproportionate complexity, record rejection rather than quietly enlarge every variable.
- Cover scalar and all iterator families, forward/backward/value iteration, construction, cloning, assignment and two-to-three-range spill. Measure mode-dispatch and transition costs, not just saved malloc-like calls.
- Keep the current representation as the control; do not combine bitmap, gap encoding, new clone policy or head-window changes in this comparison.

## Done when

- [x] Record compiler layout and storage accounting for bounds, two inline pairs and external shapes; validate non-sharing clones and initialized storage extents.
- [x] Compare measured short lifetimes, repeated splits/collapse, first update after cloning, dependent tells and wide scans, plus Alpha/black-hole and bounds controls across restoration settings.
- [x] Produce a supported retain/reject recommendation with residual XOR costs and concrete integration notes covering union lifetime, mode tests, spill/free and iterator initialization.
- [x] Leave production unchanged and remove disposable code after recording reproducible design and measurements. No mode is accepted solely because it saves allocations.

## Validation

- Run disposable differential domain/event/delta/alias checks and existing focused domain, consumer and clone/fault checks for the prototype.
- No maintained tests are expected before adoption; integration owns complete regression validation and any narrowly missing semantic tests.

## Result

Rejected the ABI-valid two-inline-RangePair representation after complete disposable semantic, fault, fixed-work, iterator, model, and memory comparisons showed stable targeted regressions despite allocation savings.

Validation:

- Independent verifier extracted and replayed all embedded prototype, instrumentation, fault, differential, iterator, hand-trace, and analysis sources against clean HEAD.
- Current and candidate matched across focused domain/consumer tests, candidate-specific fault checks, proportional sanitizer checks, 37 differential checkpoints, 108 model processes, and all 60 iterator pairs.
- All 27 reified black-hole instruction pairs favored current; median candidate/current instruction ratios were 1.00879, 1.01206, and 1.01151, with material fixed-work and nondependent two-range iterator regressions.
- Verified report .zdev/compact/background/compact-036-investigation-report.md has SHA-256 279ee867ca8e622802f41ab363583029845c8e5074d288f2c0e226210d8e20c5 and is indexed from the area brief.
