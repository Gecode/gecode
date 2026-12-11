+++
schema_version = 1
id = "compact-word-032"
key = "bounded-clone-headroom"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-029"]
+++
# Choose small clone headroom from complete domain lifetimes

## Outcome

A measured clone-capacity policy reduces useful first-growth cliffs without giving every clone excessive spare memory.

## Context

Task028 M017 is 3.944x XOR for isolated growth from 64 to 65 ranges, but M016 complete clone-and-grow is about 0.326x. The clone constructor allocates exactly live count; nq_sparse already copies directly around insertion when it grows. Spare capacity still leaves suffix movement for an early split. Read compact-004/034 and their retained results before repeating headroom experiments. The updated brief explicitly allows bounded child clone slack.

## Boundaries

- No blanket 1.5x reservation on every clone without measured justification, initialization of unused entries, copy-on-write, new allocator or eager shrinking. Exact-live remains the control, not a required experimental outcome.

## Done when

- [x] Compare exact-live with live+1, then at most one capped proportional policy selected from measured split counts and sizes. Specify the formula before timing; derive capacity from live count rather than inheriting source slack. Copy only initialized live pairs and retain 1.5x working growth and strictly-below-25% contraction.
- [x] Measure clones never changed, endpoint-only/pruned clones, one split and repeated splits at front/middle/tail, including two-range, medium and large external domains and word/bounds controls. Report clone time, isolated update time and full lifetimes separately, including no-growth populations.
- [x] Account for requested capacity bytes, copied bytes, live count, Space high-water and shared allocator effects. Selected clone capacity must fit the existing XOR byte limits, including at least 25% savings for medium/high fragmentation. Demonstrate actual lifetime separation rather than grouping reused addresses as the same clone.
- [x] Retain the best justified simple candidate or exact-live with a quantified negative result. State whether slack removes allocation only or also reduces copying in each measured path; preserve the result for the combined experiment.

## Validation

- Reuse structural/clone-independence and allocation-failure probes, updating disposable expectations for headroom. Check partial-clone failure and first allocation beyond slack, and reuse existing public domain tests.
- Compare isolated operations and diagnosed clone-heavy models at 1/1 and 32/33. No new permanent capacity-policy tests unless an ownership defect lacks coverage.

## Result

Retained exact-live clone capacity after lifetime census and matched policy experiments found no reproducible complete-lifetime benefit from one spare pair.

Validation:

- Owner-finalized monotonic-ID census balanced births/finalizations and retained per-run cohort evidence despite address reuse
- Exact pair allocation/copy and shared cache/heap instrumentation accounted intermediate growth paths, Space high-water, and no-growth costs
- C1 reduced forced first-growth cost but increased clone bytes and showed no reproducible clone-heavy model win; census excluded C2
- Int::Basic, Int::Dom, structural clone-independence, ASan/UBSan, and partial/within-slack/beyond-slack fault checks passed
- Fresh independent verifier passed unchanged snapshot Wc4253b73082f61c2 with no findings
