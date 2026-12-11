+++
schema_version = 1
id = "compact-034"
key = "compare-buffer-reuse-and-clone-policy"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-033"]
+++
# Compare small-buffer reuse and restoration capacity policies

## Outcome

Measured allocation histories determine whether existing free lists and a bounded clone/shrink policy change improve compact domains.

## Context

Space::alloc<RangePair> reaches the bump allocator and cannot directly reuse buffers returned by Space::free. XOR mutation new(home) used fl_alloc<16>. Default 64-bit free-list classes include 16 and 24 bytes, matching capacities two and three; a cold refill allocates eight cells and may consume slack needed elsewhere. Exact-live clones immediately followed by a split must grow. A 64-range clone plus its first growth requests 512+768 compact bytes versus 1024 bytes plus a logical 16-byte XOR node, excluding refill effects: this is traffic, not RSS. compact-004/020 policy results remain controls, not proof against these new mechanisms.

## Boundaries

- Investigation with disposable variants; production adoption belongs to the integration task. Use existing Space allocation facilities, not a new general allocator, heap ownership or shared buffers.
- Compare existing free-list allocation for capacities two/three with raw allocation, guarding configured size classes and alignment. Measure cold refill, steady reuse, competition with other free-list users, and all corresponding free/grow/clone paths.
- Using reliable lifetime counts, test at most one spare pair per sparse clone against exact-live capacity. Copy only live elements; extra capacity need not be initialized or copied.
- Compare the current strictly-below-25% contraction policy with retaining capacity until cloning only where actual shrink/replay costs justify the experiment. Keep 1.5-times working growth, immediate bounds collapse and no eager compaction. Test changes separately before considering their interaction.

## Done when

- [x] Report allocation/refill/reuse/high-water and instruction/runtime differences for the measured histories and model restoration controls, including bounds-only and clone/read controls.
- [x] Quantify how many allocations clone headroom actually avoids, its added bytes per clone, and whether shrink returns bytes used before Space destruction.
- [x] Record a concrete recommendation or retain the current policies with reasons. Explain any departure from the structural memory gate; do not silently waive or redefine it.
- [x] Leave production unchanged and record sufficient allocation/free rules, conditions, results and commands to reproduce a recommended variant.

## Validation

- Use disposable semantic/clone comparisons and affected existing allocation/fault checks for variants. No new maintained tests are expected for this investigation.
- Measure cold and warm paths separately and compare both current compact and XOR. Do not infer locality or RSS savings from reachable free lists alone.

## Result

Compared small free-list allocation, one-spare clone headroom, and clone-only contraction variants; retained raw Space allocation, exact-live clone capacity, and strictly-below-25% contraction.

Validation:

- Independent verifier reproduced free-list instruction regressions of 11.35% for Alpha and 3.79% for reified black-hole; spare and no-shrink variants had no at-least-3% win.
- Actual free-list fault suite passed; spare-aware disposable fault control proved allocation-free 2-to-3 headroom and safe recoverable 3-to-4 allocation failure.
- All variants passed focused Int::Dom semantics and clone/read checksum controls; structural per-domain memory accounting remained explicit.
- Verified report and seven reconstruction artifacts are retained under .zdev/compact/background/compact-034-*; shared instrumentation references compact-033-instrumentation.patch.
