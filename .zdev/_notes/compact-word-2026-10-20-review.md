# Compact-word reassessment — 20 October 2026

The representation is worth retaining as an experiment. It has demonstrated
memory savings and a substantial whole-search win on a suitable workload, but
it has not demonstrated a generally acceptable performance tradeoff. The next
step should reduce the distance between the existing experiments and a finite
decision. Another representation, general container layer, or broad tuning
campaign would increase that distance.

This assessment inspected clean branch HEAD
`7fdb1c1baf0630cb49792c13765c0c049e4bc0f2`, the retained task052 candidate,
saved results, and three independent read-only reviews. No solver execution,
build, timing, benchmark, or new counting run was performed. Source findings
were checked against the cited implementations. Numerical results below are
historical observations of their named candidates, not new measurements of HEAD.

## What exists

There are three distinct assets:

1. The pair-only parent at `b69e49bd5cf312dc0ecfc5b56a1c4529ef97a19f`.
2. This branch's checked-in bounds/pairs/one-word implementation.
3. The separate bounds/pairs/one-word/two-word candidate reconstructed by
   [task059](../../misc/compact-inline-word/task059/README.md), plus independent
   task064–068 patches. The experimental baseline has later consumer and
   correctness repairs that cannot be inferred from the phrase "two words."

The queue before this review had 67 done tasks and seven open tasks. Done often
means a bounded experiment or assessment completed. It does not mean the
result was installed or passed adoption. Task052 and task058 remain NOT READY.
Task061 is the attended measurement-policy decision; 062–063 implement and
exercise that policy. Tasks072–074 select, check portability, and screen the
candidate. Task035 is the separate full-qualification gate.

## Why the design remains credible

The design chooses storage according to the current shape of a domain:

| Shape | Storage and useful property | Remaining cost |
| --- | --- | --- |
| One interval | Cached bounds/cardinality, no auxiliary buffer | Common operations must remain cheap despite the other representations |
| Fragmented values within one aligned 64-value block | One inline mask | Build masks from ranges; decode runs for range consumers |
| Fragmented values within one aligned 128-value block, in the experiment | Two inline masks in the existing payload | Cross-word decoding, mode dispatch, consumer fallback |
| Wider fragmented domain | Contiguous canonical endpoint pairs | Allocation, binary lookup, movement, copying and rebuilding |

The current owner is 64 bytes and the general range cursors are 24 bytes on the
inspected platform. Pair entries are eight bytes instead of the historical
16-byte XOR nodes. Bounds and inline domains avoid auxiliary pair buffers.
External clones allocate only the live pairs, while working buffers use the
established 1.5 growth and below-quarter contraction rules. These are meaningful
representation properties, supported by the
[structural checks](../../misc/compact-inline-word/task028/README.md#correctness-and-memory).
They do not by themselves establish smaller whole-process memory or faster search.

The algorithmic tradeoff is also sound. With r external ranges, membership uses
binary search; a deletion can still move O(r) pairs. External copying and full
traversal are O(r). A fixed one/two-word scalar membership or deletion takes
bounded mask work. Building from r ranges still reads those ranges, and a
range consumer must decode each represented run. General range tells also
consume their input: calling them "constant time" because storage is inline
would be wrong. See `find_first_max_ge`, `find_point`, `med`, and the cursor
implementations in [int.cpp](../../gecode/int/var-imp/int.cpp) and
[int.hpp](../../gecode/int/var-imp/int.hpp).

The strongest positive historical result is
[task044's queens 8/2 comparison](../../misc/compact-inline-word/task044/README.md#results-and-retention):
two-word search was 43–44% faster than its pinned one-word current control and
32–34% faster than XOR. Executed instructions also fell. The same experiment
made kakuro 11–12% slower than current, while other model effects were smaller
or uncertain. This is evidence that the mechanism can pay off, with a material
common-path cost to solve.

The literature supports the design question, without answering it for this
branch. Schulte and Carlsson's *Finite Domain Constraint Programming Systems*,
§14.2.2, distinguishes range sequences and bit vectors by operation and domain
shape. Ingmar and Schulte's *Making Compact-Table Compact*, §4, shows why live
mutable state must be compact for copying, and why narrower indices and
specialization at copying can help. Its table-support bitsets are different
objects from these integer domains; its measured speedups do not transfer.
See the [handbook chapter](https://www.dcs.gla.ac.uk/~pat/cpM/papers/CP_Handbook-20060315-final.pdf)
and [Compact-Table paper](https://chschulte.github.io/papers/ingmarschulte-cp-2018.pdf).

## What still prevents a performance conclusion

[Task028](../../misc/compact-inline-word/task028/README.md) failed qualification
for its pinned one-word candidate: 44 ancillary failures and 16 mandatory XOR
model failures. Later repairs matter, so these numbers are not a verdict on
every later source. They are strong counterevidence to general acceptance.

[Task052](../../misc/compact-inline-word/task052/README.md) recorded 29 passes,
five failures, 695 inconclusive decisions, and two errors among 731 candidate
comparisons. The separate eleven references and eight unsupported cells must
not be counted as candidate successes. Its five failing keys were P0802/XOR,
word-forward/current, word-backward/pair, bounds-forward/XOR, and isolated
external endpoint/current. A large mostly inconclusive panel supplies little
selection power. It is not evidence that 695 cases probably passed.

Both the original and quiet rerun A/A pilots remained not-usable. The rejection
can be triggered by small directional differences between identical binaries.
Task060's exact example is useful: the quiet word row has a ratio of separate
medians of 1.01247, but a paired effect of 0.99875 and seven faster pairs.
These statistics answer different questions. Neither a broken clock nor a
specific host cause has been established.

[Task060](../../misc/compact-inline-word/task060/README.md) already supplies a
finite prospective pilot proposal. My recommendation is to decide that proposal
in existing task061 for pilot-only use, keeping A/B and qualification rules
separate. Resolve one wording ambiguity there: intermediate calibration
launches may need to be shorter than the target duration while determining
work; successful calibration, warmups, and samples have their chosen floors.
The chosen policy must state what happens at each stage. Do not invent another
policy task or implement an interpretation before the choice is recorded.

The proposal's fixed samples, practical equivalence band and finite retry
allowance are an improvement over indefinitely seeking directional stability.
Its assumptions and limitations remain real: paired-log equivalence does not
bound error in a ratio-of-separate-medians decision. A usable A/A pilot would
establish permission to attempt the specified comparison, not validate all
future measurements or forgive a regression.

Kalibera and Jones recommend allocating repetition where uncertainty arises
and reporting effect-size uncertainty; Curtsinger and Berger show why code,
stack and heap layout can affect native measurements. These support caution
about small effects and static instruction arguments. They do not diagnose
this host or justify introducing layout randomization here. See
[Rigorous Benchmarking in Reasonable Time](https://kar.kent.ac.uk/33611/)
and [STABILIZER](https://people.cs.umass.edu/~emery/pubs/stabilizer-asplos13.pdf).

## What the new counts do and do not tell us

[Task069](../../misc/compact-inline-word/task069/README.md) makes several
directions less speculative:

- Queens B230 executes 12,831 two-word owner calls, but no DomEq support work.
  None of the five models executes two-word or long-long DomEq supports.
  Positive controls exercise those hooks. Task070's decision to defer physical
  two-word support storage is therefore justified for this panel.
- P0802 executes 419,172 negative seeks, 9,323 rank-support allocations, and
  substantial one-word/bounds work. These are work counts, not time shares.
  Task065 only changes negative two-word resets and cannot directly repair
  this recorded P0802 support path.
- P0802 requests 191,736 pair bytes across 6,872 clone allocations, compared
  with 1,592 bytes in 50 search-time allocations. Clone traffic deserves
  attention, but these logical requests do not identify its runtime share.
- B164 is bounds-only in these owner calls, while A006 is heavily one-word.
  Benefits on two-word updates cannot explain away common-path penalties.

Memory accounting needs the same care. The saved task052 queens8/2 candidate
has zero pair requests and a smaller active-chunk peak, yet 122 chunk-heap
requests versus 63 for current. The amounts, allocator reuse, traffic and peaks
are different quantities. See [memory-diagnostics.json](../../misc/compact-inline-word/task052/memory-diagnostics.json).
"Fewer domain allocations" is supported in this case; "fewer allocations
everywhere" is not.

Element also explains why domain cloning is only part of restored work. Its
copy constructor resets its linked-support state; propagation can rebuild and
sort that state. See [element/int.hpp](../../gecode/int/element/int.hpp), the
copy constructor around line191 and initialization around line329. This is a
real mechanism, not a demonstrated cause of the P0802 regression. Copying or
caching those lists would introduce another lifetime tradeoff. The existing
bounded counting proposal should remain conditional on a need to discriminate
that mechanism, rather than becoming an automatic repair task.

## Which complexity earns its place

Space-local ownership, independent clones, ordered iteration, copied inline
snapshots, input-dependent writes, and exact notification contracts are useful
complexity. Bounds/external cursors borrow storage; inline cursors own snapshots.
Dependent tells must preserve owner visibility through every increment they
actually consume. `narrow_r` replaces, whereas `narrow_v` intersects. A changed
replacement can preserve cardinality. Scalar bound deltas and general
iterator-result deltas have intentionally different contracts.

The external writers preserve unread source pairs before overwriting them and
detach output when needed. Their longer code is not by itself grounds for a
common writer abstraction. Such a rewrite would have to preserve their movement
bounds, unchanged paths and dependency behavior. No current evidence justifies
that undertaking.

Some documentation does need correction. The comments around `IntVarImp::dom`
and its union still describe storage through `_pairs`, although the tag selects
another active union member in word mode. Successful stable external storage
also has a stronger admission invariant than `consistent()` checks: temporary
writer buffers need not satisfy it. Put those contracts beside their fields
and operations. This is a small comments-only task, not another architecture
framework or invariant checker.

The experimental cursor variants illustrate why local simplicity is not enough.
[Task067](../../misc/compact-inline-word/task067/README.md) removes endpoint
packing but grows the complete int DomEq frame from 576 to 624 bytes.
[Task068](../../misc/compact-inline-word/task068/README.md) gives bounds a short
exit, but both complete DomEq bodies grow and the long-long frame grows from
176 to192 bytes. These are static observations, not dynamic spill counts or
runtime conclusions. Keep both variants separate until complete callers can
justify the extra layout and dispatch obligations.

## Integer width is a related, separate decision

The parent already completed
[compact-010](../compact/tasks/010-reassess-width-specialized-integer-variables.md).
Its [width assessment](../compact/background/width-specialized-intvars.md)
found substantial allocator-rounded savings for 8/16-bit endpoint pairs, but
deferred the feature because API, arithmetic, build/text size and instantiation
costs remain unbounded. Repeating that memory table would add little.

Contiguous endpoint pairs are the main enabling asset for narrow storage:
pointers no longer dominate each range entry. Inline words complement it by
avoiding pair allocation for suitable shapes. Their savings overlap. A domain
already stored inline has no external pair buffer left for narrow endpoints to
shrink. Thus the parent pair-only projections cannot be applied unchanged to a
word-heavy population.

Keep value width, domain span/cardinality, mask-lane width, storage indices,
and arithmetic width distinct. A future 64-bit-valued domain near 2^40 can fit
one 64-bit mask; `{0,2^40}` cannot, despite containing only two values. A full
8-bit interval is still most compact as bounds. Smaller allowed values alone
do not shrink a 64-byte owner, and wider values do not require wider bitmap lanes.

The present public values, range endpoints, bases and deltas use `int`;
cardinality and ranks use unsigned integers. `SupportIter<Val>` keeps `int`
coefficients/current values even with long-long residual arithmetic. Testing
both residual arithmetic widths does not establish 64-bit integer variables.
The signed difference calculations, `long long` promotion assumptions, rank
sentinels, cardinality-sized allocations, archives, and two-word tagged cursor
base all require separate review when values widen. These are future extension
constraints, not newly established current overflow bugs.

The useful new task is a concrete design for one static 16-bit feasibility
slice, using promoted ordinary arithmetic, and tracing construction → tells →
clone/forwarding → delta → one homogeneous constraint → branching/recomputation.
It should inspect whether the existing clone slot can handle that slice and
name unresolved proof obligations. It should propose API signatures and build
membership, while keeping ordinary IntVar unchanged. Runtime width tags,
pre-templating all propagators, cross-width coercion and a 64-bit implementation
are outside that task. The output is a proposal for a future implementation,
not approval of a new supported variable family.

## A finite next sequence

Add only three tasks:

1. Correct the nearby representation and cursor contract comments.
2. Extract the untimed assembly of064–066 from task072. Reconstruct the existing
   baseline and combine the three small patches, preserving their individual
   evidence. Reuse the focused semantic checks once on the combination. Finish
   as assembled and runtime unqualified. If integration requires a new algorithm
   or breaks a component's premise, retain the patches and report that specific
   interaction instead of starting another tuning search.
3. Specify the static narrow-width feasibility slice described above. Reuse
   compact-010; investigate the remaining source boundaries and the overlap of
   pair-width and inline savings.

Keep the rest in existing tasks. Task061 owns the explicit policy choice.
Task072 consumes the assembled artifact, compares viable individual variants
where needed, and owns measured selection;067/068 are optional separate
experiments there. Its first targeted comparison should retain the five known
failure families, the queens benefit case, and affected complete-consumer
controls. Task074 retains its existing screen and Task035 its separate gate.
This review changes no numerical acceptance criterion or mandatory coverage.

A required failure or an unusable finite pilot is a legitimate stopping result.
Do not automatically generate another generic investigation. A follow-up must
name a newly supported mechanism that the previous attempt did not answer.
If the combined candidate still taxes bounds or common consumers enough to fail
acceptance, retain the experiment and preserve reusable pair/storage work. The
future width idea should not become a reason to carry an unqualified default
runtime cost indefinitely.

The reviewed additions were imported as
[075: source contracts](../compact-word/tasks/075-clarify-the-current-storage-and-cursor-contracts-beside-the.md),
[076: untimed assembly](../compact-word/tasks/076-assemble-the-three-prepared-non-cursor-patches-without-timin.md),
and [077: static narrow slice](../compact-word/tasks/077-specify-one-static-narrow-integer-feasibility-slice-for-futu.md).
Task072 now depends on076 and consumes its preparation. Task061 carries the
calibration distinction; task035's brief references were refreshed. All three
new tasks are open; this review implemented none of them.

## Research trail and limits

CPKB status was checked once and was fresh at snapshot
`generation-df7d4771b311571a3d5ab71912da6b18c832c596546c8c0456c0ade971cf0181`.
The local source pages were read for
`2006-schulte-finite-domain-constraint-programming-systems` (§14.2.2),
`2009-reischuk-maintaining-state-in-propagation-solvers`, and
`2018-ingmar-making-compact-table-compact` (§4), with original extracted
passages checked for the 2006 and 2018 representation arguments. The KB was read-only; its
reviewed Gecode6.4.0 guide is historical context, not the source identity of this
branch. Primary web sources supplied the linked papers and measurement research.

This is an architecture, evidence, and planning assessment. It is not a new full
correctness audit or fresh performance qualification. Linux/x86-64, Windows,
leak detection on this Darwin setup, and broader workload demand remain limited
by the existing records. No new semantic defect was established in this review.
