# Compact integer variable domains

## Objective

Replace the private XOR-linked sparse-domain representation in `IntVarImp`
with compact contiguous storage of canonical `(min,max)` pairs. A one-range
domain keeps its bounds inline and has a null range-array pointer, so ordinary
bounds-only variables allocate no auxiliary storage.

As an area-wide completion condition, audit production and generated Gecode
source for any other predecessor/successor XOR-linked list and replace every
confirmed survivor. This condition does not classify ordinary singly linked
lists or non-list pointer encodings as XOR-linked lists.

Success means that the new representation is suitable as the Gecode 7
baseline: public integer-domain behavior and modification events are unchanged,
cloning and batch recomputation remain correct, sparse storage uses Gecode's
space memory directly, and representative solver workloads show an acceptable
time profile under both copy-heavy and recomputation-heavy search. Allocated
sparse-domain storage must meet the structural compactness gate; whole-model
memory is supporting diagnostic evidence rather than a required percentage win.

## XOR-linked-list audit

The completed tracked-source audit covers production headers and implementations
under `gecode/`, checked-in generated source, and generators/templates under
`misc/`. An XOR-linked list means one stored link is predecessor XOR successor
and traversal in either direction requires the adjacent pointer.

| Candidate | Ownership, traversal, cloning, and consumers | Classification |
| --- | --- | --- |
| Historical `IntVarImp::RangeList` on `main` | Space free-list nodes; forward and backward traversal required the adjacent node; clones rebuilt an independent node chain; integer-domain tells and `IntVar`/`IntView` range iterators consumed it. | The sole confirmed XOR-linked list. Commit `cb63df62b4` replaced it with canonical Space-owned contiguous `RangePair` storage and independent exact-live cloning. |
| `Int::ViewValGraph::CombPtrFlag` | A Space-region graph edge stores its two fixed endpoints and a used flag; the known endpoint recovers the other. Separate `_next_edge` and `BiLink` fields provide graph adjacency. Distinct, nvalues, and GCC graph algorithms consume it. | Endpoint-pair encoding, not a linked list. |
| `ViewValGraph::BiLink` | Separate `_prev` and `_next` fields form an ordinary circular bidirectional list. | Ordinary doubly linked structure. |
| `Gecode::RangeList` | A `FreeList`-backed, Space-allocated range container with one successor link; forward traversal needs no adjacent pointer. Tracing, cached views, and `ValSet` copy or consume it. | Ordinary singly linked list. |
| Gist child state, Compact-Table advisor state, trace actor identity, and `Support::MarkedPointer` | Pointer values share low bits with tags or state; none represents neighboring list nodes. | Tagged-pointer/state encodings. |
| Boolean expressions, modification-event tables, hashes, lexer/generated scanner text, regexes, and mathematical comments | Integer/Boolean XOR or non-code caret syntax; `var-type.hpp` is reproduced from the checked-in `.vis` inputs by `misc/genvarimp.py`. | Non-pointer logic or syntax. |

No predecessor/successor XOR-linked list remains in tracked Gecode production or
generated source on the compact branch. The historical `IntVarImp` owner has
been replaced, and the retained candidates above are intentionally outside that
classification.

## Boundaries and non-goals

- The primary implementation scope is `IntVarImp`'s private sparse-domain
  storage and the code that directly implements or exposes it. Also audit all
  Gecode modules and generators for another link field that stores predecessor
  XOR successor. Any confirmed survivor is in scope for a bounded replacement
  or task split. Do not replace the unrelated generic `Gecode::RangeList` used
  by tracing and set support: it is singly linked, not an XOR-linked list.
- Preserve integer-domain behavior, forward and backward range iteration,
  value iteration, delta semantics, propagation conditions, and the meanings
  of all `ME_INT_*` events. Gecode 7 may include motivated public source
  cleanup around `IntVar` and `IntView`; such changes must simplify the final
  interface, be reviewed explicitly, and be documented rather than emerging as
  incidental fallout from the storage port.
- Preserve canonical domains: ranges are ordered, non-empty, disjoint, and
  non-adjacent; cached cardinality and outer bounds agree with them. Sorted
  compact ranges are the representation goal; do not use the unordered
  swap-to-prefix update technique from Compact-Table.
- Keep iterator updates safe under external dependence and in-place overwrite.
  Independent tells use bounded per-call rescue storage, then allocate and adopt
  exceptional final output when needed. No finite rescue bound covers arbitrary
  splitting. Dependent tells keep the old domain readable until the input is
  exhausted; small complete results may use automatic storage before spilling.
  Keep routine input/source materialization out of the hot path.
- Do not use `std::vector`, an STL allocator adapter, a shared array, or another
  pre-existing array container for live domain storage. The implementation owns
  a small purpose-built pair buffer using `Space::alloc`, `Space::realloc`, and
  `Space::free`.
- Do not introduce shared mutable range buffers between variables or spaces,
  heap ownership, or a new `AP_DISPOSE` protocol unless a separate measured
  investigation demonstrates that space allocation is unsuitable.
- Do not import a trailing-oriented reversible-domain design into this local
  state. The pair buffer needs no trail, timestamps, reversible limit,
  copy-on-write ownership, or undo protocol. Algorithms from trailing solvers
  are relevant only after their copying and recomputation costs are rederived.
- Width-specialized integer variables are not required for the initial compact
  representation. Once that representation passes its own correctness and
  performance gates, this area evaluates them and records a decision only. It
  does not commit their implementation to this pull request or to a separate
  one. Do not template or generalize the compact implementation merely to
  anticipate that possibility.
- Do not redesign propagators or consumers merely because storage changes.
  Consumer changes require a correctness need or measured performance reason.
- Bounds-only variables are the dominant case. Keep the base `IntVarImp`
  footprint unchanged when practical. Any size increase requires explicit
  layout evidence and model-level time and memory measurements; it is not an
  incidental implementation trade-off.
- Feature-specific microbenchmarks, model runners, and instrumentation are
  development tools, not new maintained project surfaces. Remove them before
  merge after recording the evidence needed for review.
- Updating the Modeling and Programming with Gecode material to explain integer
  domains is part of this area. The maintained RST source is in the separate
  `/Users/zayenz/gecode/mpg` repository; the existing implementation-oriented
  material is in `rst/content/variables/index.rst`. This area prepares and
  verifies a draft there but does not commit or integrate the MPG change.

## Terms and settled decisions

- **Bounds mode:** the variable stores its current minimum and maximum inline;
  the external pair pointer is null and no auxiliary allocation exists.
- **Sparse mode:** the inline bounds remain authoritative for `min()` and
  `max()`. The external pointer owns one contiguous space-allocated buffer
  containing every complete active range pair, including the duplicated outer
  endpoints. Range count and capacity are explicit.
- **Native storage:** capacity management is implemented as a small private
  `IntVarImp` facility over Gecode space allocation, not as a general container.
  Raw pair-buffer allocations use the Space bump path and do not directly reuse
  returned pair buffers. Returned cells can serve shared free-list or slack
  activity. Repeated growth can still raise the Space high-water mark, which is
  measured separately from requested pair bytes and shared-pool refills.
- **Capacity policy:** a working sparse buffer starts with capacity two and
  grows by 1.5 times, rounded up. Cloning is the primary compaction point and
  allocates exactly the live pair count. The selected live-shrink policy
  considers contraction only after range count falls and occupancy is strictly
  below 25%; it targets max(2,ceil(1.5*live_count)) capacity. Endpoint-only edits,
  no-ops, failures and unchanged range counts do not trigger contraction.
  One-range results still become inline bounds immediately. This supersedes
  compact-020's earlier eager shrink proposal. Contraction copies to a smaller
  buffer but cannot lower a Space high-water mark already reached.
- **Restoration model:** domains are ordinary mutable state local to one
  `Space`. Search restores them by independent cloning and batch recomputation,
  not by undoing tells. Representation choices must jointly account for live
  bytes, clone bytes and time, and tell work replayed during recomputation.
- **Cloning:** each clone receives independent storage. It copies live pairs and
  chooses capacity from a deliberately measured clone policy; it does not copy
  unused source capacity by default and never shares mutable domain memory with
  its source.
- **Iteration:** bounds mode exposes the inline pair. Sparse forward and
  backward iterators are pointer-based cursors over contiguous pairs and remain
  cheap, non-owning stack objects.
- **Tells:** scalar and all six iterator families preserve their individual
  baseline event/delta contracts. Independent tells use one monotone traversal,
  avoid writes to unchanged aligned ranges, and maintain cardinality from
  changes. Protect unread pairs with bounded automatic rescue storage. If it
  fills, copy the emitted prefix once into replacement storage, finish streaming
  from the readable source, and adopt the result without complete-result
  copy-back. Bound total movement linearly; do not repeatedly shift an unread
  suffix for every split. After subtraction input exhaustion, move its untouched
  suffix at most once and avoid rescanning its widths. Dependent tells preserve
  iterator consumption and old-domain visibility, using a small result buffer
  and safe spill where useful. narrow_v intentionally intersects with the old
  domain, as repaired in compact-003; do not revert it based on stale Replace
  documentation. Scalar-only shortcuts must preserve each family's deltas.
- **Allocation failure during tells:** cloning, partial-clone construction, and
  allocations attempted before a domain is mutated leave their source Space
  valid and retryable. Once an independent streaming iterator tell has begun
  changing its owning Space in place, a later `MemoryExhausted` exception is
  terminal for that Space; the caller must abandon it. Gecode does not promise
  transactional rollback for an arbitrary mutating tell. Fault checks exercise
  recoverable clone and pre-mutation paths, plus ownership and leak safety for
  later allocations, but must not require retrying a partially executed tell.
  This keeps the common writer single-pass and allocation-free. A two-pair undo
  log and a read-only preflight were both correct but failed the frozen runtime
  gate on ordinary aligned trims.
- **Cardinality metadata:** sparse domains cache their cardinality rather than
  retaining the current `holes` field. Both alternatives preserve the 64-byte
  `IntVarImp` footprint, and the isolated operation results were mixed: cached
  cardinality improved repeated cardinality queries by about 27% while
  regressing trim updates by about 15--17%; the other fixed operations were not
  decisive. Neither alternative dominated under the fixed 3% rule, so the
  approved cached-cardinality fallback applies.
- **Scalar lookup and tells:** sparse point and scalar range lookup retain
  binary search; median retains its range-width scan. Bounds regret uses the
  null pair pointer directly, while sparse regret reads the endpoint pairs.
  Existing direct canonical scalar tells remain in place. Bounded linear,
  unrolled-small, and no-op capacity-guard candidates did not qualify under the
  3% rule on the current implementation.
- **Exceptional storage:** a separately allocated final result is allowed when
  bounded rescue storage or dependent small-result storage is exceeded. Adopt
  that allocation directly. The earlier zero-fallback measurements describe
  those revisions and workloads, not a proof that arbitrary inputs need no
  fallback. Measure exceptional frequency, allocated bytes and total movement.
  A full-source snapshot, eager input materialization or Region is not a
  substitute for a simple common streaming path; preserve existing view alias
  and ordering contracts where they require materialization.
- **Performance comparison:** current-main and candidate builds use separate
  pinned worktrees. A temporary baseline branch contains the same test,
  measurement, and instrumentation changes as the candidate but no domain
  changes. Do not keep both domain backends behind a production compile-time
  switch.
- **Compatibility:** this is Gecode 7 work. Public source compatibility is not
  an absolute constraint, but every public cleanup needs a concrete benefit and
  its own reviewed zdev task before implementation. Binary compatibility does
  not constrain the private representation.
- **Code rationale:** document representation invariants, ownership, and the
  non-obvious tell paths in focused source comments. A broader code-structure
  documentation system is separate work unless this feature exposes a concrete
  need that cannot be handled locally.
- **Previous implementation:** `feature/int-var-imp`, beginning with commit
  `5f762444eb` (`int: switch IntVarImp to array-backed sparse ranges`), is a
  source of algorithms, benchmarks, and failure modes. It is not a patch to
  transplant wholesale: it was based on an older tree, used a non-null pointer
  to an inline pair, and required substantial later tuning. In particular,
  `2bceecd9ba` repaired ordering, narrowing, and unread-source overwrite bugs;
  these are explicit regression targets for the new implementation.
- **Possible width specialization:** narrower and wider integer variable types
  could benefit directly from contiguous endpoint storage. The retained design
  proposal has now been reassessed against the accepted representation. With
  8-byte space-allocation rounding, every required medium and highly fragmented
  working/clone projection for 16-bit and 8-bit pairs saves at least 25% against
  the accepted 32-bit pair buffer. Width specialization is nevertheless
  deferred because current evidence does not bound its API, arithmetic,
  code-size, build-time, or propagator-instantiation costs. The memory result
  could motivate a separately approved narrow tracer-bullet investigation; it
  is not an investigation, implementation, abstraction, task-bundle,
  supported-width, or pull-request placement decision.

## September 11 design investigation

The adversarial review and requested follow-up tasks reopen private storage,
allocation, cardinality and clone-capacity choices beyond fine tuning. The
existing decisions above describe the production control, not a prohibition on
the explicitly tasked experiments: existing free lists for small buffers,
holes-based size accounting, two inline complete pairs, one-word small-span
domains, and a movable contiguous live window. Compare alternatives separately;
the integration task owns any production adoption and rewrites superseded
decisions. A negative investigation is useful and does not require speculative
code. Width-specialized public variable types remain deferred.

All variants retain exact domain/event/delta behavior, ordered canonical public
range and value iteration, independent Space-local clones, allocation-free
bounds and the current base footprint. A bitmap experiment preserves ordering
through run extraction; it does not authorize unordered Compact-Table updates.
Cloning remains the primary compaction point. Keep 1.5-times working growth;
compare exact-live cloning with at most one spare pair, and the current
strictly-below-25% shrink policy with clone-only compaction, only where lifetime
evidence supports those experiments. No eager live compaction is authorized.

Ordinary pair-buffer allocation currently bumps Space memory. Returned buffers
enter free lists or slack consumed by free-list allocation; subsequent ordinary
pair allocations do not directly reuse them. Historical XOR mutation nodes did
use free lists, while XOR construction and cloning already used contiguous
allocations. Measure actual reuse and lifetime allocation traffic, not just live
pair bytes or an assumed scattered-node baseline.

### Final selected combination

| Choice | Decision | Basis |
| --- | --- | --- |
| Inline bounds or one external canonical pair array | Adopt | Preserves the 64-byte implementation, allocation-free bounds, ordered iteration and simple Space-local ownership. |
| Cached cardinality, binary sparse lookup and compact-032 accounting | Adopt | Keeps constant-time size queries and removes measured discarded-tail work without a targeted-model regression. |
| Capacity two, 1.5-times growth, exact-live clones and strict-below-25% contraction | Adopt | The measured raw-allocation policy remains structurally compact; alternative reuse, spare-clone and clone-only policies had no qualifying model win. |
| Pointer iterators and bounded streaming writers | Adopt | Complete public, differential and fault validation preserves ordering, deltas, clone independence and alias safety. |
| Holes metadata, bounds hybrid and terminal-one-range shortcut | Reject | They add branches or query work without measured complete-workload benefit. |
| Two inline pairs, one-word bitmap and movable live window | Reject | Each adds a representation mode; measured hot-path regressions or negligible model-relevant movement outweigh its local benefit. |

The selected production state contains one backend and no investigation
diagnostics. compact-039 verified it against its immediate compact parent and
pinned XOR; compact-015 retains the full frozen acceptance gate and unresolved
compact-versus-XOR debt.

The one-word bitmap decision is reopened for a new, optimization-led
investigation. compact-037 established that an allocation-free domain with an
inclusive span of at most 64 can preserve the 64-byte `IntVarImp` footprint,
ordered iteration, exact deltas, cloning and Space ownership, but its prototype
made bounds and external paths pay for the extra mode and made construction and
run extraction too expensive. Re-examine the same semantic representation with
carefully separated word, bounds and external code paths, starting with the
no-allocation word path. The pair-array implementation remains the production
choice unless the new candidate passes the current compact and pinned-XOR
gates. A multiword bitset for larger spans remains a distinct follow-up idea;
the small-span result must record an extension seam and relevant cost model but
must neither implement nor reject that larger design.

The previous clone-address counter lacks destruction cleanup and does not
associate a later range-count increase with an actual allocation. Correct those
limitations before choosing clone headroom. The new measurements extend
compact-028 for missing lifetime, position, span and query/tell distributions;
they do not create a new benchmark framework or replace compact-015. Keep
research evidence concise and reproducible in task results or indexed notes;
no later task should require a temporary directory to understand the result.

The frozen final runtime gate and testing level remain in force. For proposed
inline/word/window modes, keep the structural gate per domain-owned allocated
capacity against replaced XOR-node bytes, with the base footprint unchanged.
Compare shared Space free-list reservations/refills, actual reuse, high-water
and lifetime traffic separately for both candidate and XOR; never charge a
whole pool refill to one domain. Use that separate evidence when choosing the
allocator policy. Do not silently relax compactness or average away a regression.
The integration must finish before compact-015 can accept the final code;
earlier final-gate runs remain diagnostic when the implementation changes.

## September 14 aligned-bitset planning

The next design exploration compares a conventional allocated bitset and a
cheaper inline word independently. The primary allocated candidate stores one
to four ordered 64-bit words covering the bounds rounded outward to multiples
of 64. It retains empty interior words, clears bits in place, and trims whole
boundary words when cloning. There is no sparse word index, swap-to-prefix
packing, or live rebasing. Start with an aligned word-count cutoff; investigate
an additional range-count admission guard only if measured few-run cases
justify it. Four words bound payload at 32 bytes, no more than the minimum
fragmented XOR domain's two nodes; actual layout and allocation rounding must
confirm that argument.

The inline candidate must remove work remaining in compact-040: speculative
prefix buffering for IntSet construction, allocating pairs before the first
eligible bounds split, general recount/rescan commits for scalar deletion,
and repeated run decoding in iterator accessors. Start with one aligned word
and measure arbitrary-base eligibility separately only if its wider coverage
matters. Both candidates use masks, population count, and leading/trailing-zero
operations with generated-code checks. A known single-value deletion decrements
size directly; interior deletion needs neither recounting nor endpoint scans.

The indexed plan below records algorithms, complexity, mode/iterator layouts,
switching and clone policy, existing evidence, open investigations, and an
implementation sequence. It is planning authority for new experiments, not
production adoption, a task import, or a reopening of completed task status.
The compact-015 September 14 performance waiver remains recorded follow-up
debt and cannot serve as acceptance for new source. Preserve the 64-byte domain
object, allocation-free bounds, ordered public behavior, exact events/deltas,
and Space ownership. Compare a 24-byte cached multiword cursor with the current
16-byte budget if needed; this explicitly reopens iterator size for measurement,
while any retained public change requires a reviewed implementation task.
Use existing semantic/fault checks and disposable performance probes first.
Cloning remains the primary compaction point; no eager memory-return policy
or new benchmark framework is part of this plan.

The conventional allocated W1--W4 experiment is complete and rejected. It
preserved the 64-byte implementation and matched the 545-line differential,
but fresh 15-pair measurements put 16-range construction at 5.56 times and
iteration at 15.77 times current instructions. Calibrated reified black-hole
used 3.00--3.73 times current instructions and was 2.03--2.53 times slower at
1/1, 8/2 and 32/33 restoration; Alpha ranged from a small win to a 4.9% wall
loss in an independent repeat. The explicit A15 100-node partial-search cutoff
retained identical search
validity but was 1.60 times slower by a separate >=500 ms external batch; the
B1 full-solution control retained identical content and search at a 1.03 wall
ratio. Fresh counters confirmed 32-byte W4 construction/clone/free, full
first-to-last clone copying
including interior zero words, and separate Space requested high-water,
reuse/slack/free-list/refill versus RSS/footprint accounting. Fault and
sanitizer validation passed. Allocating words therefore did not
remove bitmap construction and run-decoding costs, and the candidate is not a
basis for production adoption.

The aligned inline-word experiment is also complete and rejected. Although it
made a true interior deletion and several bulk tells cheaper, it missed the
construction instruction gate, regressed unchanged pair paths, and exceeded
the 5% targeted-model limit in reified black-hole. The integration comparison
therefore retains the current nullable pair array at production source baseline
`6e3624eafef05467aa03428bdbfe5aab03b13355`. Inline W1 is a subset of the
allocated W1--W4 admission region, neither complete candidate qualifies, and
there is no matched evidence that paying for both modes beats either single
candidate, so no combined candidate is justified. Production and tests remain
byte-identical outside `.zdev`. compact-046 therefore closes as **CHECKED NO
CHANGE**, without rerunning the identical-source 303-row campaign: compact-015's
284 passes, 14 credible regressions, 2 conflicts, 3 inconclusive rows, ten
fixed-work regressions, and September 14 waiver remain unresolved debt rather
than acceptance of a new candidate.

## September 14 inline-word retry

- [Retained native-path inline-word candidates](../../misc/compact-inline-word/README.md)

The compact-044 rejection applies to that candidate, not to inline-word
storage in general. Its direct interior deletion, split/collapse path, and most
specialized bulk tells improved, while range iteration and nominally unchanged
pair paths regressed sharply. In particular, the R512 pair-only range iterator
used 8.512 times current instructions. That cannot be attributed to one
representation check and instead points to the shared tagged cursor and mode
organization taxing paths that should have remained native.

Reopen the no-allocation one-word experiment with two complete variants built
from the same current compact baseline:

- an aligned `uint64_t` variant, eligible only when both bounds occupy the same
  aligned machine word; and
- an arbitrary-base variant, eligible for every fragmented domain with
  inclusive span at most 64.

Both variants keep bounds and external-pair algorithms structurally separate
and representation-native after one entry dispatch. Pair iteration must retain
the current pointer cursor rather than pass through a shared packed/tagged
cursor. Use a 24-byte experimental forward/backward cursor containing `cur`,
`end-or-state`, and a cursor-local cached `RangePair`. Pair mode uses the first
two fields exactly as its pointer cursor. Word mode points `cur` at the local
pair and stores the shifted remaining bits in the other word, so accessors
always dereference `cur` and only increment distinguishes the modes. Copying a
word cursor must rebase its self-pointer. Word iterators decode each run once at
initialization or increment without an owner reload, accessor branch, rescan,
or materialized range array. The current pair and bounds source, generated
code, and fixed-work measurements are controls: a material change to an
ineligible pair-only operation is an implementation defect to diagnose, not an
accepted cost of the extra mode.

Preserve both exact candidates even if one or both fail under
`misc/compact-inline-word/`. Keep two independent complete patches against one
recorded clean baseline, the rebuilt benchmark and semantic driver sources,
raw TSV or JSON measurements, selected generated-code extracts, build
manifests, hashes, and an indexed explanation. The deleted compact-037/044
temporary drivers are not available: reconstruct a minimal corpus from the
retained written specifications and do not claim byte-for-byte continuity with
them. Do not retain build trees, binaries, full compiler dumps, or routine
passing logs. Index the retained experiment root here and do not remove or
replace its evidence without explicit user approval. Production still has one
backend and no permanent compile-time selector; a later integration task may
adopt a qualifying variant, while the experiment retains both alternatives
independently.

## September 17 parallel development

Keep the pair-only backend on `feature/compact` and a live experimental
bounds/pairs/inline-word backend on `feature/compact-word`. The `compact-word`
zdev area is an isolated child of compact with its own worktree and build.
This explicitly authorizes retaining and iterating on both source variants,
including after negative experiments; it does not adopt the word candidate.
There is one backend per build and no permanent compile-time selector.

The [development plan](background/compact-word-development-plan.md) preserves
the targeted findings, prototype limits, known delta mismatches, measurement
repairs, portable bit-utility direction, and ordered next investigations. The
stable-mode cursor investigation supersedes the September 14 self-pointer
layout requirement for new child work. The old patches and qualification
results remain intact as historical evidence. Common pair fixes belong here;
word-specific work belongs in the child. Existing task statuses and waivers
remain unchanged.

## Delivery order

1. Record current-main semantic and performance baselines, extract the
   representation invariants and useful benchmark cases from the previous
   branch, and make a bounded field-level comparison of `holes` and cached
   cardinality before implementing the complete tell surface. Compare layout,
   arithmetic, and isolated representative operations without maintaining two
   complete domain backends. The comparison selected cached cardinality and
   discarded the `holes` variant.
2. Introduce the smallest complete native pair-buffer implementation: bounds
   and sparse storage, construction, queries, both iterators, cloning, direct
   scalar tells, and correct fallbacks for the remaining tells. Use a simple
   provisional growth and clone-capacity policy. Keep the tree buildable and
   testable as one coherent representation change.
3. With the complete semantic surface working, compare a bounded set of
   working-space growth and clone-capacity policies under isolated operations
   and real search. This selected capacity-two, 1.5-times working growth and
   exact-live clone capacity; the provisional implementation was retained and
   the rejected alternatives were removed.
4. Profile and refine scalar tells and small-result transitions, especially
   `nq`, `eq`, range-to-sparse, sparse-to-range, and assignment. This retained
   binary sparse lookup and the existing direct canonical tells, and added the
   measured null-pointer bounds fast path for regret.
5. Profile and implement dedicated iterator tells, including `inter_r` and
   `inter_v`, with dependent-iterator correctness first and allocation-free
   independent or small-shape paths where measurement supports them. This
   replaced all six generic iterator routes with direct alias-safe writers and
   eliminated the full-result fallback from every informative designated run.
   Subsequent whole-model profiling found that these writers still eagerly
   acquired regions, copied complete domains, and repeated dependent
   intersection work. The follow-up restores the old algorithms' streaming
   structure and uses compact in-place mutation with bounded local protection.
6. Audit tracing, singleton-set interop, sparse branch replay, support-value
   mapping, and iterator-heavy integer propagators without widening the change
   unnecessarily.
7. Run the full regression, fault-injection, memory, clone/recompute, and model
   benchmark gates at full-copy, default, and recomputation-heavy search
   settings; remove temporary measurement infrastructure and retain only useful
   invariant checks and promoted regressions.
8. Prepare a draft MPG integer-domain explanation in the implementation-
   oriented “Programming variables” material. Verify it with the MPG
   `make docs` build and relevant `make test` examples against the candidate
   Gecode checkout, but leave the MPG repository uncommitted for its own later
   integration workflow.
9. After the compact representation passes its gates, reassess width-
   specialized integer variables against the accepted implementation and
   current Gecode 7 direction. Record whether the idea remains worthwhile and
   what would need fresh investigation; do not create or place an implementation
   merely because the evaluation is positive, and do not assume the old
   prototype design is directly implementable.

The later task split should keep these checkpoints reviewable. It should not
add a transitional container hierarchy solely to make the rewrite appear more
incremental. Performance work is grouped by operation family rather than one
task per micro-optimization or one monolithic tuning task. Intermediate
performance snapshots are diagnostic: a measured regression does not block a
representation or tell-family task by itself. The hard performance gate applies
at final sign-off after the dedicated tuning work, and all intermediate debt
must remain quantified and visible until then.

## Open questions

- Whether a separately approved narrow-width tracer bullet, if pursued, can
  preserve the ordinary `IntVar` object and hot paths while bounding API, arithmetic,
  cloning, branching/archive, code-size, build-time, and maintenance costs.

## References

- [Compact pairs and inline-word development](background/compact-word-development-plan.md)
  records the September 17 review, coexistence policy and next investigations.

- [Final bitset validation](background/bitset-final-validation.md) records the
  checked-no-change classification, exact production identities, retained
  nullable-pair layout, and inherited compact-015 debt and waiver.
- [Bitset domain selection result](background/bitset-domain-selection-result.md)
  compares current pairs with both complete candidates, records the checked
  no-change decision and production byte identity, rejects a combined mode,
  and carries the current-versus-XOR debt to compact-046.
- [Allocated aligned bitset result](background/allocated-aligned-bitset-result.md)
  records the complete W1--W4 candidate, byte-for-byte differential result,
  fixed-work and targeted-model rejection, and final disposition.
- [Aligned bitset alternatives plan](background/bitset-alternatives-plan.md)
  compares a conventional allocated word array with a cheaper inline word,
  including alignment, direct bit operations, cached cursors, switching,
  copying costs, and the staged performance investigation.
- [Aligned-bitset workload demand](background/aligned-bitset-demand.md)
  measures aligned word/run populations, query and iterator demand, and
  mutation/restoration histories used to choose the fixed candidate probes.
- [Bitset hot paths and cached cursors](background/bitset-hot-paths.md)
  selects metadata-driven construction, known-scalar deletion, nullable-mode
  dispatch and direct first-split entry for later candidates, while recording
  neutral cached-cursor results, rejecting incomplete 32-/24-/16-byte packing
  in favor of a defined 40-byte experiment, and preserving compact-040's model
  rejection.
- [Compact IntVarImp domain storage review](background/domain-storage-review.md)
  compares current `main`, the previous prototype, and the CPKB literature. It
  records the copying/recomputation implications, prototype performance and
  correctness lessons, and the validation matrix adopted by this brief.
- [Width-specialized integer variables](background/width-specialized-intvars.md)
  records the deferred classification, positive allocator-rounded projection,
  invalidated assumptions, and the boundary of any separately approved fresh
  investigation.
- [Compact-028 fixed-work runner](background/compact-028-operations.cpp) and
  [disposable counter patch](background/compact-028-instrumentation.patch)
  retain the small reconstruction artifacts for the pinned September 10 cost
  measurements. They are diagnostic inputs for the remaining performance tasks,
  not production benchmark infrastructure.
- [Compact-035 cardinality and small-tell investigation](background/compact-035-investigation-report.md)
  records the model-weighted cached-cardinality decision and the rejected
  terminal-one-range shortcut, including reconstructible counters, emitted-code
  evidence, and focused semantic validation.
- [Compact-036 inline-pair investigation](background/compact-036-investigation-report.md)
  records the ABI-valid two-inline-pair prototype and its rejection after
  semantic, fault, fixed-work, iterator, model, and memory comparisons.
- [Compact-037 bitmap investigation](background/compact-037-investigation-report.md)
  records the ABI-valid one-word domain prototype and its rejection after
  boundary, semantic, fault, code-generation, fixed-work, and model checks.
- [Compact-040 one-word result and multiword extension seam](background/compact-040-word-and-multiword-bitset-design.md)
  records the rejected current-source organization, its four remeasurement
  cycles and binary identities, and a deferred multiword cost model.
- [Compact-044 cheaper aligned inline-word result](background/cheaper-inline-bitset-result.md)
  records the complete direct-update/cached-run candidate and its rejection
  after semantics, sanitizer, fault, code-generation, fixed-work, and targeted
  current/pinned-XOR comparisons. Its full fixed-work tables distinguish actual
  interior-bit deletion from clone-first run-endpoint deletion, identify wide
  pair controls and failure cases, and exclude unstable comparisons. Source,
  build, runner and raw-table identities remain available for verification.
- [Compact-038 movable-live-window investigation](background/compact-038-investigation-report.md)
  records the measured rejection of a head offset before prototyping, including
  the model movement ceiling, synthetic worst case, and complete hypothetical
  ownership, access, clone, contraction, adoption, and writer rules.

## Testing

Testing level: broader regression coverage.

Lean on the existing Gecode regression suites and extend them where a real
semantic gap is found. Tests should assert public domain semantics, event
behavior, cloning, and iterator order, not private capacity or layout choices.

- Add focused checks for bounds/sparse/assigned transitions, canonical forward
  and backward iteration, `med` and regret on sparse domains, duplicate value
  inputs, dependent `narrow`/`inter`/`minus` updates, and clone/recompute after
  repeated splits and merges.
- During implementation, run a temporary canonical-domain invariant checker
  after every tell. Include cases where output grows into unread source storage
  and where a dependent iterator observes the variable being changed. Promote
  the public ordering and narrowing regressions from `2bceecd9ba`; do not keep
  tests for a private capacity constant.
- During development, use temporary differential or stateful tests in whatever
  framework makes failures easiest to isolate. Promote only focused cases that
  add lasting coverage, especially for ordering and narrowing errors seen on
  the previous branch; remove the temporary harness before merge.
- Run the complete integer test set and the set/int and tracing integrations
  that consume integer ranges, followed by the repository's full test suite.
- Exercise allocation and partial-clone paths with the existing CMake fault-
  injection suite where applicable.

## Frozen final acceptance protocol (2026-09-04)

The final gate uses two manifests fixed before new candidate results are
examined. **Manifest A** is the compact-001 matrix: `job-shop ft06`, `qcp
20-187-0`, `sports-league 18`, `multi-bin-packing 6-18-6-24_1`, and
`black-hole 2`, each at `(c_d,a_d)=(1,1),(8,2),(32,33)`. Its 15 rows are judged
separately.

**Manifest B** is the Cartesian product of those three restoration settings
and these 96 executable/advertised-variant inputs, in this order:

```text
all-interval, alpha, archimedean-spiral, bacp, bibd,
bin-packing__m-naive, bin-packing__m-packing, black-hole__p-reified,
black-hole__p-dfa, black-hole__p-tuple-set, car-sequencing__p-regular,
car-sequencing__p-custom, cartesian-heart, colored-matrix__m-corner,
colored-matrix__m-rows, colored-matrix__m-both,
colored-matrix__m-columns, colored-matrix__m-matrix, crew,
crossword__m-element, crossword__m-tuple-set,
crowded-chess__p-extensional, crowded-chess__p-decompose,
descartes-folium, dominating-queens, domino__p-element,
domino__p-extensional, donald__m-single, donald__m-carry, efpa, eq20,
golden-spiral, golf__p-set__m-none, golf__p-set__m-symmetry,
golf__p-int__m-none, golf__p-int__m-symmetry, golf__p-mixed__m-none,
golf__p-mixed__m-symmetry, golomb-ruler, graph-color__m-none,
graph-color__m-clique, grocery, hamming, ind-set, job-shop__p-order,
job-shop__p-unary, kakuro__m-decompose, kakuro__m-combine,
knights__p-reified, knights__p-circuit, langford-number__p-reified,
langford-number__p-extensional, langford-number__p-extensional-channel,
magic-sequence__p-count, magic-sequence__p-gcc, magic-square,
magic-square-partial, minesweeper, money__m-single, money__m-carry,
multi-bin-packing__m-single, multi-bin-packing__m-multi, nonogram,
open-shop, ortho-latin, partition, pentominoes__p-int,
pentominoes__p-bool, perfect-square__p-reified,
perfect-square__p-cumulatives, photo, qcp__p-binary, qcp__p-distinct,
queen-armies, queens__p-binary, queens__p-mixed, queens__p-distinct,
radiotherapy, sat, schurs-lemma, sports-league, steel-mill,
steiner__m-rel, steiner__m-matching, steiner__m-sequence, sudoku,
sudoku-advanced__p-none__m-int, sudoku-advanced__p-none__m-set,
sudoku-advanced__p-none__m-mixed, sudoku-advanced__p-same__m-int,
sudoku-advanced__p-same__m-set, sudoku-advanced__p-same__m-mixed,
tsp, warehouses__m-sum, warehouses__m-lex, word-square
```

Suffix `__p-X` means `-propagation X`; `__m-X` means `-model X`. Other
inputs use defaults, except `sat`, which uses an immutable valid DIMACS fixture
whose contents and SHA-256 accompany the run. Before execution, serialize the
ordered list, resolved arguments, restoration settings, timeout, and exclusions
and record its SHA-256; do not rediscover variants during measurement. Exclude
`fzn-gecode`, `gecode-test`, and `gecode-test-blackbox-exec` because they are
not example cases. An input absent from either build is an explicit missing
row, not an exclusion or pass. A timeout, failed process, invalid parse,
semantic mismatch, or inconclusive row cannot count as passing.

The serialized manifest records 15 seconds as the initial execution limit, not
as a terminal limit for a mandatory row. If either side times out, discard the
censored attempt from acceptance sampling, double the common limit, and restart
the warm-up and comparison for both XOR and candidate. Repeat until both sides
complete. Freeze the first common completing limit for every measured pair and
separate repeat session of that row. Report all censored attempts as diagnostic
evidence. If external constraints prevent either side from completing, the row
remains a timeout and blocks the gate; it is never waived or replaced with
time-limited throughput.

Use separate pinned XOR-baseline and candidate worktrees with identical
compiler, Release flags, and temporary measurement changes, and no baseline
domain changes. Record full revisions, build commands, compiler/version,
effective flags, host/OS/architecture, and hardware model. Commands use
`-threads 1 -seed 1 -solutions 1 -interrupt false` plus the row's restoration
arguments. Run one unmeasured warm-up per side. Validate parsed solution
content (or a stable content digest), solutions, nodes, failures, and search
validity before timing; counts alone are insufficient. Alternate process order
within every pair.

Each sample is one process. Slow searches run once. Short searches use a fixed
iteration count selected by an unmeasured calibration so the batch lasts at
least 500 ms, and repeat the same search within that process. Report batch
totals and iteration count. Divide elapsed time, retired instructions, and
other additive work by iterations. Peak RSS and peak footprint remain raw
process bytes and are never divided. Batched totals include startup; per-search
normalization amortizes rather than removes it.

If a 15-pair row has a median candidate/XOR ratio at most 1.05 and fails only
because either runtime coefficient of variation exceeds 3%, retain that
session as diagnostic evidence, double the common iteration count, rerun the
warm-ups, and restart the paired session for both sides. Repeat this symmetric
batch escalation until a session satisfies the stability rule or through the
first iteration count whose slower calibrated batch reaches four seconds. If
that final session remains unstable, the row is inconclusive and blocks the
gate. Never pool sessions or select an earlier favorable session.

Start with nine alternating pairs. A direction is credible only when it holds
in at least seven pairs and each runtime coefficient of variation is at most
3%. Otherwise extend the same row to 15 pairs and require at least 12 agreeing
pairs with both coefficients still at most 3% to claim a directional
difference. After 15 pairs, a stable row with both coefficients at most 3%
passes the non-regression gate when its median candidate/XOR ratio is at most
1.05, even when neither direction reaches 12/15. A ratio above 1.05 without
12/15 candidate-slower pairs is inconclusive; a credible candidate slowdown
above 5% fails that row. A row with either coefficient above 3% is likewise
inconclusive unless the symmetric batch-escalation rule above still applies.
Time-limited throughput is diagnostic and cannot replace a designated
acceptance row.

For a result near the 5% boundary, repeat the same frozen binaries in a
separate uncontended session. If individually credible sessions fall on
different sides of the boundary, the row remains unresolved: do not select the
favorable session or pool away the conflict. Stable retired-instruction work
and profiles can localize the cause, but they do not turn conflicting wall-time
evidence into a pass. A repeatable bounds-only instruction excess is likewise
visible follow-up debt even when its wall-time ratio is below 5%; the final
systematic-bounds hard stop still applies.

Report per row: revisions, exact command, restoration point, iterations,
semantic/content digest, pair and direction counts, median batch and normalized
runtime, runtime sample variance and coefficient of variation, additive and
normalized instruction counts, and raw maximum RSS and footprint bytes.
Structural memory is separate: apply the compact byte-ratio gate to fresh or
rebuilt storage and exact-live clones; for retained working buffers report live
count, capacity, occupancy, allocator high-water, and contraction history under
the strictly-below-25% policy.

Compact-024's disposable report has fixed columns: tell family; depends flag;
no-op, endpoint-only, range-deletion, and split counts; processed pairs;
maximum positive emitted-output lead; maximum rescue FIFO occupancy and
overflow count; actual pair stores; moved/copied bytes; allocation reason;
live count/capacity; and clone, first-update, or recomputation context. It must
distinguish external-input exhaustion from consumption of every unread domain
range. Compact-024 owns this instrumentation; no counters become maintained
source.

The locality check uses bounded sparse iteration and clone workloads with
working sets below and above measured last-level-cache capacity, plus
representative controls from both manifests. Record layout/alignment,
allocation sizes, range count, working-set bytes, rates, and restoration point.
Use hardware cache counters when supported. Otherwise label timing and
working-set data as indirect and make no cache-miss-reduction claim.

Initial conclusions cover Apple Silicon only. Another CPU family requires
fresh layout/alignment, allocator-size, semantic, and performance evidence;
x86-64 remains unvalidated until such a target is measured.

## Validation

- Establish repeatable current-main baselines before changing storage.
- Apply identical temporary test and measurement infrastructure to the pinned
  baseline branch and candidate branch. The baseline branch must contain no
  domain-representation or tell changes.
- Measure bounds-only queries and tells, scalar sparse tells, iterator tells,
  forward/backward iteration, cloning, first update after cloning, live bytes,
  requested pair bytes, space allocator high-water, and allocation/growth
  counts over one-, two-, medium-, and highly fragmented domains. Clone
  measurements record live range count, chosen capacity, and first post-clone
  growth rather than assuming source capacity is inherited.
- The memory acceptance gate is structural: the base IntVarImp footprint does
  not grow and bounds mode performs no auxiliary allocation. For fresh,
  grown/rebuilt sparse buffers and exact-live clones, count allocated capacity:
  pair bytes must not exceed replaced XOR-node bytes and must be at least 25%
  lower for medium/high-fragment shapes. Pair bytes are capacity*sizeof(RangePair)
  and replaced storage is live_count*sizeof(the original integer RangeList).
  Working buffers intentionally retain slack between low-occupancy shrink
  points. Do not enforce the fresh-shape byte ratio after every pruning tell:
  report these histories separately, check the less-than-25% shrink policy and
  exact-live clone compaction, and measure allocation, high-water and replay
  costs. This distinction supersedes the previous universal per-shape capacity
  gate and compact-020's eager-compaction requirement. Whole-model peak memory
  remains diagnostic, without a required percentage win. Runtime gates remain.
- Reuse representative real-model probes from the previous work, especially
  `qcp` for scalar sparse deletion, `sports-league` for GCC/element small-result
  commits, `multi-bin-packing` for interval subtraction, and `black-hole` for
  medium-fragment results. Keep at least one bounds-heavy control.
- Require identical solutions and search validity under cloning and
  recomputation. Sparse ordinal mapping used by branching and support values
  must remain stable. For fixed deterministic runs, compare node, failure, and
  solution counts before interpreting timing differences; explain any change.
- Run designated models with `c_d = 1` for full copying, with the Gecode default
  `c_d = 8, a_d = 2`, and with a recomputation-heavy point such as
  `c_d = 32, a_d = 33`. This separates clone footprint and time from tell work
  replayed by batch recomputation.
- At final sign-off, treat any systematic bounds-only regression or any
  credible designated-model regression above 5% at any of the three restoration
  settings as a hard stop-and-investigate result. The structural memory gate
  above must pass; whole-model memory results do not need a fixed win.
  Individual runtime regressions are not averaged away. Earlier checkpoints
  record and diagnose regressions but do not apply this hard gate before the
  core tell tuning is complete.
- Release decision, 2026-09-04: the credible measured regressions for
  `sports-league` at `(c_d,a_d) = (1,1)`, `(8,2)`, and `(32,33)`, and for
  `black-hole` at `(1,1)` and `(32,33)`, are accepted as explicit follow-up
  debt so that `compact-008` can finish the remaining release gates and remove
  temporary tooling. Record these results as waived, not passed; do not change
  the frozen protocol or use the waiver for another model, restoration point,
  or gate. Profile and investigate the named cases in the dedicated follow-up
  task after the production-shaped implementation is committed.
- Record compiler, build mode, machine, baseline commit, repetitions, and
  variance for performance conclusions. Temporary instrumentation must be
  removed from the final implementation, together with feature-specific
  microbenchmarks and model-runner scripts.
