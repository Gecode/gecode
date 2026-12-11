+++
schema_version = 1
id = "compact-003"
key = "pair-buffer"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-002"]
+++
# Replace the sparse domain with the native pair buffer

## Outcome

`IntVarImp` uses one coherent Gecode-native compact representation with null-pointer bounds mode, complete contiguous sparse range pairs, independent cloning, pointer iterators, direct scalar tells, and correct fallbacks for the remaining tell surface.

## Context

Replace the private XOR-linked `RangeList` implementation in `gecode/int/var-imp.hpp`, `gecode/int/var-imp/int.hpp`, and `gecode/int/var-imp/int.cpp`. The old prototype beginning at `5f762444eb` is algorithmic input, not a patch: current Gecode 7 uses a different base and the accepted design keeps inline authoritative bounds with a null external pointer. The ordering, narrowing, and unread-source failures fixed by prototype commit `2bceecd9ba` are required regression targets; see [the domain-storage review](../background/domain-storage-review.md).

## Boundaries

- Use a small private `RangePair` buffer over `Space::alloc`, `Space::realloc`, and `Space::free`; do not use `std::vector`, an allocator adapter, shared storage, heap ownership, trailing, copy-on-write, or `AP_DISPOSE`.
- Use the cardinality metadata selected by the preceding task. Start with sparse capacity two, 1.5-times working growth rounded up to the required count, and exact-live-count clone capacity; these are provisional inputs to the next task, not accepted constants.
- Keep public integer behavior, deltas, events, propagation conditions, range/value iteration, and source interfaces unchanged unless a separately reviewed public-cleanup task is created.
- Do not redesign consumers or propagators in this task.
- Add focused behavioral regressions in existing integer test seams; keep the broader invariant and differential machinery temporary.

## Done when

- [x] Bounds mode stores authoritative inline minimum and maximum with a null pair pointer and performs no auxiliary allocation; sparse mode stores every canonical range in one complete contiguous pair array with explicit live count and capacity.
- [x] Construction, `min`, `max`, `val`, `size`, `width`, membership, median, regrets, forward and backward range iteration, and cloning operate correctly on bounds and sparse domains.
- [x] Each clone owns an independent buffer, copies only live pairs, and uses exact provisional capacity without sharing mutable memory or copying source slack.
- [x] Scalar bound, equality, and disequality tells have direct implementations, while every range- and value-iterator tell remains semantically complete through a safe canonical fallback.
- [x] Dependent inputs are detached before mutation and any in-place writer either proves its write frontier cannot overtake unread pairs or snapshots the input first.
- [x] The base `IntVarImp` footprint does not grow, bounds/sparse/assigned transitions preserve canonicality and `ME_INT_*` semantics, and no XOR-list domain code remains.
- [x] `test/int/basic.cpp` covers sparse public range/value order, median, regrets, and clone independence; `test/int/dom.cpp` and `test/int/rel.cpp` cover sparse range narrowing and shared sparse relations derived from the prototype failures.
- [x] `test/fault.cpp` contains a focused failpoint case that allocates or grows a sparse pair buffer during cloning or update and proves source and partial-clone recovery.
- [x] Temporary representation counters expose live pairs, requested bytes, growth, clone capacity, and first post-clone growth through the common harness schema.

## Validation

- Build Gecode and run the named focused integer tests with the temporary invariant checker enabled.
- Run the complete integer and branch test sets, clone/recompute-focused checks, and the CMake `check-fault` target including the new sparse-buffer case.
- Run temporary differential sequences across bounds, sparse, and assigned domains, including dependent iterators and output growth into unread source storage.
- Compare the first diagnostic logical-operation and fixed-manifest snapshot with the pinned baseline and record any correctness or performance debt for later tuning tasks.

## Result

Replaced IntVarImp's XOR-linked sparse domain with one 64-byte Gecode-native contiguous RangePair buffer using null-pointer bounds mode, cached cardinality, provisional capacity-two/1.5x growth, exact-live independent cloning, pointer iterators, direct scalar tells, and detached canonical iterator fallbacks. Added focused public regressions, temporary storage diagnostics/invariants, and recoverable pair-buffer fault injection.

Validation:

- Fresh Release builds passed the compact driver with layout 64 bytes, zero bounds allocation, six live pairs, exact clone capacity six, first post-clone growth, dependent/duplicate/unread-growth sequences, and canonical query/tell/iterator/clone checks.
- Complete integer selection passed 25,488 cases at iter 1; complete Branch selection passed; focused Basic/Dom/Rel regressions cover sparse order, median/regrets, clone independence, prototype narrowing/ordering cases, and shared sparse relations.
- Full check-fault passed including PairBuffer clone-allocation and post-clone-growth failures with source/retry recovery; source audit confirmed Space-owned independent buffers and no RangeList/XOR/freelist/shared/trailing/AP_DISPOSE backend remnants.
- Corrected narrow_v intersects duplicate-tolerant values with the current domain; absent/out-of-bound regression returns exactly 1,6,11 with ME_INT_BND and disjoint input returns ME_INT_FAILED. Fresh verifier confirmed prototype repair semantics.
- Pinned full 15-case campaign has 15 semantic matches, matching Apple clang 21 Release contexts, nine samples per side, positive RSS, and quantified non-gating debt: job-shop +4.8–5.0%, qcp +9.8–10.9%, sports-league +9.4–10.1%, black-hole +8.3–8.8%, multi-bin +0.6–0.9%; black-hole RSS +11.5–11.8% while qcp/sports improve.
- Fresh independent verifier returned pass at unchanged snapshot W5a8d86a2811ef6e1 after deep source audit, fresh build, focused and complete test suites, fault suite, report audit, and git diff check.
