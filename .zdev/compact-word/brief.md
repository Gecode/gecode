# Compact domains with inline words

## Objective

Develop a bounds/pairs/inline-word domain implementation alongside the pair-only
compact implementation. Preserve Gecode semantics and demonstrate where the
combined design improves real solver performance against both pairs and XOR.
A negative experiment leaves this branch available for further work.

## Branch and starting state

This isolated area owns `feature/compact-word`, based on parent area `compact`
on `feature/compact`. Its current planning checkout is
`/Users/zayenz/gecode/gecode/build/worktrees/compact-word`. The former
`/private/tmp/gecode-compact-word` contains experiment/build leftovers but no
longer has a tracked checkout. Use pinned archives or a valid worktree for the
pair-only control; do not rely on an old absolute build path.
Use independent build directories and matching compiler/configuration flags.

The initial source is exactly the retained compact-047 arbitrary-base candidate,
installed over parent `373a413f698fa79ab07a836215aaeb61f7692734`. It keeps bounds,
external pairs, and a 64-bit inline domain for fragmented spans of at most 64.
This is an experimental seed, not production adoption or a performance pass.
Compact-048 rejected this source. Its known bound-delta mismatch, first-split
allocation, word narrow_r pair round trip, self-pointer cursor and missing
portable helpers described the seed. Tasks 001–007 subsequently addressed these
issues. Tasks 008–009 recorded construction and combined-consumer experiments;
the current candidate is still experimental.

The September 17 probe patches remain historical evidence. The current source
contains later implementations, so do not apply those seed-relative patches
again. Read the completed task results and current source before planning work.

## Reassessment — October 20

The [branch reassessment](../_notes/compact-word-2026-10-20-review.md) connects
the current algorithms, saved positive and negative results, CPKB literature,
and the remaining decisions. Keep the representation experimental: neither the
checked-in one-word source nor the separate two-word candidate gains a new
performance or adoption claim from this review.

The new preparation work is limited to source contract comments, untimed
assembly of the existing task064–066 patches, and a design proposal for one
static narrow integer slice. The assembly extracts preparation from task072;
it does not select a faster candidate. Keep task067–068 separate for task072's
measured comparison, and retain task070–071's deferrals. Task065's two-word
reset change has no directly exercised support demand in task069's model panel.

The width proposal must reuse
[compact-010's assessment](../compact/background/width-specialized-intvars.md)
and address its unanswered API, clone/forwarding, arithmetic and build boundaries.
Account for overlap: inline domains have no external pairs for narrower endpoints
to shrink. Design one static 16-bit feasibility slice with promoted arithmetic
and ordinary IntVar unchanged. No new public type, generic hierarchy, runtime
width tag, broad templating, wider-value implementation or new supported-width
policy is approved here. Future implementation is a separate decision.

[Task077's static16 feasibility proposal](../_notes/compact-word-static16-feasibility.md)
specifies a private typed owner/view, binary equality and branching path using
promoted values. The existing common-base clone machinery supports exploring
the current integer slot, while mixed-owner forwarding and failed-clone recovery
remain explicit prototype proof obligations. The full signed16 interval is only
a tentative private experiment choice. Compact-010 remains deferred; this note
authorizes no implementation or measurement.

For these preparation tasks, keep substantial local work serial at nice15 and
one build job, using existing focused checks and caches where their source and
interface contracts match. Comments and design prose need source/diff review,
not builds or new tests. The assembly uses focused untimed correctness and
ownership checks for the three changed seams; broader prerequisites stay with
the later combined screen. No timing, benchmark, profiling or new model-count
collection is authorized by these tasks. Task069's run budget remains spent.

Tasks061–063 retain the policy/pilot decision. Resolve task060's calibration-floor
wording in the chosen contract before implementing it. Tasks072–074 and035 retain
their performance decisions and acceptance gates. A failed bounded attempt does
not automatically create another generic investigation; further work needs a
specific new mechanism or evidence. No historical record or threshold changes.

## Current follow-up — October 19

This section governs the new follow-up tasks; dated sections below retain the
history and their original decisions. The planning baseline is
`a477fb57053165bed0aed01bb52d2fd872757bd9`. The checked-in implementation is
the one-word branch. The retained two-word candidate is a separate experiment,
not the checked-in source and not an accepted replacement. Task052 and task058
remain NOT READY. Creating these tasks does not authorize full qualification,
production adoption, a merge, or weaker numerical acceptance criteria.

### Starting source and records

Reconstruct the shared experimental baseline from
`cb3a077377310a621a460f7af5b78e276fe93192`, applying, in order,
`misc/compact-inline-word/task044/candidate.patch`,
`task046/prototype.patch`, the kernel/Basic fix at
`9474a9a4068af78bcc1c9206551c71426fb59961`,
`task048/round10/repair.patch`, `task049/repair.patch`, and
`task050/repair.patch` (short patch paths are relative to
`misc/compact-inline-word/`). Tasks051 and054–058 add no source patch.
Read task058's README and task052's retained configuration before reconstructing;
the existing `build/task052/src-candidate` and `src-replay` are conveniences,
not the only source. Reuse existing source/build checks; do not build another
identity database. Verify libraries actually loaded, not just link arguments.

The historical controls are current
`6791ea873e55d66e81c0a921e833dfb965636b31`, pair
`b69e49bd5cf312dc0ecfc5b56a1c4529ef97a19f`, XOR
`802ef9eb3f9047dab50c9960079e0ceb69ded227`, and September30
`998d3c4036f9b79237add4333cb82fda843e7c1d`. Fresh comparisons must explicitly
name their own candidate/control pins and matching compiler/configuration.
Do not substitute the current branch HEAD for the historical current control.

Read the named task README and its linked raw records for each follow-up.
Prefer [task059's retained quiet analysis](../../misc/compact-inline-word/task059/quiet-20261016/analysis.json)
and its referenced raw records over temporary build outputs.
The original quiet October16 cache, when still available, is under
`build/quiet-tests-20261016.E7zbuY/`: `admission.json`,
`results/quiet-20261016/analysis.json`, the referenced raw sessions, and
`replay.py`. Despite its name, that script is a collection launcher which
writes records and calls `freeze()` and `run()`; inspect it as source only
during offline analysis. The rerun passed protocol checks but remained
not-usable. Unlike the
original task053 pilot, P0802 did not trigger the repeated-direction check;
one-word traversal did. These observations do not establish a bad clock or a
known host cause. Preserve the original task053 outcome.

### Work and acceptance boundaries

The new tasks explicitly permit bounded untimed implementation experiments,
semantic checks, allocation counts and generated-code inspection before timing
is usable. This supersedes the no-prototype-before-admission restriction for
these new tasks only. Keep each variant reproducible against the shared
baseline, with a small retained patch and focused evidence in the existing
experiment tree. Do not install an unqualified combination into production
source or silently stack sibling patches. Use the comparison task to resolve
overlap and select the combination. A useful negative result is allowed where
the task defines it; lack of timing alone is not a substitute for an authorized
untimed simplification.

Keep IntVarImp at 64 bytes and general range cursors at 24 bytes. Preserve
allocation-free bounds, cached bounds/cardinality, sorted canonical ranges,
Space-local ownership, independent clones, dependent-input visibility through
the final consumed increment, exact events/deltas, signed bases and zero/full
width bit-operation contracts. Inline value snapshots must survive owner
mutation; external iterators retain their existing borrowed-storage lifetime.
External capacity remains 1.5 growth, contraction strictly below one quarter,
and exact-live clones. Two-word domains use aligned 128-value blocks; one-word
admission uses aligned 64-value blocks. Arbitrary-base admission is a previously
considered alternative, not an invitation to change the current policy.

Tasks064–066 retain separate candidates for external-clone normalization,
eligible-maximum negative two-word resets and wide-endpoint guards. Tasks067–068
retain independent cursor/bounds experiments. None is a demonstrated speedup;
do not silently combine or install them. The
[optimization decisions](../../misc/compact-inline-word/task071/README.md)
rank the remaining options and define the evidence needed to reopen them.

[Task069's bounded counts](../../misc/compact-inline-word/task069/README.md)
do not clear timing admission. [Task070](../../misc/compact-inline-word/task070/README.md)
defers physical two-word support recording without representative caller demand.
Keep the pair-vectorization repair from task046.

The [unapproved timing proposal](../../misc/compact-inline-word/task060/README.md)
documents ratio-of-medians versus paired effects,
same-binary direction checks, native versus process duration, adaptive retries,
and the distinction between A/A admission and A/B non-regression. No task
silently selects a new tolerance, minimum native duration, clock or statistical
rule. The attended policy decision records those choices before a prospective
collector is changed. Historical outputs and decisions remain unchanged.
A completed pilot can still be not-usable: subsequent timing tasks must check
its outcome, not merely its done status, and must not collect when admission
failed. Bound retries before collection; no waiting for a favorable result.

Full qualification task035 remains a separate attended gate. The new
integrated-screen task is a required dependency of035. That screen must be
READY, and the user must authorize the
exact candidate and host/session before035 runs. A failing or unavailable
measurement is not a pass; averages cannot override a mandatory regression.
Task028's terminal B069 and all historical non-passing rows stay unchanged.

### Testing for this follow-up

Reuse the existing Basic/domain, iterator, DomEq, Element, structural and
fault/sanitizer probes appropriate to the changed seam. Add a small regression
only for a concrete uncovered semantic or numerical defect, not one permanent
test per source edit. Keep measurement fixtures outside normal correctness
tests. Untimed semantic records, emitted instructions and allocation counts
support mechanism claims; they do not support runtime speedup claims.
Use full existing correctness/integration/fault prerequisites on the combined
candidate before fresh screening. Report supported platform coverage honestly;
Apple arm64 results alone do not establish Linux/x86-64 or Windows performance.
No new supported benchmark framework, generic representation hierarchy, broad
propagator rewrite, or unrelated cleanup is part of this follow-up.

## Authoritative plan and evidence

- [Shared development plan](../compact/background/compact-word-development-plan.md)
  records findings, limitations, measurement repairs and implementation order.
- [Development instructions](../../misc/compact-inline-word/development.md)
  explain building, comparing, updating and retaining both live variants.
- [Targeted probes](../../misc/compact-inline-word/targeted-review/README.md)
  preserve the candidate-relative patches, small drivers and selected diagnostic
  data. They are experiment tooling, not a new supported benchmark framework.
- [Historical candidate record](../../misc/compact-inline-word/README.md)
  retains both original patches and compact-047/048 results unchanged.

## Boundaries and settled decisions

- One backend per build; no public runtime switch, compile-time backend selector,
  container hierarchy, shared mutable storage or new allocation framework.
- Keep the pair-only implementation live. Common pair fixes belong in compact
  first; word-specific changes belong here. Refresh the child with zdev's parent
  workflow, then pin revisions again for comparisons.
- Preserve the 64-byte IntVarImp, allocation-free bounds, canonical ordered
  iteration, cached cardinality, exact events/deltas and Space-local ownership.
  Clones remain independent. Cloning is the primary compaction point; keep the
  established 1.5 growth / below-25-percent contraction policy for external pairs.
- The stable-mode cursor direction supersedes the inherited self-pointer layout
  requirement. Its 24-byte size is an experimental allowance, not permission to
  increase every iterator or spill state unnecessarily.
- A genuinely narrowed one-word domain cannot outgrow its word. Use this
  invariant to remove unnecessary pair materialization and allocation from
  word tells, while preserving dependent-input visibility and narrow_r's actual
  contract. narrow_v remains intersection.
- Add needed specialized bit operations to Gecode Support with clear contracts,
  efficient platform implementations and portable fallbacks. Reuse/coordinate
  the feature/word-vectors zero-count helpers; do not import that whole branch or
  duplicate its definitions. Inspect generated consumer code, not only helpers.
- The retained candidate uses aligned admission; task017 records the tradeoff
  against arbitrary bases. The September 30 work permits one bounded inline
  two-word experiment, as described below. Allocated
  multiword bitsets and broad propagator redesign remain later work.
- Preserve existing experiment evidence. Historical rejection, completed compact
  tasks and compact-015's waiver are not changed by creating this area.

## Development and decision rules

The unit of performance acceptance is a coherent implementation exercised by
real consumers and models. No individual task is expected to be the silver
bullet. External-path specialization, native word consumers, allocation-free
transitions and admission policy can need one another before their combined
benefit becomes visible. These rules supersede the individual percentage gates
and sequential stop instructions in the historical task-009 report and earlier
planning material; the historical measurements and completed outcomes stand.

- Correctness is a hard gate. Repair semantic, lifetime, ownership and undefined
  behavior failures before treating a candidate as eligible for performance
  comparison. Preserve exact events/deltas and dependent-input visibility.
- Use local timings, instruction counts, allocations and generated code to
  explain a mechanism. Do not require every change to win independently, or
  require time and instructions to improve by a fixed percentage. A local win
  is not system acceptance; a local loss is not rejection of the whole design.
- Attribute regressions to the changed path, an inherited cost, an interaction,
  or unresolved measurement uncertainty. Do not stop unrelated work because an
  external-domain regression survives a word-only change. Compare components
  separately and together where that answers an interaction question.
- A correct candidate with mixed results can remain on this experimental branch
  for the planned combination. Keep the slower cases and unresolved explanation
  explicit. If retaining it in the current source would obstruct other work,
  preserve a reproducible patch or source revision and its focused evidence in
  the existing experiment directory so the combined evaluation can include it.
  Do not discard the candidate solely because its isolated timing is negative.
- Bound each investigation to its named mechanism and relevant consumers. When
  results remain negative or uncertain, state what was tested, what remains
  unexplained, and the smallest next discriminating experiment. Complete the
  scoped task with that evidence when its outcome permits it; do not silently
  broaden the task, run endless repeats, or claim a performance win. Reject a
  particular approach when evidence contradicts its mechanism or its complexity
  is unjustified, while keeping alternative and combined approaches available.
- Final retention and adoption require combined runtime and memory evidence
  against pinned pairs and XOR, with the shared correctness gates satisfied.
  Interacting work may justify further investigation; it never waives a known
  regression or turns unavailable evidence into a pass.

## Next work — September 30

The reviewed baseline is `998d3c4036f9b79237add4333cb82fda843e7c1d`.
Tasks 030 and 031 retained scalar bounds and simple iterator improvements;
032 and 033 retained neither blanket clone slack nor a movable live window.
Tasks 036–039 added evidence without another production repair. Task038 remains
NOT READY: its effective XOR panel has 42/104 ancillary failures and 14/29
failures in the targeted model screen. The separate 24-row pair panel excludes
those 14 model rows. These are targeted results, not a new full qualification.
Read the [screen](../../misc/compact-inline-word/task038/README.md),
[word trace](../../misc/compact-inline-word/task039/README.md), and
[mutation profile](../../misc/compact-inline-word/task037/README.md).

The next bundle combines four mechanisms: bounds-result finalization, word
result installation using already known facts, cheaper external scalar deletion,
and, if the measured population warrants it, two inline words. No single task
must solve the entire performance problem. Test components separately where
needed to explain their effect, then test their combination. Preserve correct
mixed-result variants for that comparison. A bounded negative result completes
an investigation, not a known regression or the acceptance gate.

First fill the missing current candidate/pair/XOR attribution for failing
consumers and count shapes at actual operations. Clone populations alone do not
identify mutation costs. Keep inner-operation timing distinct from complete
construction/update/destruction and complete searches. Task037 M092 has a real
5.5x mutation slowdown while its saved whole-process instruction totals favor
the candidate; coarse process elapsed time is diagnostic, not qualification.
Inspect generated complete callers and executed work; static instruction totals,
fewer stores, fewer moved bytes, or popcount use do not establish a time win.
Reuse the existing runners and counters; do not build a new measurement system.

Keep the 64-byte IntVarImp, constant-time cached queries, ordered iteration,
exact events/deltas, replacement semantics, dependent-input visibility and
independent clones. Specialize private operation boundaries before general
scratch state or expensive prologues. Keep checked public replacement separate
from a proven private subset. Iterator results retain their own delta contract;
scalar bounds notifications are not interchangeable. Reuse Support bit helpers
and inspect their consumer code. No public API or backend switch is introduced.

Exact-live clone capacity remains the current policy. Task032's observed
lifetimes do not support repeating blanket slack, and task033's window cannot
be replayed merely because it moved fewer bytes. Pair growth remains 1.5x,
contraction strictly below 25%, and cloning the primary compaction point.
The prior allowance to measure actual clone capacity within the existing
structural byte limits remains; no new slack policy is part of this bundle.

The two-word task may investigate an allocation-free 128-bit payload in the
existing 16-byte union, with base derived from an aligned 128-value block.
This is a payload-feasibility hypothesis, not an approved final layout or a
performance claim. First establish operation-weighted coverage and contrast it
with the old [allocated W1–W4 result](../compact/background/allocated-aligned-bitset-result.md).
Require a complete, correct disposable candidate before whole-model comparison:
cheap one-word/bounds fallbacks, stable copied cursors, ordered cross-word runs,
all queries/tells, replacement escape and independent cloning. Do not add a
fourth-mode tax to every query or generalize SupportSet indiscriminately.
If evidence does not justify two words, record the decision and a precise next
question. Gaps, blocked ranges, allocated multiword storage, prepared arrays,
public variable types and unordered storage are not implemented in this bundle.
They can be proposed as subsequent work with evidence for their different costs.

The final task selects and screens one coherent candidate against every known
regression family, including bounds construction/cloning and value tells even
when the local changes do not target them. It may legitimately return NOT READY.
Task035 remains the existing attended full-qualification task: before its first
measurement, require an explicitly READY integrated screen and user agreement
on the exact candidate and host/session. The first new task adds the new final
screen as a dependency of task035 using its allocated ID; task035 must not run
before that edit or while screening is NOT READY. No duplicate qualification
campaign is added.

Task028 and its pins remain historical. B069 is terminal unresolved at its
frozen 30-second limit in that campaign; never retry, pool or relabel it there.
No average, local improvement, memory saving, or mixed-result retention waives
runtime thresholds. Pair-only source remains unchanged; parent integration is a
separate follow-up. Historical task stopping rules do not override this bundle's
combined evaluation, and none of its investigations authorizes adoption.

## Testing

Use existing Int::Basic/Int::Dom and affected consumer tests for implementation;
add only focused coverage for the discovered missing semantic cases. Use
assertions/sanitizers for representation changes and existing fault tests when
allocation/ownership changes. Keep variant headers and libraries together.

## Validation

For setup, verify that the three domain source files exactly match the retained
arbitrary-base patch, perform a fresh Release library build, run the existing
public differential driver and layout probe, and validate zdev state. Matching
that differential is a seed reconstruction check, not proof of exact-delta
parity: the known advisor cases are explicitly outside its coverage.

Use short isolated operations and generated code before model campaigns. Test
forward and backward traversal, copied iterators, bounds/pair controls, actual
first split and clone-first growth, and dependent tells. Correct black-hole
instance syntax and keep setup outside isolated mutation timing. Match semantic
results before time comparisons. Use repeated search within one process.

Adoption requires the shared compact correctness, structural-memory and full
runtime gates against pinned XOR as well as evidence against current compact.
Old performance waivers do not qualify new source. No broad campaign is needed
to establish this development setup.

## Setup result — September 17

Both checkouts have fresh Release `gecodeint_shared` builds with matching
Apple clang, `-O3 -DNDEBUG`, shared libraries, MPFR enabled and Qt/Gist disabled.
The existing differential driver matches its retained output on both builds.
Layout probes report 64-byte IntVarImp on both sides, 16-byte pair cursors and
24-byte experimental cursors. The advisor probes reproduce the documented
seed delta differences; they are not recorded as passing parity.

The seed's three domain source files match the retained arbitrary-base
candidate exactly. The three targeted patches apply cleanly individually and
together, but remain unapplied. Local documentation links and zdev validation
pass. No full regression or performance acceptance campaign was run for setup.

## Prepare-once array experiment — September 19

Rejected the prepare-once prototype after matched construction and lifecycle
measurements of both array forms across seven lengths and six shapes, with a
separate standalone reference. Word construction savings repeated at roughly
18–80%, but small-array overhead and external-control timing uncertainty
persisted after one longer reversed repeat. The added private declarations,
friendship, prepared constructor, helper branches and testing obligation did
not meet the retention bar. Production and tests match the baseline, with no
public API change or inactive path; no solver or model speedup is claimed. See
the [task-008 evidence](../../misc/compact-inline-word/task008/README.md).

## Combined consumer evaluation — September 19

Do not proceed to full acceptance or adoption. Against the pinned pair control,
the coherent child improved Alpha by 9.7–11.6%, but positional black-hole 0
regressed by 8.4–10.1% at restorations 1/1 and 8/2. Measured word
negative-support decoding remained costly, and an external element value-only
control regressed by about 23% even though it did not use word storage. The
parent subtraction fix remains unresolved, and the pinned XOR control still
fails disjoint replacement, so this evaluation makes no exact-parity claim.

The September 21 review identified additional interacting work: the external
narrowing helper lost caller specialization, iterator-based bounds operations
still allocate temporary pairs before word conversion, and capacity contraction
can allocate immediately before word admission frees the buffer. The next work
and decision rules above replace task-009's proposed individual performance
thresholds and sequential stopping rules. The [task-009 evidence](../../misc/compact-inline-word/task009/README.md)
remains the historical measurement record; this update makes no new timing or
adoption claim.

## External narrowing specialization — September 21

Retain the private compile-time dependency specialization at the nonword
narrowing boundary for its code-size reduction. It removes dependent-only work
from known-independent callers, but the external Element value-only regression
persists in both reversed measurement rounds. Narrowing and pruning inlining did
not repair the regression; their validated patches remain available for later
combined evaluation. No standalone speedup or adoption claim follows. See the
[task-010 evidence](../../misc/compact-inline-word/task010/README.md).

## Native negative word traversal — September 21

Retain the rank-preserving native word traversal candidate for the physical-mask
and combined evaluations. It improves fragmented-word complete DomEq calls in
both reversed rounds and removes repeated run decoding, but bounds/int and
long-run/long-long calls regress and fallback traversal adds instructions.
`IntVarImp` remains 64 bytes; each negative support iterator grows by eight
bytes. No standalone speedup, model acceptance or adoption claim follows. See
the [task-011 evidence](../../misc/compact-inline-word/task011/README.md).

## External narrowing and native seek interaction — September 21

The four-cell B/E/W1/E+W1 comparison passes its checked correctness contracts,
but E+W1 slows positional black-hole 0 at restoration 8/2 by 19.4–20.5%
against E alone. E does not repair that model regression. Alpha remains
uncertain, and the external Element value-only cost persists. Carry E+W1 as a
retained experiment into the physical-support-mask combination, with E as the
control; this is not a model-performance, parity or adoption pass. See the
[task-012 evidence](../../misc/compact-inline-word/task012/README.md).

## Physical word supports and subset tells — September 21

Retain the complete physical-support-mask candidate for combined evaluation.
It removes the word-path Region bitset allocation and range reconstruction,
and fragmented-word complete DomEq calls improve by 7.3–7.4% for `int` and
13.1–13.3% for `long long` against E+W1. Bounds, external, mixed, and long-run
`int` consumers regress; support iterators also grow by 24 bytes, while
`IntVarImp` and the general cursors keep their existing sizes. This is finite
experimental evidence, not an adoption or model-performance result. See the
[task-013 evidence](../../misc/compact-inline-word/task013/README.md).

## Bounds-origin word tells — September 21

Retain direct local-mask construction for word-sized bounds results. Eligible
independent and dependent `narrow_r`, `inter_r`, and `minus_r` tells now avoid
temporary pair-buffer allocation while preserving replacement escape,
single-pass owner visibility, iterator stop behavior, events, deltas, cloning,
and the existing external capacity policy. Assertion and fault-injection builds
pass; no timing, model, or adoption claim follows. See the
[task-014 evidence](../../misc/compact-inline-word/task014/README.md).

## Scalar bound storage before contraction — September 21

Scalar external `lq` and `gq` now normalize eligible word results before
optional pair contraction, avoiding the discarded allocation for two- and
multi-run words. Results remaining external retain the existing growth,
strictly-below-quarter contraction and allocation-failure behavior. Reflected
semantic, exact-delta, allocation-count, threshold and clone checks pass in
fresh assertion builds; `IntVarImp` remains 64 bytes. No timing, model or
adoption claim follows. See the
[task-015 evidence](../../misc/compact-inline-word/task015/README.md).

## Coherent support and transition evaluation — September 21

The full E+W2+T+C candidate passes the checked combined support, transition,
clone and allocation-failure contracts, including assertion-enabled ASan/UBSan.
Retain source pin `24edff2692f2326fbe7c1febe4928f4032c73f00` as the runnable
baseline for task017. No component is omitted and admission is unchanged.
Black-hole 0 at 8/2 improves by 6.2–6.4% in median against E+W1 but remains
12.3–12.6% slower than E and 22.7–23.2% slower than pair. Alpha overlaps E/E+W1
and remains 11.8–12.1% faster than pair. First-round model outliers remain in
the evidence. Word DomEq improves over E/E+W1, while fallback DomEq and external
Element costs persist. This is not a model-performance, parity or adoption
pass; compact-049 and unsupported XOR replacement limitations remain. See the
[task-016 evidence](../../misc/compact-inline-word/task016/README.md).

Retain aligned eager admission for the next compact-word experiment. Both policies pass the focused semantic, layout, sanitizer and allocation-failure gates. Aligned reduces black-hole 0 medians by 10.5–15.2% versus repaired arbitrary admission across 1/1, 8/2 and 32/33 in both reversed rounds, while Alpha ranges overlap. This model benefit justifies narrower coverage here: the 112 constructor cases admit 20 rather than 56 words and require 184 rather than 112 construction/clone pair-buffer requests; fragmented and long-run DomEq consumers are slower. Both variants remain reconstructible in task017. This is not full acceptance: aligned still trails pair at black-hole 1/1 and 8/2, and fallback DomEq/external Element costs persist. One bounded W2 fallback dispatch/state experiment on bounds/external DomEq with word behavior fixed is justified; stop if it cannot improve complete cost without correctness or word-control regressions. Separate full acceptance must first resolve or discharge compact-049 through the parent, refresh/re-pin, retain the independent replacement oracle, and satisfy the shared correctness, memory and runtime gates. See the [task-017 evidence](../../misc/compact-inline-word/task017/README.md).

## W2 fallback payload overlay — September 21

Reject the single SupportSet payload-overlay experiment. It passes the checked
support, traversal, event, assignment and alias contracts, including assertions
and ASan/UBSan, and reduces SupportSet and each support iterator by 16 bytes.
Complete bounds/int nevertheless slows by 1.9–2.4%; aligned fragmented-word/int
slows by 1.8–2.0% and long-run-word/int by 4.1–4.2% in the reversed rounds.
Smaller payload does not reduce the 320-byte caller frames or static stack
references, and explicit fallback payload construction adds stores. The patch,
matched builds, actual support-initialization modes and all samples remain in
[task018](../../misc/compact-inline-word/task018/README.md); production source
is restored to the aligned baseline. This mechanism does not explain or repair
the complete fallback penalty. No broader tuning, longer repeat, model campaign,
parity or adoption claim follows.

## Element local-state iterator contrast — September 21

Reject the single Element index-range iterator prototype as a repair. It passes
all 132 selected tests, the scalar and replacement oracles, and 29,184 support
boundary comparisons. Scalar local state removes two loads from the usual
singleton-range advance, but complete external value-only medians worsen by
2.1% and 4.9% in the reversed rounds and retired instructions increase. The
second round has larger outliers; all samples remain retained. Cursor fields
still reside in memory between ranges, and the remaining writer/finalization
and layout costs are unresolved. Production and permanent tests remain exactly
at the admitted aligned baseline. No second prototype, longer repeat, model
campaign, production follow-up, parity or adoption claim follows. See the
[task019 evidence](../../misc/compact-inline-word/task019/README.md).

## Aligned admission mechanism and bounded memory study — September 21

Keep aligned eager admission as the experimental policy. Against repaired
arbitrary admission, aligned improves positional black-hole 0 medians by
10.1–15.7% across 1/1, 8/2 and 32/33 in the bounded replay, while Alpha remains
uncertain. The policies have identical search work. Actual model snapshots show
that aligned stores 48 signed internal black-hole domains externally instead of
as words and avoids most negative-word binary-seek work, although whole-process
instructions do not fall and the exact time share remains unresolved.

Aligned still trails pairs at black-hole 1/1 and in the clean 8/2 round; the
noisier second 8/2 round does not discharge that regression. Its external pair
storage and copying cost are measurable, while sampled Space-chunk and process
peaks do not show a uniform penalty. These bounded observations do not satisfy
the frozen structural-memory gate or full runtime protocol. Production source
is unchanged, aligned remains reconstructible, and the focused semantic checks
pass. See the [task020 evidence](../../misc/compact-inline-word/task020/README.md).

## Current synthesis and acceptance assessment — September 26

The native aligned candidate fails full qualification on the measured arm64 Mac.
The assessment is complete; candidate acceptance and adoption are not claimed.
The candidate, pair and XOR pins remain respectively
`d0cfe2eefe12dcaad308af72a9e21ed2d03f8c2e`,
`b69e49bd5cf312dc0ecfc5b56a1c4529ef97a19f` and
`802ef9eb3f9047dab50c9960079e0ceb69ded227`.

Correctness prerequisites pass: 54,221 registered full-suite executions,
complete Int and Set::Int subsets, affected assignment checks, CMake check,
both CTest entries, assertion ASan/UBSan probes and 24 stock faults. Retained
differential, exact-delta, stopping, alias, replacement, support, admission,
transition, clone, layout and consumer checks pass. Unsupported XOR replacement
and exactly ten independent-intersection cursor fields remain explicit exclusions;
independent replacement oracles remain retained.

Structural memory passes the tested gates. IntVarImp remains 64 bytes and bounds
allocate no auxiliary domain storage. Fresh/grown/rebuilt storage and exact-live
clones meet the XOR byte limits and medium/high-fragmentation savings. Retained
buffers obey strictly-below-25% contraction and 1.5x growth; clones use exact live
capacity. Shared allocator costs and retained histories remain separate from
fresh-shape gates. Process RSS does not substitute for structural memory.

Ancillary results remain 59 passes, 44 failures and one inconclusive result.
Bounds construction/cloning regress by 7.7%/8.5%, bounds-only endpoint updates
by 28.2%/21.3%, and isolated external clone growth is 3.944x XOR. These hard stops
remain despite model gains. Mandatory XOR results are 16 fail, 1 inconclusive, 282 pass, 1 unresolved-frozen-limit-timeout, 3 unresolved-repeat-conflict.
The supplemental pair panel has 24 pass. Every individual failure,
inconclusive result, timeout and repeat conflict remains in the task028 tables.

B069 was classified terminal unresolved using its two existing failed 30-second
sessions and was never retried. B042 retains its original instability result.
The designated default-propagation XOR black-hole 2 rows completed with identical
content and search statistics at common limits 60/60/240 seconds and retain their
passes; these do not resolve task027's separate reified black-hole 2 timeout.
All sessions remain separate. Job-shop and EFPA task-local adapters passed full
303-row/101-input driver admission; no production example was changed.

Final audits cover frozen identities, prior-file preservation, semantic signatures,
session rules, full row/panel coverage and ownership. No production, managed-state,
staging, commit or adoption change follows. LLC capacity was not exposed and cache
misses were not measured, so no cache-boundary or cache-miss reduction claim is
supported. Leak detection and other platforms remain unvalidated.

## Common-path combination screen — task045

The selected combination is NOT READY. Task045 screens
`cb3a077377310a621a460f7af5b78e276fe93192` plus
`misc/compact-inline-word/task044/candidate.patch`, SHA256
`d30307b4468a261f2fb5e5cc2893a1d5a7d383d79f9cf407ea5f17c4700a82f7`.
It includes the retained041 bounds finalization/recognition and scratch recovery,
retained042 subset/canonical/span finalizers, retained043 deletion boundary and
admission skip, and task044's final adjusted two-word cursors. The selected
Release integer library is SHA256
`329a18a26e027dee45b486c066e5a6960609c66dcdd8c38cc0c91d012ce6b744`.
Complete source/build/driver and loaded-library matching is recorded in task045.
Production code remains the current control at
`b4843ba20229bced1d77c831f70bb2e4a50090b5`; the two-word patch is not adopted.

Retain current production without task044, the pinned September 30 control
`998d3c4036f9b79237add4333cb82fda843e7c1d`, the source-specific041–043
alternatives, and task044's original complete patch as alternatives. Pair
`b69e49bd5cf312dc0ecfc5b56a1c4529ef97a19f` and XOR
`802ef9eb3f9047dab50c9960079e0ceb69ded227` remain comparators. General metadata,
clone headroom, movable windows, SupportSet/Element prototypes, prepare-once
arrays and allocated multiword/gap/block designs remain omitted. Component
evidence explains its own source; favorable rows are not spliced into selected.

All 700 fresh comparison records are complete: 385 pass, 221 fail, 90 are
inconclusive and four have conflicting repeats. Q3233 repeats B231 for pair/XOR,
so these represent 698 distinct workload/control comparisons. The refreshed
104-row XOR ancillary screen gives 52/37/15 pass/fail/inconclusive. The 94 pair
ancillary rows give 64/16/13/1 pass/fail/inconclusive/conflict. Both targeted
29-model panels are refreshed: XOR gives 15/12/1/1 and pair 16/6/5/2. Eleven
separate current-versus-September reference searches pass; they do not certify
the selected combination. No task035 qualification was run.

B140 kakuro/decompose fails every control: 1.096x current, 1.092x September30,
1.307x pair and 1.229x XOR. B164 gcc passes current but fails pair/XOR at
1.054/1.119x and is inconclusive against September30. B230 queens8/2 passes all
four controls, including 0.563x current. Queens1/1 and 32/33 retain pair and
September30 uncertainty. Alpha/qcp/positional reified black-hole0 retain their
individual decisions; P0802/pair conflicts. B231/pair's pass does not erase the
inconclusive same-workload Q3233/pair repeat.

Inner and complete costs disagree. M092 inner mutation fails XOR at 5.440x time
and 3.900x inner instructions while its complete lifecycle passes. Eight-run
construction fails current at 1.883x. Twenty-one-run inner mutation passes pair/
XOR while its complete lifecycle fails. Copied inline traversal retains large
failures or uncertainty. Wide copied external forward traversal is 5.027x
current but inconclusive and fails September30/pair near 5x; backward traversal
fails all three near 4.7x. Complete DomEq has 8 current, 15 pair and 13 XOR failures,
with additional uncertainty. Canonical installation, dependent subtraction,
actual external adoption, bounds/tells, first growth, suffix movement and
histories retain separate adverse results. All six histories fail pair and XOR.

Correctness, assertions, ASan/UBSan, independent replacement/event/delta/alias/
support checks, all 24 stock faults, 45 bounds failure/retry cases and mixed-mode
partial-clone recovery pass. IntVarImp remains 64 bytes; cursors remain
24/24/24/32 bytes. Actual fresh/grown/rebuilt and exact-live clone capacities
pass the structural byte and medium/high-fragment savings limits. Working slack,
1.5x growth and strict-below-25% contraction remain separately checked.
Source-matched allocator diagnostics preserve search equality and lifetime
balances. Selected queens requests zero pair bytes at all three settings;
current requests 402,384/84,696/77,000. Space/shared peaks, payload and process
RSS/footprint remain separate measurements. Memory gains do not waive runtime
failures.

All 315 active non-passes, eight unsupported cells, four conflicts and 107 original
historical non-pass records remain explicit in task045's ledgers. The 91-row
latest historical frontier is separate. Historical034/038 outcomes, the old
24-row pair pass panel and task044's three-sample costs are not selected-source
screening passes. B069 remains terminal unresolved at its frozen 30-second limit,
without launch or retry. The 500ms floor, nine/15-pair agreement, 3% CV,
four-second symmetric escalation boundary and separate 1.03–1.07 repeats are
unchanged. Missing, unsupported, unstable or conflicting evidence is not waived.
Collection spans September 30–October 1 on one arm64 host; other architectures
and Darwin leak detection remain unvalidated. Full attribution is in
`misc/compact-inline-word/task045/README.md`, `coverage.json`, `sessions.json`
and the identity, semantic, memory and per-row audits.

Next decision: retain current production and, if authorized, create one focused
copied-external-pair traversal/complete-DomEq investigation comparing selected
against current. Use the existing wide forward/backward callers and all int/
long-long consumers; inspect complete callers before proposing one local repair.
Preserve queens1/1, 8/2 and 32/33, copied-cursor behavior, replacement/subset
boundaries, detached-output ownership, eager normalization and exact-live clones.
Keep inline traversal, construction, bounds/tells, growth/movement, installation,
other model costs and unstable/unsupported cells separate. This proposal neither
creates a task nor claims to resolve those mechanisms. Task035 still depends
on034 and045 and must not start without a READY integrated screen and human
authorization for the exact candidate and host/session. No adoption, merge or
threshold change is authorized.

## Post-repair integrated screen — task052

The combined candidate is NOT READY. Reconstruct it from
`cb3a077377310a621a460f7af5b78e276fe93192`, then apply task044's candidate
patch, task046's prototype, the task047 kernel fix and Basic regression at
`9474a9a4068af78bcc1c9206551c71426fb59961`, task048's round10 repair,
task049's repair and task050's repair, in that order. Task051 adds no patch.
The [task052 result](../../misc/compact-inline-word/task052/README.md) records
the replay matching all 1297 source files and the complete source/build/driver
identities. Its current control is `6791ea873e55d66e81c0a921e833dfb965636b31`;
pair, XOR and September30 retain the pins above. No historical timing is reused.

All 731 candidate comparisons have terminal records: the original 700 cells
and 31 later-repair controls. There are 29 passes, five failures, 695
inconclusive decisions and two terminal unmeasured errors. Eleven separate
current/September30 references contain ten passes and one inconclusive result.
The [710-entry nonpass ledger](../../misc/compact-inline-word/task052/results/integrated-v1/non-passes.tsv)
retains all 702 candidate nonpasses and eight unsupported cells. No expected
cell is missing. Protocol audit PASS does not establish screening READY.

Five comparisons fail with nine of nine pairs slower and both CVs below 3%:

| Cell/control | Candidate/control ratio |
| --- | ---: |
| P0802/XOR | 1.0540962579541204 |
| C-word-forward/current | 1.3797380996798114 |
| C-word-backward/pair | 3.4176301919190566 |
| C-bounds-forward/XOR | 1.262001938732893 |
| C-fixed-external-isolated_endpoint/current | 1.1507139079851931 |

B042/pair reached its frozen completing limit; B042/XOR timed out during
calibration. Both remain unmeasured nonpasses and were not retried. Unsupported
cells, Q3233/B231's separate decisions, historical exclusions and conflicts,
the 107-row historical ledger and 91-row inherited frontier remain explicit.
B069 remains terminal unresolved at 30 seconds and was not launched.

The saved correctness, integration, source-matched allocation/fault and
structural-memory prerequisites pass. Coverage is arm64 Release and applicable
assertion/ASan/UBSan diagnostics; Darwin leak detection remains disabled and
historical XOR exclusions remain. Payload, allocator peaks, RSS and footprint
are separate measurements. Production and historical evidence are unchanged.

The proposed next investigation is copied one-word cursor traversal using the
existing task050 callers. Forward/current and backward/pair have stable
failures and higher native instruction counts. Check snapshot initialization
and inline range decoding against those controls before proposing a repair;
the cause remains unestablished. Preserve copied-cursor ownership, arithmetic
and the traversal-only timing boundary. This proposal creates no task and
does not authorize repeating completed screen rows.

Task035 depends on034,045 and052 and still requires a READY integrated screen
plus human authorization for the exact candidate and host/session. This
NOT READY result authorizes no full qualification or adoption.

## Post-task052 follow-up work

The next task bundle addresses the five stable failure comparisons and the
measurement uncertainty recorded above. Audit the task050–052 clocks and saved
sessions first, then run one finite measurement pilot. All four required A/A
diagnostics must pass their clock/unit and semantic audits, retained protocol
decisions and 3% decision-clock CV limit, with no unexplained bias, before a
usable result admits fresh local comparisons. Protocol audit PASS alone does
not admit timing. An unusable result still allows caller
analysis and semantic checks, but does not admit new performance claims or a
large screening panel. Host contention remains a hypothesis until checked.

Separate investigations cover copied one-word traversal, bounds cursor
dispatch, external minimum-value deletion and reified black-hole instance 0 at
restoration 8/2. Each starts from the coherent task052 experimental source and
may evaluate one local repair. Preserve correct replayable variants and
supported no-change results for the final combination; timing uncertainty does
not justify added machinery. Use the existing testing level and tools.

New diagnostics and comparisons use new task directories and frozen finite
manifests. They do not resume, retry or overwrite completed historical rows.
Keep the existing acceptance rules, clocks and timing boundaries. A tooling
repair must implement the documented contract; a different measurement or
acceptance policy remains a user decision. Do not change host settings or
terminate unrelated processes.

The final screening task combines compatible retained patches and accounts
for the complete task052 coverage. Check measurement usability, semantic and
structural prerequisites, and the five stable failure cells first. A required
nonpass ends collection with NOT READY and an explicit ledger including all
uncollected cells. Launch the remaining matrix only when these gates permit
it; READY still requires every required screening gate to pass.

Before the first new measurement, the coordinator adds this bundle's final
screening task as another task035 dependency using its allocated ID. Preserve
all existing dependencies and the READY plus exact candidate/host-session
authorization gate. Production, parent-area changes, full qualification and
adoption remain outside this bundle.

## Copied one-word traversal follow-up

Task054 retains the task052 source with no patch. The reconstruction order
stays task044 → task046 → task047 → task048/round10 → task049 → task050.
Separate copy and zero-initialization work is eliminated in the actual copied
callers, while endpoint packing, extraction and decoding remain executed work.
Their time share and the historical traversal slowdowns remain unresolved.

Untimed Release and assertion/ASan/UBSan checks pass, including copied snapshots
after one-word owner mutation and complete int and long long DomEq semantics.
All 48 frozen comparison cells are uncollected because task053 is not-usable;
this is not a speedup or screening pass. Production and the cursor layout
contracts remain unchanged.

Once timing is usable, the next question is whether a bounded scalar-endpoint
change can remove the surviving packing in complete callers while preserving
the shared cursor contracts, and reduce complete copied traversal cost.
Task035 still needs a READY integrated screen and exact candidate/host-session
authorization.

## compact-word-055 — bounds caller investigation

Task055 retains task052 unchanged, with no patch; task054 also has none. Copied bounds traversal bypasses copy stores and word decoding; pair setup and exhaustion remain. Complete int/long-long DomEq adds rank supports, signed residuals and owner tells. Runtime attribution remains unresolved. Shared cursor initialization/accessors/advancement remain the overlap.

Matching task054 semantics are reused; all 112 comparisons remain uncollected/task053-not-usable with zero samples.

Once timing is usable, the smallest question is whether a bounds-only one-pair early exit reduces complete copied traversal cost against unchanged baseline/current/pair/XOR while preserving shared contracts. See misc/compact-inline-word/task055/README.md.

## compact-word-056 — external endpoint investigation

Task056 retains the task052 candidate unchanged, with no guard variant or patch. Reconstruction remains task044 → task046 → task047 → task048/round10 → task049 → task050; tasks054–056 add none. The exact 64-range deletion advances min 0→1 and size 8192→8191, with max 16255, actual capacity 64 and stable storage. Release and assertion/ASan/UBSan checks pass for exact delta [0,0], no-op and independent clones; the wide one-range result also becomes bounds when both word predicates are false. The call-scoped fault counter observes zero pair-buffer requests.

The emitted route reaches normalization rejection and empty notification checks, with no search, suffix movement or allocation. Current's inline eligibility check and larger frame remain separate evidence. The historical 1.150714x failure is causally unresolved; all 24 comparisons are uncollected/task053-not-usable with zero samples. No speedup or screening pass is claimed.

Once measurement is usable, the smallest next question is whether the surviving normalization call materially affects this exact isolated route. See misc/compact-inline-word/task056/README.md.

## compact-word-057 — reified black-hole investigation

Retain task052's candidate and reconstruction order (044/046/047/048-round10/049/050); no repair is justified. Exact P0802 instance-0/reified searches at c_d=8/a_d=2 match candidate/current/pair/XOR solutions and all seven counters, including 484 nodes, 232 failures and 109491 propagations. Reuse the matched untimed checks.

Source/emitted callers cover Element, AbsDom/int DomEq, channel/distinct, branching, owner tells/notifications and clone/restoration; their cost shares remain unknown. Task040 evidence is historical/non-current. Retain the historical 1.0540962579541204 process failure, native search time and retired instructions separately. Make no new performance claim, A/A subtraction or local-win nonregression inference.

Task053 remains not-usable: all 36 prospective P/Alpha/queens cells are uncollected, with zero samples and no ratios. After measurement admission, ask whether repeated int DomEq support reset/tell work accounts for P0802's extra whole-search work at 8/2. B069 remains terminal unresolved30sec; no launch or retry.

## compact-word-058 — screening readiness

Retain task052 unchanged in reconstruction order 044 → 046 → 047 → 048/round10 → 049 → 050; tasks054–057 add no patch. Matched correctness, integration, allocation/fault and actual structural-byte records remain applicable. Task057's exact P0802 current-control record closes the semantic gap; caller cost shares remain unresolved.

The candidate is NOT READY at task053's not-usable timing gate, before five-failure collection. The prospective ledger accounts for all 750 records: 731 candidate decisions and eleven separate references are uncollected/task053-not-usable with zero samples; eight unsupported records remain distinct. Task052's 710-entry ledger and 29 pass/5 fail/695 inconclusive/2 error decisions remain historical only. No timing, B069 launch or retry occurred.

The smallest next task should address the observed same-binary P0802 label bias before a new campaign; its cause remains unknown and no experiment or tolerance is approved here. Task035 depends on058 and still requires READY plus human authorization for the exact candidate and host/session. Full qualification and adoption remain unauthorized. See misc/compact-inline-word/task058/README.md.
