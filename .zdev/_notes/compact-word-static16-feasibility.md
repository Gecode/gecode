# One private static16 feasibility slice

Task077 proposes a separately authorized experiment, not an implementation or
an approved public API. [Compact-010](../compact/tasks/010-reassess-width-specialized-integer-variables.md)
remains **deferred**: its positive pair-memory assessment does not bound API,
arithmetic, instantiation, build or text costs. The ordinary `IntVar` and
`Int::Limits` remain authoritative and unchanged. This note does not qualify
either compact-word candidate or change any performance gate.

The proposal uses one concrete narrow sibling of `IntVarImp`, homogeneous binary
equality, and a small brancher. The full signed16 interval `[-32768,32767]` is a
**tentative private experiment choice**, not a supported-value policy. It is
safe to explore that interval only because values and arithmetic are promoted;
it does not inherit a general guarantee about negation in 16-bit storage.
The source reference for this design is
`c48f283611d386da91bcd9f486bee277f80ef575`.

## Tentative interfaces and responsibilities

All names and declarations below describe private experimental code. They are
interface sketches, not complete declarations or approved API. Use the existing
names for operations so a later worker can compare their contracts directly.

```cpp
class NarrowVarImp : public IntVarImpBase {
public:
  NarrowVarImp(Space& home, int min, int max);
  NarrowVarImp(Space& home, const IntSet& values);

  int min(void) const;
  int max(void) const;
  int val(void) const;                // requires assigned()
  unsigned int size(void) const;
  unsigned int width(void) const;     // inclusive max-min+1
  bool range(void) const;
  bool assigned(void) const;
  bool in(int n) const;

  ModEvent lq(Space& home, int n);
  ModEvent gq(Space& home, int n);
  ModEvent eq(Space& home, int n);
  ModEvent nq(Space& home, int n);
  template<class I>
  ModEvent narrow_r(Space& home, I& i, bool depends=true);
  template<class I>
  ModEvent inter_r(Space& home, I& i, bool depends=true);

  void subscribe(Space& home, Propagator& p, PropCond pc,
                 bool schedule=true);
  void reschedule(Space& home, Propagator& p, PropCond pc);
  void subscribe(Space& home, Advisor& a, bool fail=false);
  // Inherit cancel and the configuration's event support from IntVarImpBase.

  NarrowVarImp* copy(Space& home);
  static ModEventDelta med(ModEvent me);
  static int min(const Delta& d);
  static int max(const Delta& d);
  static unsigned int width(const Delta& d);
  static bool any(const Delta& d);
private:
  NarrowVarImp(Space& home, NarrowVarImp& source);
  NarrowVarImp* perform_copy(Space& home);
  struct RangePair { std::int16_t min; std::int16_t max; };
  // Cached bounds, storage and counts follow the three existing modes.
};

class NarrowVar : public VarImpVar<NarrowVarImp> {
public:
  NarrowVar(void);
  NarrowVar(Space& home, int min, int max);
  NarrowVar(Space& home, const IntSet& values);
  void update(Space& home, NarrowVar& source);
  // Forward the cached queries above; val() checks assignment as IntVar does.
};

class NarrowView : public VarImpView<NarrowVar> {
public:
  NarrowView(void);
  NarrowView(const NarrowVar& x);
  NarrowView(NarrowVarImp* x);
  void update(Space& home, NarrowView& source);
  // Forward the same int queries/tells and iterator tells to NarrowVarImp.
  // Inherit assigned, subscriptions/cancellation/rescheduling, comparisons,
  // varimp, me and other configuration support from VarImpView<NarrowVar>.
};

class NarrowVarImpFwd {
public:
  NarrowVarImpFwd(void);
  NarrowVarImpFwd(const NarrowVarImp* x);
  void init(const NarrowVarImp* x);
  bool operator ()(void) const;
  void operator ++(void);
  int min(void) const;
  int max(void) const;
  unsigned int width(void) const;
};
// Specialize Int::ViewRanges<NarrowView> using NarrowVarImpFwd.
```

The owner owns domain storage, validation, classification and notifications.
The handle retains a statically typed pointer; the view supplies that same
owner to existing propagator templates. The forward cursor promotes endpoints
on access. Bounds/external cursors borrow owner storage; inline cursors copy
the mask and decoding state so copied snapshots survive owner mutation. Neither
owner nor cursor is promised to be smaller than the current 64/24-byte objects.
The access rules follow [IntVarImp and its cursors](../../gecode/int/var-imp.hpp)
and [ViewRanges<IntView>](../../gecode/int/view/int.hpp#L246).

Store pair endpoints as `std::int16_t`. Keep query and tell values, word base
and decoded cursor endpoints as `int`; keep cardinality, range count and
capacity as `unsigned int`; keep the inline mask as `std::uint64_t`. Cached
bounds may use the narrow pair fields, but access and calculation must promote
them. Do not infer the complete object's size from this field choice.

Retain the current selection: one canonical interval uses bounds with no pair
buffer; a fragmented domain whose extrema share an aligned 64-value block uses
one word; other fragmented domains use external pairs. Keep initial external
capacity at least two, 1.5 growth rounded up, contraction strictly below one
quarter, and independent exact-live external clones. See
[admission and width helpers](../../gecode/int/var-imp/int.hpp#L43),
[capacity management](../../gecode/int/var-imp/int.cpp#L43), and
[copy construction](../../gecode/int/var-imp/int.cpp#L928).

The remaining new component is `NarrowBrancher`, with two view members and
these existing brancher entry points:

```cpp
NarrowBrancher(Home home, NarrowView x, NarrowView y);
NarrowBrancher(Space& home, NarrowBrancher& source);
bool status(const Space& home) const;
const Choice* choice(Space& home);
const Choice* choice(const Space& home, Archive& e);
ExecStatus commit(Space& home, const Choice& c, unsigned int alternative);
Actor* copy(Space& home);
size_t dispose(Space& home);
```

It selects the first unassigned member, choosing its minimum as an `int`.
Use `PosValChoice<int>` with two alternatives and position 0 or 1. Its copy
updates both views. Its dispose follows the existing actor convention. There
is no new choice class, array API, derived view, value-iterator tell, subtraction
tell, linear specialization or cross-width conversion. Reuse
`Rel::EqDom<NarrowView,NarrowView>` directly; it is already templated. Do not
template existing concrete propagators to obtain this slice.

## One complete call sequence

1. Construct `NarrowVar(home, min, max)` or `NarrowVar(home, values)`.
   Validate ordinary limits and signed16 representability before any endpoint
   cast or storage write. Reject reversed bounds or an empty set using the
   existing exception conventions; check an empty set before asking for its
   extrema. The owner must enforce the same validation when constructed
   directly. Build bounds, inline or external storage using the selection
   above. The existing constructor signatures and exceptions are in
   [var/int.cpp](../../gecode/int/var/int.cpp#L38); this proposed validation
   order must precede narrowing even though the ordinary handle currently
   allocates its owner in the initializer.

2. Read cached `min/max/size/width`; read `val` only after assignment.
   `width` is inclusive span, as implemented by `int_var_width`, even though
   some declarations describe it as distance. Call `nq(home,64)` on
   `{62,64,66}`: it becomes `{62,66}`, keeps both extrema, and returns
   `ME_INT_DOM` with `IntDelta(64,64)`. Assignment takes `ME_INT_VAL`
   precedence; changed extrema otherwise give `ME_INT_BND`; a genuine no-op
   gives `ME_INT_NONE`. A failing tell follows the existing `fail(home)`
   contract. Scalar bounds tells retain their removed-outer-interval delta.

3. Pass a canonical forward range iterator to `narrow_r` or `inter_r`.
   `narrow_r` replaces the domain and can introduce representable values;
   `inter_r` intersects it. For example, replacing `{62,64,66}` by
   `{62,65,66}` changes membership with unchanged bounds and cardinality,
   so it must notify `ME_INT_DOM`. Cardinality equality alone cannot prove
   a no-op. Intersecting those two sets instead gives `{62,66}`.

   Before storing replacement endpoints, validate their signed16 range.
   For intersection, compare and clip input endpoints in `int` before storing
   the retained endpoints. Empty results fail. For `depends=true`, consume
   input while the original owner remains readable, including the final
   increment actually consumed. Use local mask state or detached pairs where
   necessary; only then install storage and notify. Replacement consumes its
   input; intersection can stop early according to its existing contract and
   must preserve the corresponding stop position. See
   [iterator contract](../../gecode/int/var-imp.hpp#L357),
   [replacement](../../gecode/int/var-imp/int.hpp#L588), and
   [intersection](../../gecode/int/var-imp/int.hpp#L900).

4. Deliver the resulting `IntDelta` through `IntVarImpBase::notify`. General
   iterator results use `IntDelta()` for arbitrary-change information;
   shortcuts that actually delegate to scalar tells retain scalar deltas.
   `IntDelta` has public constructors but private readers and fields. The
   narrow owner's static readers must delegate to the existing public
   `IntVarImp::min/max/width/any(const Delta&)`; they must not access private
   fields, add friendship or change `IntDelta`. See
   [IntDelta](../../gecode/int/var-imp.hpp#L52),
   [constructors](../../gecode/int/var-imp/delta.hpp#L42), and
   [public static readers](../../gecode/int/var-imp/int.hpp#L300).

5. Post `Rel::EqDom<NarrowView,NarrowView>::post(home,x,y)`, handling
   `ES_FAILED` through the normal posting convention, and reach `status()`.
   Posting performs equality or bound tells and installs a `PC_INT_DOM`
   subscription when needed. Propagation uses scalar equality/bounds, then
   `ViewRanges`, `inter_r`, and `narrow_r` with `shared(x,y)` determining
   dependency. These are the exact required view operations, visible in
   [EqDom::post and propagate](../../gecode/int/rel/eq.hpp#L176).

6. Once stable and branchable, obtain the brancher's int-valued choice and
   clone the Space. In the clone, update every stored handle/view through
   `NarrowVarImp::copy`, including aliases in the propagator and brancher.
   Commit alternative 0 with `eq(home,value)` and alternative 1 with
   `nq(home,value)`. Convert a failed modification event to `ES_FAILED`,
   otherwise `ES_OK`; call `status()` to propagate. A simple driver may obtain
   the choice before its explicit clone. DFS itself may clone the stable
   Space before recording its choice; both orders must work.

7. Archive and decode the choice using the existing format. `Choice::archive`
   writes the brancher identity, `PosChoice::archive` writes position, and
   `PosValChoice<int>::archive` writes value. Space routes decoding by brancher
   identity; `NarrowBrancher::choice(const Space&,Archive&)` then reads
   `int position; int value; e >> position; e >> value;` and returns
   `new PosValChoice<int>(*this,2,position,value)`. Validate private positions
   and value range before use. Do not read the identity again in the brancher.
   See [choice archive](../../gecode/kernel/branch/view-val.hpp#L159),
   [position archive](../../gecode/kernel/branch/view.hpp#L130), and
   [existing decoder](../../gecode/kernel/branch/view-val.hpp#L278).

8. Run ordinary sequential DFS recomputation: clone a saved stable Space,
   replay recorded alternatives with `commit`, propagate at the existing
   fixpoints, and continue. Replayed choices contain values and positions,
   never owner or buffer addresses. DFS replay ordinarily uses saved Choice
   objects; archive round-trip is a separate requirement. The existing paths
   are [DFS::next](../../gecode/search/seq/dfs.hpp#L97) and
   [Path::recompute](../../gecode/search/seq/path.hpp#L229).

## Clone and recovery contract

Sharing event semantics is necessary but does not prove heterogeneous copying.
The tentative owner derives directly from `IntVarImpBase`, alongside
`IntVarImp`. Both therefore have the exact
`VarImp<IntVarImpConf>` base. The existing configuration has `idx_c=0`,
`idx_d=-1`, the integer event lattice and its modification-event bits; see
[IntVarImpConf](../../gecode/kernel/var-type.hpp#L307) and
[generated base notification](../../gecode/kernel/var-imp.hpp#L243).

Concrete copy dispatch stays typed. `NarrowVarImp::copy(home)` must return
`static_cast<NarrowVarImp*>(forward())` if already copied, otherwise call its
own `perform_copy(home)`, which constructs `NarrowVarImp(home,*this)`.
Repeated narrow aliases must resolve to the same narrow destination. Ordinary
handles continue invoking `IntVarImp::copy`. The existing typed entry points
are [VarImpVar::update](../../gecode/kernel/var.hpp#L116),
[VarImpView::update](../../gecode/kernel/view.hpp#L567), and
[IntVarImp::copy](../../gecode/int/var-imp/int.hpp#L1614).
An `IntView`-derived narrow facade would retain the wrong concrete pointer/copy
contract and is excluded.

The source supports this more limited shared-slot argument:

- The common-base copy constructor saves subscription state in the destination,
  marks the source forwarding pointer and registers the source on the
  destination's `vars_u[idx_c]` list when it has an indexing structure. It
  instead registers sources without one on `vars_noidx`. See
  [VarImp copy construction](../../gecode/kernel/core.hpp#L4387).
- On success, `Space::_clone` resets the no-index sources through its existing
  no-index base path. `Space::update` dispatches the integer list to
  `VarImp<IntVarImpConf>::update`. That loop saves the next source, follows
  its forwarding pointer and repairs subscriptions through the common base.
  It does not call `IntVarImp::perform_copy` or downcast owners to `IntVarImp`.
  The per-owner repair restores source subscription/index fields and maps
  propagator/advisor subscriptions to copied actors. See
  [base update](../../gecode/kernel/core.hpp#L4733),
  [list dispatch](../../gecode/kernel/var-imp.hpp#L503), and
  [clone completion](../../gecode/kernel/core.cpp#L838).
- Actor copies precede completion of the derived Space copy. Propagator and
  brancher constructors establish actor forwarding; `Council::update` copies
  advisors, records source advisor links early and restores them on its own
  failure path. Clone completion restores source actor/advisor links. See
  [Space copy construction](../../gecode/kernel/core.cpp#L724) and
  [Council::update](../../gecode/kernel/core.hpp#L4052).
- A narrow external clone must copy only live pairs to independent Space-local
  storage. Its base constructor registers forwarding before its pair allocation
  can fail, just as the current integer copy does. Initialize destination pair
  state before allocation so recovery can safely use its constructed base.
  A failure inside `Space(Space&)` invokes `recover(source)` and releases its
  memory. A later failure in a derived Space constructor reaches the partial
  clone destructor, which also recovers the source. Disposal-array allocation
  has its own recovery path. See
  [ordinary integer copy](../../gecode/int/var-imp/int.cpp#L928),
  [partial clone destruction](../../gecode/kernel/core.cpp#L209), and
  [Space::_clone](../../gecode/kernel/core.cpp#L794).
- `Space::recover` disposes copied actors/local objects, restores source
  actor/advisor links, resets the no-index list and invokes common-base
  recovery for indexed integer owners. Base recovery restores the saved source
  subscription fields from the forwarded destination. Partial-clone disposal
  also has special handling for subscriptions/disposal registration. See
  [Space::recover](../../gecode/kernel/var-imp.hpp#L519),
  [recover_noidx](../../gecode/kernel/var-imp.hpp#L490), and
  [VarImp::recover](../../gecode/kernel/core.hpp#L4822).

These definitions make shared configuration plausible; they do not exercise
the proposed owner. A future prototype must prove mixed ordinary/narrow lists,
same-owner aliases, indexed and no-index owners, actor/advisor subscriptions,
independent exact-live buffers, and source reuse after failed clones. Include
failure during an owner copy after forwarding registration and failure during
derived-Space member updates after some owners have already copied. Recover,
then mutate, propagate and clone the original successfully. The no-index path
uses the kernel's existing layout assumptions, so it needs explicit mixed-owner
coverage even with the exact shared integer base. This is a future implementation
gate, not unfinished work for task077. Do not resolve a failure with tags,
another slot, a wider ordinary owner or a narrow facade over `IntView`.

## Numerical walkthrough and future-width limits

| Quantity | Tentative static16 contract |
| --- | --- |
| Stored endpoints | Signed16, checked before every narrowing store |
| Values and cached-query results | `int`, including scalar tell arguments |
| Inclusive width and cardinality | `unsigned int`; equal only for an interval |
| Range counts and capacities | `unsigned int`, independent of endpoint width |
| Ascending value rank | Unsigned count, distinct from a value or mask position |
| Inline mask and base | 64-bit lane and `int` base, offsets checked in 0..63 |
| Intermediate calculations | Promote before subtraction, adjacency, multiplication and mask placement |

`Int::Limits` deliberately permits sign changes in ordinary arithmetic
(`max=INT_MAX-1`, `min=-max`); see
[Limits](../../gecode/int.hh#L110). The private full signed16 experiment instead
stores `-32768` but computes its negation as the `int` value `32768`. That value
cannot be stored as a signed16 endpoint. No narrow negation view is included.

- Contiguous `[-32768,32767]` has width and cardinality **65536**, one range
  and bounds storage. Calculate `int(max)-int(min)+1` before converting to
  `unsigned int`; 16-bit cardinality would wrap. Reject constructor or
  replacement endpoints `-32769` and `32768` before casts. Compare scalar
  tells against promoted bounds first: `lq(40000)`, `gq(-40000)` and
  `nq(40000)` are no-ops; `gq(40000)`, `lq(-40000)` and `eq(40000)` fail.
  Never let a wrapped tell value enter a pair or mask calculation.
- `{62,64,66}` has cardinality 3, inclusive width 5 and three ranges. Its
  extrema lie in different aligned 64-value blocks, so it remains external
  despite its small span. Ranks are 0,1,2; they are not offsets 62,64,66.
  Removing 62 gives `{64,66}`, which fits base 64 with mask positions 0 and 2.
  The current aligned admission policy remains unchanged.
- `{-32768,32767}` has cardinality 2, width 65536 and two external singleton
  pairs. A sparse domain is not necessarily a small-span domain. Compute the
  signed difference after promotion; do not truncate a difference into signed16.
- Future values `{2^40+1,2^40+3}` would have cardinality 2, width 3 and fit
  one aligned block with a sufficiently wide base and positions 1 and 3.
  `{0,2^40}` has cardinality 2 but width `2^40+1`, requiring external storage
  under this policy. Both examples are outside the proposed int-valued slice.
  Wider values do not require wider mask lanes, but would require wider bases,
  endpoints, deltas and iterators.
- A full signed8 interval has cardinality 256, not an 8-bit count; bounds still
  need no pair buffer. For signed16 cardinality 65536, valid ascending ranks
  end at 65535 and the exhausted forward rank is 65536. Existing negative
  rank traversal can decrement unsigned rank zero at exhaustion; its result
  is unusable after the iterator returns false. Do not narrow ranks to endpoint
  types or treat a wrapped exhausted rank as a valid support index.
- `RawBitSetBase` reserves `size+1` bit positions and sets position `size` as
  a sentinel. Cardinality 65536 therefore needs position 65536 in addition to
  the value ranks; a cardinality-64 rank bitset needs 65 positions. Public
  `BitSetBase::get` still requires an index below logical size. This differs
  from an inline mask, whose 64 bits represent values without that sentinel.
  See [bitset allocation](../../gecode/support/bitset-base.hpp#L440) and
  [support/rank traversal](../../gecode/int/linear/int-dom.hpp#L177).
- `Support::low_mask_64(0)` is zero and `low_mask_64(64)` is all ones. Never
  evaluate `1ULL << 64`, shift a full mask by 64, or decode an empty mask as
  a value. Establish nonempty state and checked offsets first. Use the existing
  [mask helper](../../gecode/support/int-type.hpp#L165), with promoted
  `value-base` calculations as in the current owner.
- `100000*32767 = 3276700000` exceeds signed32. Use
  `static_cast<long long>(100000) * value`, not a cast of the already computed
  product. A widened product does not make sums safe: retain addition,
  subtraction and residual overflow checks. Existing
  [Linear::precision](../../gecode/int/linear/int-post.cpp#L77) promotes
  products and checks accumulated/residual bounds. Linear propagation is
  outside this equality slice.

Existing `ToValues` stores `int cur/max` and increments `cur` before checking
exhaustion; full signed16 endpoints leave room for that increment. It is not
a generic 64-bit iterator. Likewise, `SupportIter<Val>` keeps its coefficient
and current value as `int` while `Val` widens residual arithmetic. Long-long
DomEq is therefore not evidence for 64-bit variables. See
[ToValues](../../gecode/iter/ranges-values.hpp#L42) and
[SupportIter](../../gecode/int/linear/int-dom.hpp#L98).
Future full-width cardinality, `size+1`/allocation arithmetic, signed endpoint
differences, residual products/sums and rank exhaustion need separate policies.
The archive currently stores unsigned-int words; its int operators convert on
write/read, and the listed overloads provide no long-long value format. Signed16
choices should reuse and verify the int round-trip, including negative limits.
A future 64-bit archive needs its own encoding. These are future-width hazards,
not established defects in current supported domains. See
[archive operators](../../gecode/kernel/archive.hpp#L196).

## Marginal memory value from saved evidence

Use [compact-010's width assessment](../compact/background/width-specialized-intvars.md)
for its existing allocator-rounded projections; do not repeat or reinterpret
its table. A narrower pair can shrink only a residual external buffer. Bounds
and inline populations have no such buffer. Pair-width savings overlap inline
coverage, so the parent's pair-only projections cannot be applied to every
domain in the word candidate.

[Task069](../../misc/compact-inline-word/task069/README.md#observed-populations)
counted the task052 candidate reconstructed by task059, with its counting patch
and no task064–068 changes. Its population is five fixed searches through their
first solution, including construction/posting and teardown. It is not a fresh
measurement of this note's baseline or a signed16 eligibility survey.

P0802 (reified black-hole 0, restoration 8/2) requested **191736 pair bytes in
6872 clone allocations**, versus **1592 bytes in 50 search-time allocations**
and none in construction/posting. Its owner calls include bounds, word and
external storage. The other four models—B140 kakuro, B164 magic-sequence,
B230 queens and A006 qcp—requested **no pair buffers in any phase**; B230 also
used the separate candidate's two-word mode. These saved observations motivate
checking residual clone buffers, but do not show that any endpoints fit signed16,
establish time shares or estimate savings for other models.

Keep three quantities separate in a future measurement: working capacity,
exact-live clone count and allocator-rounded reserved bytes per request.
Endpoint payload savings alone do not establish Space peaks, RSS or runtime.
The proposed owner's actual layout, cursor layout, code instantiations and
complete equality/search costs remain unmeasured. The
[October20 reassessment](compact-word-2026-10-20-review.md#integer-width-is-a-related-separate-decision)
retains the same overlap and non-adoption boundary.

## One bounded future experiment, requiring separate authorization

Authorize at most one private static16 candidate with the five components above:
owner, typed handle, typed view, forward cursor/`ViewRanges` specialization, and
small brancher. Use one private executable, compiling the narrow code once and
linking existing matching Gecode libraries. Keep its files in an experiment
directory outside installed headers and ordinary library source inventories.
Reuse the already-templated binary equality and `PosValChoice<int>`. Do not
start a width family or share a new generic owner hierarchy with ordinary code.

The boundaries are CMake's
[`GECODE_INT_SOURCES`](../../cmake/GecodeSources.cmake#L53), Autotools
[`INTSRC0`/`INTHDR0`](../../Makefile.in#L322), and the
[`.vis` generator rules](../../Makefile.in#L1437) using `misc/genvarimp.py`.
The proposal shares `IntVarImpConf`; it needs no new `.vis` entry, generated
configuration or clone slot. A private target can bound this experiment's
cost, but cannot establish the cost of a future installed, exported API.

Freeze the future candidate/control, finite semantic cases and comparison budget
before running it. One attempt should report these acceptance requirements:

1. Construction/query/tell cases above, bounds/word/external transitions,
   equal-cardinality replacement, dependent input through the final consumed
   increment, exact events/deltas, failure and no-op behavior. Reuse focused
   existing checks and a small private driver where needed, rather than adding
   one permanent test per example. Use assertions and applicable sanitizers.
2. Mixed ordinary/narrow cloning with repeated aliases, indexed and no-index
   owners, subscriptions and advisor copies; independent exact-live buffers;
   pair-allocation and partial-derived-Space failure followed by successful
   reuse of the source. This must prove the clone contract above without new
   kernel machinery. Archive round-trip must include -32768 and 32767, then
   commit both alternatives and check DFS full-copy and recomputation routes.
3. Actual owner/cursor sizes and external pair payload/reserved bytes, keeping
   capacity, live count and rounding separate. Ordinary `IntVarImp`, cursors,
   source paths and hot callers must retain their existing layout and behavior;
   inspect the matched ordinary callers and report any changed generated code.
   Private isolation alone does not prove future supported-API neutrality.
4. A fixed homogeneous equality/search comparison against ordinary int-valued
   controls using identical domains and matched search work. Include bounds,
   inline and residual external cases. Runtime collection requires the existing
   timing admission and separately agreed budget; unavailable timing remains
   missing evidence, not a pass. Do not reopen task069's spent count budget or
   change compact-word's qualification criteria.
5. Incremental and clean build cost, executable/library text and export changes
   under matching configuration. Report the extra equality instantiation and
   private translation-unit cost separately from ordinary library costs. Any
   later supported API would need its own installation/export and instantiation
   assessment.

Stop this attempt if it needs runtime width tags, another kernel slot, larger
ordinary owners, an `IntView`-derived facade, broad propagator templating,
automatic width selection or cross-width coercion. Record a failed or missing
gate without extending the experiment automatically. Task077 performs none of
these implementation, build, test or measurement steps and leaves compact-010's
deferral and compact-word's existing acceptance decisions in force.
