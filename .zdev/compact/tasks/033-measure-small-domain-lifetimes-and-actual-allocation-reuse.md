+++
schema_version = 1
id = "compact-033"
key = "measure-domain-lifetimes"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Measure small-domain lifetimes and actual allocation reuse

## Outcome

A bounded current cost account supplies the missing workload distributions and allocator evidence needed to choose domain storage and metadata.

## Context

compact-028 supplies reusable measurement methods but does not settle the new questions. Its Alpha 32/33 run recorded 112691 splits among 231719 nq calls and 77.3% bounds/two-range shapes among counted scalar calls. Clone allocation bytes imply 3.10 sparse ranges on average for Alpha and 3.94 for reified black-hole. Its clone-address registry lacks destruction cleanup, and a later range-count increase need not allocate after intervening pruning. In kernel/core.hpp and memory/manager.hpp, ordinary Space::alloc bump-allocates while free returns blocks to pools consumed by fl_alloc; old XOR mutation nodes used that reusable path.

## Boundaries

- Extend disposable diagnostics only for the unresolved distributions; reuse compact-028/016 methods and retained artifacts rather than recreate a benchmark framework or rerun the full matrix.
- Separate successful changes, failed tells and no-ops. Distinguish scalar/iterator calls, range-count shape, span, mutation position, removed/surviving ranges, and live/clone populations from call-weighted counts.
- Track actual capacity and allocation at first post-clone updates, with Space/variable lifetime handling that excludes reused-address false matches. Measure size/range/assigned query demand only where it will inform metadata choices.
- Separate requested live capacity, cumulative bump bytes, bytes actually reused by each allocation path, refills and Space high-water from RSS. Sample or restrict instrumentation when exhaustive tracing is too expensive; do not retain raw traces.

## Done when

- [x] Produce concise tables for Alpha and reified black-hole at 1/1, 8/2 and 32/33, plus relevant existing bounds/large-domain controls; identify which expensive mechanisms have meaningful model weight.
- [x] Record small-domain lifetimes, two-to-three-range transitions, clone ranges that actually force allocation, and front versus middle/tail mutation histories. Include span eligibility for a one-word bitmap.
- [x] Check counter arithmetic using small hand-computable traces, including destroyed/reused Spaces, prune-then-split, and failure. State sampling limits and unmeasured cases.
- [x] Supply representative operation histories and reproducible commands for the following tasks in the Result or readable indexed investigation notes. Record source/build identity and semantics, without making later work depend on temporary paths.

## Validation

- No new maintained tests or production changes are expected. Check hand traces and existing focused semantic controls.
- Use uninstrumented binaries for timing, with no concurrent compilation/profiling. Optional hardware events can refine attribution; absence does not block the cost account and does not establish cache misses.

## Result

Measured small-domain lifetimes, shape/span distributions, clone-growth allocation, and actual Space allocation/reuse behavior for Alpha and reified black-hole; retained the full verified report and reconstructible instrumentation under .zdev/compact/background/.

Validation:

- Independent verifier audited returned-ModEvent outcome classification for all scalar and iterator wrappers, direct RangePair allocation attribution, and hand-computable failure/allocation/reused-address traces.
- All six Alpha and reified black-hole runs matched retained semantic tuples at 1/1, 8/2, and 32/33; all ten focused Int::Dom controls passed.
- Verified report .zdev/compact/background/compact-033-measurement-report.md has SHA-256 5edcf20a6c30a205640dc081223a61a0ddeebbd46e3bf11f8cf5611d8b9c0422.
- Verified reconstruction patch .zdev/compact/background/compact-033-instrumentation.patch has SHA-256 9a9dfec2c87eeaf031ee13ba1935340713006de1e1af54dd1b7394fff5113cbd and applies cleanly to recorded HEAD 5b644abc45e8e218790e4b09a64afe66c76083ef.
