+++
schema_version = 1
id = "compact-042"
key = "compare-bitset-hot-paths"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Compare low-overhead bit operations and cached domain cursors

## Outcome

Disposable, production-shaped loop experiments determine which word operations, mode layouts and cached cursors can remove compact-040 overhead without taxing bounds and pair paths.

## Context

The [aligned-bitset plan](../background/bitset-alternatives-plan.md) identifies remaining source-level costs in the rejected compact-040 finalist: IntSet prefix buffering despite known bounds, pair allocation on the first eligible bounds split, general popcount/both-endpoint commits for scalar nq, and repeated endpoint decoding in accessors. The existing lowest-run clearing identity alone is not a new optimization. Current IntVarImp is 64 bytes and range cursors are 16 bytes. Use gecode/int/var-imp.hpp, var-imp/int.hpp/int.cpp, IntSet constant-time metadata, and Support::BitSetData only as algorithmic prior art.

## Boundaries

- Keep experiments disposable and leave production unchanged. This is a concrete operation/cursor investigation, not a new container, generic dispatcher, propagator rewrite, or a full domain-mode port.
- Use fixed uint64_t storage and a few C++17-compatible builtin helpers for population count and leading/trailing zeros. Inspect emitted code on available targets; do not assume one intrinsic is one instruction, add a CPU feature requirement, or infer cache misses/spills from source.
- Compare an allocated-mode nullable pointer preserving the bounds fast path with an inline mode layout. Preserve the domain footprint. The brief permits measuring a 24-byte cached multiword cursor against 16 bytes; no public iterator size change is adopted here.
- Measure direct pair-only traversal as well as generic public consumer loops. Do not force specialization throughout propagators, retain owner-pointer/mode reloads unnecessarily, or impose scratch buffers on unrelated hot paths.
- Retain a concise indexed background/bitset-hot-paths.md with chosen/rejected layouts, algorithms, generated-code and measurement conclusions sufficient for fresh implementation. No maintained tests, benchmark framework, raw dumps or prototype copies.

## Done when

- [x] Compare unchanged bounds/external query, tell-entry, construction and iterator loops with each candidate mode organization using matched current-compact and pinned-XOR controls. Separate dispatch/code-layout costs from useful bitset work.
- [x] Demonstrate IntSet one-time metadata eligibility followed by either the original pair-copy loop or direct mask construction, direct first-split word creation, and scalar interior deletion with only bit clear and size decrement before the established event/delta notification path. No scans or popcount on this known single-value case.
- [x] Compare caching each run at initialization/increment with compact-040 accessor-time decoding, in both directions and through actual min/max/width/range-to-value consumer patterns. Measure cursor size, instruction count and stack/register effects, including known-pair loops.
- [x] Give concrete word and multiword cursor layouts. If using the plan's packed 16-byte inline cursor, prove count/tag bounds and unsigned bit arithmetic; compare against a straightforward cached layout before accepting packing. Multiword traversal must skip zero words and join boundary-spanning runs in O(W+R).
- [x] Exercise masks, zero/full words, signed and Int::Limits alignment, [63,126], [-1,0], and offset/shift-64 boundaries. Distinguish helper preconditions from safely handled public inputs.
- [x] Record before/after fixed-work results and at least one measured reorganization of each material remaining overhead. A negative result states the specific residual mechanism; it cannot merely replay compact-040. Primitive checks are not presented as whole-domain/model performance.

## Validation

- Use optimized matched checksum-preserving consumer probes, alternating process order and the brief's credibility rules where deciding a performance difference.
- Inspect generated instructions for count/scan/mask operations and the actual bounds/pair hot paths; run disposable assertion/undefined-behavior checks for new cursor and mask arithmetic.
- Independently check loop algorithms, complete cursor state, results and clean production; carry unresolved tradeoffs into the candidate tasks.

## Result

Compared bitset hot-path organizations and retained supported direct construction, first-split, known-scalar, dispatch, and complete cursor guidance for later candidates.

Validation:

- Matched checksum-preserving current, pinned-XOR, nullable, and inline probes ran in alternating nine-pair sessions with credibility decisions recorded.
- Generated code, symbol sizes, stack frames, register pressure, and spills were inspected for construction, deletion, dispatch, and cursor consumers.
- The exact 40-byte cursor passed bidirectional canonical-oracle and UBSan boundary checks; incomplete smaller layouts were rejected.
- Independent verifier passed; production sources and maintained tests remain byte-identical and disposable artifacts were removed.
