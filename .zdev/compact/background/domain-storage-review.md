# Compact `IntVarImp` domain storage review

## Scope and conclusion

This review compares the compact-domain brief with current `main`, the previous
`feature/int-var-imp` prototype, and the relevant constraint-programming
literature in the local CPKB.

The proposed representation remains well motivated. Canonical range pairs are
already Gecode's domain abstraction, and contiguous endpoints should reduce
sparse-domain bytes, iterator indirection, and clone work. The important
qualification is that this is not an ordinary container replacement. Gecode
restores local solver state by copying and batch recomputation, so three costs
must be designed together:

1. live storage in a working space;
2. the storage deliberately allocated in a clone;
3. the tell operations replayed during recomputation.

Trailing-oriented reversible-domain structures optimize a different problem.
They can inform lookup and update algorithms, but not ownership, capacity, or
undo policy here. The compact implementation should remain ordinary mutable
space-local state with an explicit clone operation and no trail, timestamp,
reversible limit, copy-on-write buffer, or shared mutable backing store.

The brief is sound after making the restoration model, clone-capacity decision,
allocator high-water behavior, iterator aliasing rule, and recomputation-aware
benchmark matrix more explicit.

## Current `main`

### Representation

`IntVarImp` currently stores:

- an inline `RangeList dom`, whose endpoints are the authoritative outer
  bounds;
- `_lst`, a pointer to the final sparse range;
- `holes`, the number of absent values between the outer bounds.

`RangeList` contains two integer endpoints and an XOR link inherited through
`FreeList`. A bounds-only domain has `fst() == nullptr`, so it has no auxiliary
allocation. A sparse domain has one `RangeList` node per canonical range,
including ranges that repeat the inline outer bounds.

Construction from an `IntSet` and cloning currently pack the nodes into a
contiguous allocation, but iteration still follows XOR links and later splits
can obtain individual free-list nodes. Cloning counts the live ranges, allocates
exactly that many destination nodes, copies the endpoints, and reconstructs the
links. The current design therefore already has independent, compacted clone
state; the proposed design removes link bytes and link reconstruction rather
than introducing clone ownership from scratch.

Canonical domains are a semantic requirement, not merely a convenient layout:

- ranges are non-empty;
- ranges are ordered by minimum;
- ranges do not overlap or touch;
- their union is the domain;
- the first and last endpoints agree with the inline bounds;
- cardinality agrees with either `width() - holes` or a future cached size.

### Space allocation

The relevant Gecode operations are `Space::alloc`, `Space::realloc`, and
`Space::free`. They allocate from the destination space's memory manager.
`Space::free` returns a block to that space for reuse; it does not imply that
the process immediately returns the bytes to the operating system. Growing a
buffer allocates a new block, copies the old allocation, and makes the old block
reusable.

This has four consequences for the pair buffer:

- capacity is local to one space and is not shared with a clone;
- repeated growth can increase a space's allocator high-water mark even if old
  blocks become reusable;
- clone construction can choose capacity from the live range count rather than
  reproduce the source capacity;
- requested pair bytes alone are not a sufficient memory measurement. Peak or
  retained space allocation must also be observed.

No `AP_DISPOSE` protocol is needed for ordinary space-allocated range storage.
The space owns the storage and releases its memory wholesale. Explicit
`Space::free` remains useful when collapsing to bounds mode or growing because
it enables reuse within the same live space.

### Copying and recomputation

Gecode's search defaults currently use `c_d = 8` and `a_d = 2`. Full copying is
`c_d = 1`. For recomputation, search clones the nearest stored space, replays
branch commits along the path, and computes a batch fixpoint. Adaptive
recomputation can create an intermediate clone.

This means a smaller clone is only half of the performance argument. A tell
that is a little slower can be repeated during recomputation, and a generous
clone capacity can multiply across stored search nodes. Conversely,
exact-capacity clones can force a grow on their first interior split. The clone
policy must therefore be assessed under at least:

- full copying, to expose clone time and clone footprint;
- the Gecode default, to represent normal mixed behavior;
- a recomputation-heavy configuration, to expose replayed tell cost.

A useful controlled third point is `c_d = 32, a_d = 33`: the adaptive threshold
is beyond the maximum ordinary path segment, so it emphasizes fixed batch
recomputation without intermediate adaptive copies.

## What the CPKB literature contributes

### Range sequences and iterator contracts

Schulte and Carlsson's *Finite Domain Constraint Programming Systems* describes
canonical range sequences and bit vectors as the two common finite-domain
representations. It gives the same canonicality conditions used by Gecode and
notes the classic trade-off: explicit bounds keep `min` and `max` constant time,
range-sequence operations depend on the number of ranges, and bit-vector costs
depend on value width.

Tack's *Constraint Propagation* and Schulte and Tack's *Views and Iterators for
Generic Constraint Implementations* are more directly applicable to this work.
They treat range iterators as the representation-independent interface for
set-valued tells. The abstraction permits an array, linked list, or another
structure beneath it. More importantly, iterator composition performs
intersection and difference in a linear pass without requiring an explicit set
object. This supports the brief's intended division:

- keep the public/internal iterator contract stable;
- make the native pointer cursor cheaper;
- implement range tells as direct merge-style passes when possible;
- materialize only when aliasing or reuse actually requires it.

The literature's generic iterator formulations are interface guidance, not a
reason to route every hot tell through a generic cache and commit layer. The
prototype measurements show why Gecode still needs specialized tell paths
under that generic interface.

### Copying versus trailing

Schulte's *Comparing Trailing and Copying for Constraint Programming* and
Reischuk, Schulte, Stuckey, and Tack's *Maintaining State in Propagation
Solvers* make restoration policy a solver-architecture choice. The latter
separates variable, propagator, and dependency state and identifies Gecode as a
local-state system using copying and recomputation.

The distinction changes how domain storage should be judged:

| Concern | Trailing-oriented design | Gecode local-state design |
| --- | --- | --- |
| Backtracking | Undo mutations from a trail | Clone a stored state and replay commits |
| Hot update concern | Record little undo information | Mutate quickly and keep cloned live state small |
| Rearranging storage | Can create large trail traffic | Allowed inside one space without undo bookkeeping |
| Spare capacity | Usually exists once in global state | Can be multiplied by stored clones if copied by policy |
| Reversible sparse structures | Natural when swaps and a trailed limit restore state | Backing arrays would still have to be cloned; reversibility adds unused machinery |
| First update after restoration | Untrail exposes prior capacity | A clone may choose a new capacity and then immediately grow |

The papers also explain why the benchmark must include model shape. Copying is
comparatively attractive when a large fraction of domains changes, while
trailing can benefit when very little global state changes. That comparison
does not argue for trailing this feature. It says that a copying implementation
must minimize the local state copied for the common domain shapes and must not
hide a bad case by averaging unlike models.

### A later copying-aware Gecode example

Ingmar and Schulte's *Making Compact-Table Compact* is the closest design
analogy. A sparse bit set that was efficient in a trailing solver was not
automatically compact in a copying solver because empty words still occupied
copied memory. The Gecode implementation packed live mutable words into a
contiguous prefix and selected smaller representations at copy time, while
sharing genuinely read-only table data.

The applicable lessons are:

- compactness means compact copied mutable state, not only sparse operations;
- clone-time representation and capacity may differ from the source;
- contiguous live data can improve both copying and cache behavior;
- only genuinely immutable model data is a candidate for sharing.

The last point is a limit, not a suggestion to share integer domains. A variable
domain is entirely mutable local state, so independent pair buffers remain the
right ownership model.

## Comparison with `feature/int-var-imp`

### Branch status and representation

The prototype begins at `5f762444eb` and ends at `4cacac400d`. Its merge base
with current `main` is the old Gecode 6.2 tree, so it is an algorithm and
measurement reference rather than a branch to merge.

| Property | Current `main` | Previous prototype | Current brief |
| --- | --- | --- | --- |
| Bounds-only state | Inline bounds, null first link | Inline pair, `_pairs` points to it | Inline authoritative bounds, null external pointer |
| Sparse state | XOR-linked `RangeList` nodes | Complete contiguous `RangePair` array | Complete contiguous pair array plus inline duplicated bounds |
| Cardinality | `width - holes` | Cached `_size` | Measure `holes` versus cached size |
| Capacity | One node per live range | Explicit geometric capacity | Explicit, measured working and clone policies |
| Clone | Exact live nodes, links rebuilt | Independent pairs with small headroom late in branch | Independent live pairs; policy decided from copy/recompute matrix |
| Iteration | XOR previous/current cursors | Pointer cursors | Pointer cursors, bounds mode synthesized from inline bounds |

The prototype's `RangePair` is two `int` values. It starts external capacity at
four and grows by roughly 1.5 times. Bounds mode still has a non-null pointer to
the inline pair, unlike the chosen null-pointer representation. Its final clone
constructor uses `next_capacity(range_count + 1)` rather than exact capacity.

### Correctness lessons

The initial switch was not the completed implementation. It was followed by
many correctness and performance commits. The most important correctness
repair is `2bceecd9ba` (`int: fix sparse domain ordering and narrowing`). It
fixed three related classes of problem:

- a direct writer could overwrite source pairs that had not yet been read;
- buffered output could be flushed in the wrong order when it reached the end
  of the source array;
- `narrow_v` used the wrong range operation.

The repair snapshots small sources on the stack and larger sources in a
`Region`, and flushes pending output before appending the final range. This is
strong evidence for a precise implementation rule: every in-place algorithm
must prove that its write frontier cannot overtake unread input. If the input
iterator can observe the domain being changed, consume or detach it before the
first mutation. Dependence and self-overwrite are separate aliasing cases and
both need coverage.

Canonical-order assertions or a temporary invariant checker should run after
every tell during development. Lasting tests should exercise the public
ordering and narrowing cases that exposed the bug rather than assert a private
buffer layout.

### Performance lessons

The first representative long-run comparison on the prototype recorded:

| Model | Runtime | Peak footprint | Main signal |
| --- | ---: | ---: | --- |
| `nonogram` | `-0.81%` | `+1.94%` | Control; not an `IntVarImp` driver |
| `multi-bin-packing` | `+6.55%` | `-9.50%` | Interval subtraction and scratch materialization |
| `qcp` | `+4.05%` | `+6.82%` | Scalar `nq`/`eq` and generic commit overhead |
| `sports-league` | `+3.87%` | `-16.51%` | Small-result commit traffic under GCC/Element |

These results show a real memory opportunity, but they do not show that the
prototype had reached merge quality. Later commits substantially improved
individual paths, and the final branch record still identifies model-specific
work in scalar tells, small-result commits, and medium-fragment subtraction.

The useful positive findings are:

- bounds-only tells did not unexpectedly allocate;
- direct scalar and one/two-result paths mattered in real models;
- pointer iterators and compact storage delivered large memory wins in some
  sparse workloads;
- `multi-bin-packing`, `qcp`, `sports-league`, and `black-hole` distinguish
  meaningfully different tell shapes.

The useful negative findings are just as important:

- generic materialize-and-`commit_result` paths appeared in real hot callers;
- `Region` scratch traffic became visible when small results missed direct
  paths;
- exact-capacity clones caused expensive first post-clone growth in some
  sparse-update models;
- extra clone headroom beyond the retained small amount did not produce a
  general further win;
- alternative small capacity buckets, raw pair-storage experiments, and lookup
  crossover tuning did not explain the remaining model regressions;
- instrumented support-value and branch-choice consumers were effectively
  silent on the principal lagging models;
- `sports-league` favored small-result specialization, while `black-hole`
  produced medium fragmented results and required a different algorithmic
  path.

One later optimization is especially instructive. Guarding hot callers so they
did not invoke a no-op `ensure_capacity` check produced large improvements
without changing a single growth event. The native buffer API should therefore
be small, but callers should still keep known capacity facts visible in hot
paths rather than pay an abstraction toll millions of times.

### What to reuse and what to discard

Reuse:

- canonical merge-style algorithms and the operation-shape taxonomy;
- the real-model probes and their interpretation;
- pointer-based forward and backward iterator structure;
- stack-first detached input and direct small-result techniques;
- guarded temporary counters for range count, capacity growth, clone capacity,
  first post-clone growth, and tell result shape;
- the ordering and narrowing failures as regression cases.

Discard or re-derive:

- the non-null pointer-to-inline representation;
- the old public source edits and old-tree integration assumptions;
- retained feature-specific benchmark programs as production surfaces;
- any capacity or lookup constant that was selected only on the prototype;
- broad `ScratchRanges`/`commit_result` use as an acceptable final hot path;
- prototype instrumentation after its conclusions have been recorded.

## Review conclusions for the brief

### Representation

The chosen null-pointer bounds mode and complete external range array remain a
good Gecode-native design. Duplicating outer endpoints in sparse mode makes the
array self-contained for iteration and bulk algorithms while preserving cheap
inline `min()` and `max()`. The expected base field budget is comparable to the
current `dom + _lst + holes` budget, but `sizeof(IntVarImp)` and the enclosing
variable layout still need compiler-checked evidence.

The complete array also makes invariant checking and cloning simpler than a
hybrid array that omits its outer ranges. The duplicate eight bytes per sparse
variable are a reasonable starting trade-off and should only be revisited if
measurements identify them as material.

### Cardinality and capacity are separate decisions

`holes` versus cached cardinality affects the base object and tell/query
arithmetic. Capacity affects only sparse auxiliary storage. They should be
prototyped independently.

Capacity itself has two policies:

1. working-space growth, which trades reallocations and allocator high-water
   against slack;
2. clone capacity, which trades stored-node footprint against first-update
   growth.

The clone must copy only live pairs. It may allocate measured headroom, but it
must not mechanically copy unused source capacity.

### Correct fallback versus accepted implementation

A generic canonical fallback is useful for bringing up the complete semantic
surface. It is not evidence that an operation family is finished. Before an
operation is accepted, profiling must show that the fallback is cold or the
operation must receive a direct implementation. In particular, `inter_r`,
`inter_v`, scalar `nq`/`eq`, interval removal, and one/two-range commits deserve
early visibility because the prototype already found them in real callers.

### Validation matrix

Correctness and performance runs should hold thread count, seed, compiler,
optimization mode, and solution limit fixed. For deterministic models, node,
failure, and solution counts should match the pinned baseline; any difference
needs explanation before timing is interpreted.

Each designated model should be run at:

- `c_d = 1` for full-copy behavior;
- the default `c_d = 8, a_d = 2`;
- a recomputation-heavy point such as `c_d = 32, a_d = 33`.

The model roles remain:

- a bounds-heavy control for the dominant null-pointer case;
- `qcp` for scalar sparse deletion;
- `sports-league` for mixed GCC/Element small results;
- `multi-bin-packing` for interval subtraction;
- `black-hole` for medium-fragment subtraction.

Measurements should include runtime and variance, instructions or another
fixed-work signal where available, peak memory, range-buffer requested bytes,
space allocator high-water, clone live count and capacity, and first growth
after clone. Per-model regressions must not be averaged into a suite-wide win.

## References

### CPKB and primary literature

- `1999-schulte-comparing-trailing-and-copying-for-constraint-pr` — Christian
  Schulte, *Comparing Trailing and Copying for Constraint Programming*, ICLP
  1999. Architectural comparison and adaptive recomputation.
- `2005-schulte-views-and-iterators-for-generic-constraint-imple` — Christian
  Schulte and Guido Tack, *Views and Iterators for Generic Constraint
  Implementations*, CICLOPS 2005. Range iterators as the stable domain-operation
  interface.
- `2006-schulte-finite-domain-constraint-programming-systems` — Christian
  Schulte and Mats Carlsson, *Finite Domain Constraint Programming Systems*,
  Handbook of Constraint Programming, 2006. Canonical range sequences and the
  range-sequence/bit-vector comparison.
- `2008-schulte-efficient-constraint-propagation-engines` — Christian Schulte
  and Peter J. Stuckey, *Efficient Constraint Propagation Engines*, TOPLAS 2008,
  [doi:10.1145/1452044.1452046](https://doi.org/10.1145/1452044.1452046).
  Events and propagation-engine context for preserving tell semantics.
- `2009-reischuk-maintaining-state-in-propagation-solvers` — Raphael M.
  Reischuk, Christian Schulte, Peter J. Stuckey, and Guido Tack, *Maintaining
  State in Propagation Solvers*, CP 2009,
  [doi:10.1007/978-3-642-04244-7_54](https://doi.org/10.1007/978-3-642-04244-7_54).
  The main Gecode copying/recomputation reference.
- `2009-tack-constraint-propagation` — Guido Tack, *Constraint Propagation:
  Models, Techniques, Implementation*, Saarland University, 2009. Direct
  iterator computations and Gecode kernel architecture.
- `2018-ingmar-making-compact-table-compact` — Linnea Ingmar and Christian
  Schulte, *Making Compact-Table Compact*, CP 2018. Copying-aware mutable-state
  compaction and clone-time representation selection.
- `2019-schulte-modeling-and-programming-with-gecode` — Christian Schulte,
  Guido Tack, and Mikael Z. Lagerkvist, *Modeling and Programming with Gecode*,
  2019. Mature space, clone, search, and variable interface.

The corresponding local synthesis starts at
`~/lab/knowledge/cpkb/wiki/topics/solver-architecture/state-restoration.md`,
`wiki/syntheses/gecode-core-foundations.md`, and `wiki/systems/gecode.md`.

### Repository and prototype evidence

- Current implementation: `gecode/int/var-imp.hpp`,
  `gecode/int/var-imp/int.hpp`, and `gecode/int/var-imp/int.cpp` on the area's
  pinned `main` base.
- Search restoration controls: `gecode/search.hh` and the sequential/parallel
  path recomputation implementations.
- Space allocation: typed allocation and reuse in `gecode/kernel/core.hpp`.
- Prototype: `feature/int-var-imp`, commits `5f762444eb..4cacac400d`.
- Prototype review notes: `docs/int-var-rework/11-domain-algorithm-analysis.md`,
  `12-real-model-profile-analysis.md`, `15-clone-headroom-followup.md`, and
  `19` through `22` on that branch.
- Key prototype correctness repair: `2bceecd9ba`.
