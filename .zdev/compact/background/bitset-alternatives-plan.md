# Bitset alternatives for compact integer domains

Planning, 2026-09-14. Production control: `c1318be747ee59d4628e227bc91258f3c0809e38`
on `feature/compact`. This proposes experiments, not an accepted representation
or an implementation. The compact-015 performance waiver remains historical
follow-up debt; it is not evidence that a new candidate passes.

The recommendation is to start with a conventional allocated bitset covering
the bounds rounded outward to 64-bit word boundaries. Test it separately from
an inline 64-bit domain with substantially cheaper updates and cursors. Keep
empty interior words; do not add Compact-Table's sparse packing. The allocated
alternative should not depend on the inline alternative succeeding.
Allocation-free storage is useful, but cheap common operations decide the result.

## What the rejected prototype actually establishes

[compact-040](compact-040-word-and-multiword-bitset-design.md) rejected a
correct one-word implementation after four optimization cycles. Its qualified
16-run construction took 1.6269 times current compact wall time and its
16-run iteration took 3.0024 times. The short model rejection check recorded
reified black-hole instruction ratios of 1.1371–1.1689 against current compact.
These are observations about that implementation, not lower bounds for bitsets.
Its useful wins included word cloning and bulk intersection/subtraction.

Inspection of the final disposable source, matching compact-040's recorded
source hashes (`var-imp.hpp` 36d507f3…, `int.hpp` 8f5ac528…,
`int.cpp` 05a78329…), identifies work that the next attempt must remove:

| Location in that finalist | Remaining cost | Different organization to test |
| --- | --- | --- |
| `IntVarImp(Space&, const IntSet&)` | Checks span while collecting up to 32 prefix pairs and builds a word speculatively before discovering wide input. | `IntSet::min/max/ranges/size` are already constant-time metadata. Decide once from the complete span, then run either the original pair-copy loop or the mask-building loop. No prefix buffer for this constructor. |
| `nq_range` | The first interior bounds deletion still allocates and writes two pairs, including for spans through 64. It does not call word normalization. | Construct the inline word directly on that first split; never allocate pairs first. |
| `nq_full` → `commit_word` | Even one known-present deletion recounts all bits, scans both endpoints, classifies the whole result and tests for one run. | Decrement cached size. For interior deletion retain both bounds and emit the known domain event. Only endpoint deletion scans for a new endpoint. |
| `IntVarImpFwd/Bwd` | Every accessor consults the owner/mode. `max()` repeats run decoding; `width()` calls both endpoint accessors. | Cache the current run once when entering it. Accessors read the cached endpoints or offsets. Iterators retain their own mode and traversal state. |
| `nq_sparse` and other normalization sites | A successful pair update may build pairs before converting their complete result to a word. | Choose representation before a replacement allocation or at a defined conversion point, using metadata already available. |

The forward lowest-run clearing identity was already used in compact-040.
Using that identity again alone is not a new design. The missing changes are
avoiding repeated decoding, fixing first-split entry, and removing general
commit work from scalar operations. These source observations do not yet
attribute a measured fraction of the model slowdown to each cause.

The [compact-033 measurement](compact-033-measurement-report.md) gives another
reason to prioritize the smallest paths: reified black-hole had roughly
71–80% no-op tells in its measured configurations, and internal deletions
dominated successful scalar `nq`. Every counted domain there and in Alpha was
eligible by span for one word. That report did not measure metadata-query
demand; extend the existing instrumentation only for missing demand data.

## Representation and switching criteria

Use three distinct quantities:

- `N`: number of remaining values;
- `S = max-min+1`: inclusive span, computed without signed overflow;
- `R`: number of maximal consecutive runs.

A direct bitmap costs one bit per position in its span, including holes.
Two far-apart values do not qualify merely because `N=2`. A rank-compressed
bitmap over arbitrary values needs a value dictionary and value-to-rank
lookup; it loses direct indexing, changes cloning costs and complicates range
extraction. Keep that as a separate investigation only if real workloads show
many small-cardinality, wide-span domains. Do not hide it inside a threshold.

Bounds-only domains remain allocation-free. All representations expose ordered
values and maximal, non-adjacent ranges; they do not have to store pairs
internally. Keep authoritative bounds and cached cardinality inline, with the
64-byte domain object as the target.

Use an aligned base `B = floor(min/64)*64` and last word containing `max`.
The actual word count is `W = floor(max/64)-floor(min/64)+1`. These floors
are mathematical floors, including for negative values. With membership
already checked against the bounds, a defined unsigned implementation uses
`index = (uint32_t(value)-uint32_t(B)) >> 6` and
`bit = uint32_t(value) & 63`. Compute B safely by subtracting the low six
unsigned bits from a widened minimum. Do not use truncating signed division
for negative values, signed left shifts, or overflowing rounded upper bounds.
Mask unused bits of the first and last words when constructing the bitmap.

Start with a four-word limit: `d=256` positions in the **aligned covering
interval**, not necessarily 256 positions in the unrounded domain span.
Compare two and eight words only if the measured distribution or cost curve
warrants it. This is an initial experiment limit, not a settled optimum.
For example, `[63,126]` has span 64 but occupies two aligned words; `[-1,0]`
also occupies two. A span-256 interval can need five words and would exceed
the initial limit. Count actual words, including both partial boundary words.
Start with the simple word-count cutoff for fragmented domains. Four words
also have a useful structural bound: 32 payload bytes never exceed two
16-byte XOR nodes, the smallest fragmented XOR domain. With three or more
runs, that bound saves at least one third of node payload. This assumes the
proposed header-free layout and the measured allocator rounding; verify both.
It holds even when cloning a bitmap that has become sparse, without counting
runs during every update or clone.

Keep pair-byte comparisons visible: four words can still cost twice as much
as two exact pairs. If few-run cases lose, compare one conservative admission
guard, `bitmap_bytes <= 0.75 * exact_pair_bytes`, only at conversion. This is
`8*W <= 0.75*8*R` with no extra header; a full four-word bitmap needs at least
six runs. R is already available in pair mode. Do not start with a dynamic
density controller. Expanding to eight words loses the automatic XOR-byte
bound; it needs an explicit sparse-clone policy and evidence before adoption.

For example, a domain with bounds `[0,255]` and 16 runs needs 32 bitmap payload
bytes, 128 exact pair bytes, or 256 historical XOR-node bytes. A domain with
bounds `[0,511]` and two runs needs 64 bitmap bytes versus only 16 pair bytes
and 32 XOR-node bytes.
Span alone would choose badly in the second case. These are payload sizes,
excluding object and shared allocator costs, not process-memory predictions.

## Bit operations and their generated code

Both alternatives use fixed `uint64_t` words, masks, population count and
leading/trailing-zero count. Use compiler builtins behind a few local fixed-width
helpers compatible with the current C++17 build. Do not require C++20 just to
use `std::popcount`, or introduce a generic container/ISA-dispatch framework.
Existing `Support::BitSetData::ones()` is useful prior art, but its storage
width is platform-dependent.

The operation budget is specific:

- Membership: a bounds check followed, when needed, by one word load and bit
  test. Multiword addressing uses subtraction, `>>6` and `&63`.
- Remove one present value: clear its bit and decrement size; no population
  count. Removing a hole returns before stores or notification.
- Remove an interval or intersect a mask: count removed bits using
  `popcount(old & ~new)`, or count the final result when that is cheaper.
  Skip counting and stores on unchanged words. Do not compute two population
  counts when one difference count suffices.
- Find a changed endpoint: scan only the affected end with leading/trailing
  zero count, skipping empty words in the allocated version.
- Value iteration: use trailing-zero count and `bits &= bits-1` for isolated
  values; preserve cheap increment within a long consecutive run when that is
  the better consumer path.
- Range iteration: find the first set bit and the following first clear bit,
  cache the run, and clear it with word operations. Guard all-ones words and
  shifts by 64. Join runs crossing word boundaries.

A disposable AppleClang 21 `-O3` arm64 check in this planning pass emitted
`fmov/cnt.8b/addv.8b/fmov` for 64-bit population count, `rbit/clz` for trailing
zeros, and `clz` plus endpoint arithmetic for the highest set bit. Lowest-run
clearing emitted four integer operations. Its identity was also checked for
all 65,535 nonzero 16-bit patterns. These are primitive checks, not a domain
benchmark. Zero-input scan preconditions and 64-bit boundary cases still need
the existing differential corpus.

Inspect actual inlined consumers as well as isolated helpers. Intrinsics do
not guarantee one instruction or good scheduling: GCC's
[AArch64 CSSC implementation](https://gcc.gnu.org/pipermail/gcc-cvs/2022-November/374099.html)
explicitly distinguishes scalar population count from the Advanced-SIMD
sequence. For x86, verify emitted POPCNT/bit-scan instructions against the
supported target using the [Intel Intrinsics Guide](https://www.intel.com/content/www/us/en/docs/intrinsics-guide/index.html).
No x86 performance claim follows from the Apple measurements. In particular,
do not assume BMI2 rank selection is available everywhere.

## Alternative A: cheaper inline word domains

Start with the same aligned indexing rule as the allocated version: inline
eligibility means both bounds occupy one aligned word. This sacrifices some
of compact-040's arbitrary-base span-64 coverage, but membership and deletion
can use the value's low six bits directly. If boundary-crossing small domains
are frequent, compare the old arbitrary-base eligibility separately and charge
its extra offset work. Do not conflate a change in eligible population with a
faster implementation. Alpha and the measured reified black-hole domains fit
the aligned one-word case. A mode discriminator is acceptable only if bounds and
external controls retain their cheap generated paths. Do not call word helpers
“cold” just to move code out of line: in Alpha and black-hole they can be hot.
Outline substantial uncommon conversion logic; measure the layout and calls.

1. **Entry and construction.** Bounds constructors remain the original direct
   initialization. `IntSet` construction checks known span once. Eligible
   fragmented input builds one word directly from range masks and reuses the
   supplied size/bounds. Wide input takes the original pair loop. The first
   interior bounds deletion creates the bounds mask at its aligned offsets
   with one bit cleared,
   using the already known endpoints and decremented size. Generic single-pass
   iterators without complete metadata still need bounded scratch/fallback;
   do not impose that requirement on `IntSet`.
2. **Scalar deletion.** `nq` of a hole performs no stores. Interior `nq`
   performs a bit clear, size decrement and the existing exact delta/event
   notification, without scans, recounting or normalization. An interior
   deletion from a fragmented domain cannot make it contiguous. Endpoint
   deletion finds only the new affected bound; use `new_size == new_width`
   to recognize bounds collapse. Handle assignment/failure explicitly.
3. **Bound changes and equality.** `lq/gq` form one mask, update cardinality
   from removed bits, and find only the affected endpoint. `eq` tests one bit
   and commits assignment directly. Avoid using a general word-result commit
   routine for facts already established by these operations.
4. **Bulk tells.** Form a local result mask, return immediately if unchanged,
   otherwise count once and repair endpoints once. Accumulate dependent input
   before publishing so it can still read the old domain. Preserve each tell
   family's consumption and exact delta contract; `narrow_v` continues to
   intersect with the old domain. Large replacement/fallback behavior remains
   governed by the existing contracts.
5. **Median and regret.** Regret needs at most the second set bit from the
   selected end. For median, compare bounded hierarchical popcount-based rank
   selection with the existing implementation using measured query demand.
   Avoid assuming repeated lowest-bit clearing up to rank 32 is cheap. Do not
   add a maintained rank table, prefix-count array or ISA specialization
   without evidence that this query is material.

The cursor is the central experiment. First measure cached-run extraction in
a plain disposable cursor to isolate the saving from eliminating repeated
scans. Then fit the worthwhile version into a production-shaped layout.
A concrete 16-byte inline/pair layout candidate is an eight-byte union of
pair pointer and remaining bits, a four-byte signed base, and four bytes of
metadata. Pair mode uses metadata for remaining pair count; word mode uses a
mode bit, valid bit, and six-bit low/high offsets. The highest count bit can
serve as the tag only after proving the maximum legal range count fits.
The planning pass's layout-only compiler check confirms 16 bytes on this host;
it does not prove the complete cursor's correctness or speed.

Decode the next word run at initialization/increment, not in `min/max/width`.
Cache mode locally instead of rereading `IntVarImp` through an owner pointer.
Pair iteration still loads precomputed endpoints; a generic accessor may
retain a mode branch, so do not promise zero dispatch. Keep known-pair cursors
in internal pair-only loops, as compact-040 successfully did for dependent
external tells. Verify complete consumer loops: pointer-plus-count arithmetic,
metadata unpacking, inhibited vectorization and register spills can erase the
saving. Do not spread templates or indirect callbacks through all propagators
to force specialization.

## Alternative B: allocated, ordered word arrays

Test this with bounds and pair fallback but without inline-word mode first.
It includes one-word allocations as well as two-to-four-word allocations.
That gives a cleaner answer to whether inline representation dispatch is the
problem, rather than assuming allocation itself must be eliminated.

The main advantage is retaining a real nullable storage pointer: null still
means bounds-only. Non-null storage is either pairs or words, distinguished
after the bounds fast path. This can preserve the current membership/regret
bounds check more directly than putting bits in the pointer's union member.
The allocated mode still adds sparse dispatch; measure that cost rather than
calling it free. A proposed field budget is storage pointer, signed base,
allocation count, mode/count metadata and cached size beside inline bounds.
Check the exact 64-byte layout before implementation; require no per-allocation
header unless its cost is included explicitly.

Store words in increasing value order over the aligned covering interval.
Retain zero words between live words. Within a working domain, keep the
aligned base fixed and clear bits in place; never
shift the array just because the minimum changes. Current bounds identify the
first and last relevant words. For a small bounded array, scanning a few zero
words is preferable to maintaining a sparse index, inverse positions, a
summary hierarchy or moving words on each deletion, until measurements prove
otherwise.

The user's clarification makes this a traditional dense bitset, not a compact
sparse bitset. This also matches the dense-small and copy-time ideas from
[Making Compact-Table Compact](https://chschulte.github.io/papers/ingmarschulte-cp-2018.pdf).
The paper's compact sparse variant packs live words by moving the last word
into a vacancy. The current extensional `BitSet::replace_and_decrease` does
that too. It suits tuple filtering, but is unsuitable for our ordered cursor
without another ordering structure. Use masks and compact copying, not that
update rule. An ordered sparse list of `(word_index,bits)` is a later option
for genuinely wide sparse spans; its search and movement costs are not part
of this small dense-array experiment.

Scalar interior deletion touches one word and cached size, with no movement,
allocation, population count or endpoint scan. A bounds cut counts only the
removed region plus its partial boundary word and scans from the affected end.
For bulk range input, merge the sorted input with increasing word positions:
construct each affected mask once and perform a tight word loop. Do not loop
over every value in an interval or restart the whole range iterator per word.
Compare a simple unconditional word loop against change checks for the
no-op-heavy workloads; instruction count and branch behavior decide.

Dependent tells can accumulate up to `d/64` output words on the stack before
publishing: 32 bytes at d=256, 64 bytes at d=512. This protects old-domain reads
without allocation or repeated source materialization. Keep that scratch in
the relevant path, rather than inflating every generic tell's stack frame.
Independent tells may update words directly where input independence permits.
Detect empty result and classify/notify once per operation.

The ordered cursor loads each visited word at most once into traversal state,
caches each extracted run, skips zero words and coalesces all-ones boundary
words. Expected complete traversal is O(W+R), not O(N). A straightforward
cached multiword cursor may need 24 bytes rather than the current 16, because
it needs an array position and a pending word in addition to endpoint/base
state. Compare that layout explicitly with a 16-byte reload/redecode design;
do not smuggle in cursor growth or reject a useful design merely to satisfy an
unmeasured size assumption. Any retained public iterator change needs its own
reviewed implementation task and consumer/stack measurements.

Clones allocate independently and copy the word interval from the first
through last live word, including interior zero words. Trim whole boundary
words and adjust base by multiples of 64; avoid shifting every word solely
to align the new minimum at bit zero. Whole-word alignment can retain up to
one extra word compared with an ideally rebased span. Count the actual copied
interval and allocation capacity. Do not describe this as copying only set
bits or only nonzero words.

## Switching without paying for it on every operation

Use construction, a would-be pair allocation/growth, clone, or a bounds cut
that crosses the threshold as candidate conversion points. These already
expose most of the needed metadata. Do not add an R-versus-W scan to membership,
size, iterator accessors, or every scalar deletion. During initial input
construction or an already necessary output traversal, count runs cheaply;
once in bitmap mode, do not maintain exact run count solely to drive policy.

For monotone pruning, the bitmap's represented universe never grows. Remain
in bitmap mode until bounds collapse or cloning/rebuilding justifies a smaller
form; do not switch back and forth as density crosses one threshold. Preserve
immediate allocation-free bounds collapse. After a multiword-to-bounds
collapse, the next split must pass the word-count limit again. A pure width
cutoff can allocate again for two runs; measure short split/collapse histories
and use the optional admission guard if this churn matters. Avoid retaining
auxiliary storage in bounds mode solely to conceal that cost. Any supported replacement that falls outside the
represented universe must use the existing safe wider-result route, rather
than assuming all public tell implementations enforce a subset identically.

Cloning remains the primary compaction point. Keep the array allocation base
and exact capacity for correct Space disposal even after the active interval
shrinks. No live compaction is needed for the initial bounded bitmap; if a
later larger design proposes it, investigate only after occupancy falls below
25% and account for copying/allocation costs. Returning memory to Space does
not undo its high-water mark or guarantee direct reuse by the next raw array
allocation. Range fallback retains its 1.5-times growth and existing policy.

Clone-time conversion is a candidate, not free optimization. A pair-to-bitmap
clone performs mask construction instead of a memcpy; charge that work. Avoid
converting bitmap clones back to multiple pairs by default, which requires
run extraction and permits renewed switching.

## Complexity and what can actually beat XOR

Here W counts words in the visited live span, R ranges, I input items, K
discarded ranges, and T shifted surviving pairs. Word costs are bounded by d,
but their constants still matter.

| Operation | XOR control | Compact pairs | Inline word | Allocated words |
| --- | --- | --- | --- | --- |
| min/max/size | O(1) | O(1) | O(1), preserve direct metadata | O(1), preserve direct metadata |
| interior membership | O(R) worst case | O(log R) worst case | O(1), bit test | O(1), indexed word/bit test |
| interior singleton deletion | Search plus O(1) relink/split | Search plus O(T); O(R) when growth copies | O(1), clear/decrement | O(1), clear/decrement |
| prefix bound pruning | O(K) visited/disposed nodes | O(K+T) in general | O(1) mask/count/scan | O(words removed or scanned) |
| full range traversal | O(R), stored endpoints | O(R), stored endpoints | O(R), decode each run | O(W+R), decode and join runs |
| full value traversal | O(N) | O(N) | O(N), bit or run cursor | O(W+N), bit or run cursor |
| clone sparse storage | O(R), contiguous clone allocation | O(R), contiguous copy | O(1), no auxiliary allocation | O(W), allocation plus contiguous copy |
| bulk range intersection/subtraction | Typically O(R+I) | O(R+I), with existing early stops | O(I), one accumulated mask | O(W+I) over relevant words/input |

An outer endpoint edit inside a stored range is already O(1) in XOR and pairs.
A bitmap cannot improve that asymptotic bound and may add a count/scan.
Likewise, read-only pair iteration can outperform bitmap range decoding.
The opportunity is to save sufficient search, allocation, copying and mutation
work to exceed that decoding cost in complete workloads.

## Implementation plan and decision points

1. **Establish a small decisive baseline.** Reuse the existing fixed-work and
   differential tools. Pin current compact, rejected compact-040 where useful,
   and XOR. Confirm run-iteration access patterns and query/no-op demand in
   Alpha, reified black-hole and a bounds-heavy control. Add span 128/256/512
   and R-versus-W observations only for choosing the allocated experiment.
   No new general benchmark framework or full 303-row rerun at this point.
2. **Check common costs before a full port.** Compile the bounds/external
   paths with each proposed mode layout and inspect actual consumers. Check
   direct first-split word construction, specialized scalar deletion and
   cached-run cursors. Keep unchanged-path regressions separate from bitset
   improvements. Stop and reorganize if merely enabling a mode materially
   worsens the dominant bounds path.
3. **Complete the allocated alternative first.** Start with one to four aligned
   words, nullable storage and pair fallback; include an allocated
   one-word comparison against inline. Implement direct word updates,
   bounded dependent scratch, ordered cursors, exact-capacity ownership and
   clone-time whole-word trimming. Apply the aligned word-count limit and
   report storage against both pairs and XOR; add the optional R guard only
   if needed. Test threshold crossings, cloning, and split/collapse histories.
   Expand to eight words only if useful. Do not combine both alternatives first.
4. **Complete the inline alternative independently.** Implement the operation-specific
   paths above, all query/tell families, ordering and independent cloning.
   Require zero auxiliary allocations for eligible construction, first split,
   subsequent word updates and clones. Validate against the existing semantic,
   alias, delta, arithmetic and fault corpus; measure fixed work and targeted
   model sessions before deciding whether to retain it as a candidate.
5. **Choose using complete work.** Compare current compact and XOR, including
   construction, clone/first update, no-op-heavy tells, long runs, alternating
   bits, cross-word runs and sparse words. Use Alpha/reified black-hole at
   1/1, 8/2 and 32/33 plus the previous black-hole/all-interval regressions and
   bounds/wide controls. Freeze d and policy before final paired sessions;
   do not tune one threshold per benchmark. Only combine inline and allocated
   modes if each has a supported useful region and their combined dispatch
   still wins. A winning simpler allocated-only design is an acceptable result.
6. **Integrate only the supported choice.** Retain one implementation, remove
   disposable diagnostics, update representation comments and any affected
   public iterator documentation, and run the existing complete regression
   and relevant fault checks. Run a fresh full performance acceptance campaign
   only for an adopted finalist. Record remaining XOR deficits rather than
   importing the earlier waiver as a pass.

For each step, report retired instructions and stable alternating paired wall
time, exact semantic/search equality, object/cursor/stack sizes, actual requested
and cloned storage, movement, and allocation traffic. Use the area's existing
9-to-15 pairing and stability rules for decisions. A reasonable experiment
screen is at least a 10% instruction saving in targeted update/clone work,
with no systematic bounds regression and no credible designated-model loss
above 5%; it is not a substitute for a clear whole-model benefit or the final
XOR comparison. A tiny synthetic win alone does not justify another mode.

Testing uses existing checks first, with focused additions only for uncovered
public behavior: spans 63/64/65, aligned word and threshold boundaries,
including `[63,126]` and `[-1,0]`; negative/limit bases;
all-zero/all-one words; cross-word maximal runs; forward/backward ordering;
aliases and consumption; exact deltas; clone independence; and conversion or
clone allocation failure. Primitive layout or timing probes stay disposable.

Open investigations are the best word-count limit and whether an R guard is
needed, actual range/query demand,
whether cached cursors preserve consumer register pressure, the relative value
of inline versus one-word allocated storage, and clone-time conversion cost.
None needs a speculative production abstraction before the first comparison.
