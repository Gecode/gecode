# Compact pairs and inline-word development

Decision and investigation synthesis, 2026-09-17.

## Objective and coexistence

Keep two buildable source variants available for continued development:

| Variant | Branch / zdev area | Role |
| --- | --- | --- |
| Bounds and contiguous pairs | `feature/compact` / `compact` | Pair-only implementation and moving comparison control. |
| Bounds, pairs and an inline word | `feature/compact-word` / `compact-word` | Experimental child of compact; develop and measure without replacing the pair-only control. |
| Historical XOR domains | `feature/compact-baseline` | Pinned comparison at `802ef9eb3f9047dab50c9960079e0ceb69ded227`. |

Use separate Git worktrees and build directories. There is one domain backend
per build: no production feature selector, runtime dispatch between complete
backends, copied source tree, or new generic container. Ordinary dispatch among
bounds, pairs and words remains part of the experimental backend.

Seed the child from the retained compact-047 arbitrary-base patch. It covers
fragmented domains whose inclusive span is at most 64, including spans crossing
an aligned boundary. This choice provides a complete editable starting point;
it does not reverse compact-048's rejection or establish that arbitrary-base
admission is best. Preserve the independent aligned patch and all previous
evidence in `misc/compact-inline-word/`.

The child is experimental and has known correctness-contract and performance
defects listed below. Small investigation patches are starting points for
reviewed implementation, not accepted production changes. Keep both branches
available when an experiment fails. Do not delete a candidate as a substitute
for recording what failed.

## What the targeted investigations establish

Review baseline: compact `5ce17a5e32`, with production domain source unchanged
from the compact-047 baseline. Candidate source is the retained
`misc/compact-inline-word/arbitrary-base.patch`. Measurements below are small
Apple Silicon diagnostics with Apple clang 21, C++17 and `-O3 -DNDEBUG`.
They are not qualified wall-time results or a new full-model acceptance gate.

### Cursor organization

The retained self-pointer cursor makes its own address observable. Its pair
increment has a mode comparison and a stack store; the compiled consumer loses
the current pair loop's vectorization. See
`misc/compact-inline-word/codegen/aligned.txt` and `codegen/baseline.txt`.

A probe in the actual headers replaced the self-pointer with an invariant
mode flag, a union of pair pointer and trivial cached endpoints, and a union
of end pointer and remaining bits. Both cursors remain 24 bytes. Forward and
backward pair consumers vectorize with no stack references. Conditional source
accessors do not imply conditional work on every emitted range: the compiler
can separate loops using the stable mode. Preserve defined union lifetimes;
the final probe uses a trivial `{ int min, max; }` cached pair.

Three short alternating runs of one million calls produced approximately:

| Consumer | XOR | Current pairs | Original word candidate | Stable-mode cursor |
| --- | ---: | ---: | ---: | ---: |
| R64 forward | 785 | 161 | 855 | 155 |
| R64 backward | 785 | 219 | 792 | 219 |
| R3 traversal with copies | 91 | 99 | 233 | 171 |
| R16 traversal with copies | 403 | 167 | 991 | 719 |

Values are retired instructions per call, rounded. Ordering, exhaustion,
copy construction, assignment, copy independence and checksums agreed.
Pair traversal can beat XOR substantially; word run decoding still costs more
in these consumers. Earlier exploratory cursor timings are superseded.

### Constructors

The candidate repeatedly stores the partial bitmap and reloads IntSet
metadata; its pair fallback reloads the output pointer between endpoint stores.
The retained constructor disassembly shows these operations directly.

A standalone constructor probe accumulated into local scalars, published once,
used a simpler mask under the fragmented-one-word precondition, and kept a
local destination pointer for the pair loop:

| Shape | Candidate instructions/variable | Probe | Pair control |
| --- | ---: | ---: | ---: |
| R16 word | 382 | 164 | 128 |
| R64 external pairs | 835 | 186 | 175 |

This does not prove a model speedup or pass the old construction gate. It does
disprove the claim that the entire regression is an unavoidable encoding cost.
Use local state and inspect the whole caller's generated code before changing
the representation again.

`gecode/int/array.cpp` also repeats encoding of the same IntSet for every
variable. Preparing eligible word state once per array/argument-array
constructor would reduce encoding work from O(variables * ranges) to
O(ranges + variables). This is an unmeasured opportunity, not part of the
constructor numbers above. Keep variables independently owned; no global cache
or shared mutable domain is needed.

### First split and word mutation

The retained candidate leaves `nq_range`'s pair allocation intact. An eligible
first split therefore does not enter word mode. The direct-split probe builds
the interval word, clears the known-present interior bit, decrements size and
notifies with `ME_INT_DOM` and delta `[m,m]`. No scans or popcount are required.

Boundary cases, including negative values, span 64, wider fallback and integer
limits, matched domain/event checksums; 868 eligible cases entered word mode.
The isolated first-split probe used about 97 instructions versus 104 before.
Three alternating repeats did not establish a wall-time improvement. An initial
large elapsed-time difference did not reproduce and must not be cited as a win.

Word `narrow_r` also builds ranges and can allocate pair storage before
re-encoding the result. For genuine narrowing, a domain that fits in one word
cannot grow out of that word. Accumulating a local result word also preserves
dependent input visibility until publication. Clarify the existing narrow_r
subset/replacement precondition before specializing it; do not silently turn
replacement into intersection. narrow_v retains its repaired intersection
semantics.

Scalar lq/gq wrappers already establish nonempty results and one changed
endpoint. The word path should scan only that endpoint, count once, and use
size == width for collapse. General intersection/subtraction should compare
the result word with the old word before counting, scanning or writing.

### Actual consumer profile

Two sequential five-second samples of the retained black-hole workload at
32/33 restoration found Linear::DomEq self samples rising from 556/4037
(13.8%) to 806/3984 (20.2%) with the arbitrary-base candidate. Scalar nq_full
plus nq_sparse fell from 384/4037 (9.5%) to 263/3984 (6.6%). Candidate sampled
instructions map into backward range skipping in
`gecode/int/linear/int-dom.hpp`, `NegSupportIter::reset`.

Element propagation is another major consumer. Its candidate prune_idx and
prune_val functions were outlined; include them when comparing with the old
combined propagate symbol. Samples are diagnostic, not absolute time attribution
or proof that the corrected cursor improves the whole solver.

## Correctness and measurement repairs

These observations supersede overly broad conclusions in the retained reports,
without changing their historical results or completed task statuses.

- On `{0,4,8}`, lq(6) reports delta `[5,8]` in current/XOR but `[7,8]` in both
  word candidates; gq(2) reports `[0,3]` versus `[0,1]`. Actual advisor probes
  reproduced this. Derive deltas from the resulting endpoint, not the requested
  threshold. This is an exact-delta contract mismatch, not evidence of wrong
  solutions.
- Current pair minus_r on `[0,10]` with removal ranges `[0,2],[100,110] gives
  generic delta instead of XOR's `[0,2]` and unnecessarily allocates pairs.
  Recover the one-relevant-range shortcut after skipping irrelevant prefixes;
  preserve input consumption. Fix this common issue on compact first.
- `qualified-fixed-work.cpp` includes source construction inside mutation
  measurements. Keep such lifecycle totals, but measure mutation separately.
  Its R16 split/collapse does a no-op and failure; clone-first mostly clones
  many variables and changes one endpoint. Verify transitions outside timing.
- The retained model runner starts a new process for each repetition. Gecode's
  `-mode time -samples N -iterations N` repeats search within a process and
  avoids treating accumulated process startup as amortized solver work.
- Black-hole instance selection is positional. Retained commands ending in
  `-size 2` select instance zero through atoi("-size"). They do not measure
  instance two. Preserve those results as instance-zero diagnostics; use
  positional `0` to reproduce them and positional `2` for the intended case,
  after all flags. An unknown flag earlier can also prevent later flags from
  being parsed. Compare semantic/search results before timing.
- Backward performance was absent from the focused timing matrix despite its
  observed demand. Include the actual negative-support consumer. Initial R16
  IntSet construction was absent from the measured Alpha/black-hole populations;
  its synthetic gate does not establish where solver time is spent.

## Portable bit utilities

Use the approach established by feature/word-vectors, particularly
`gecode/support/int-type.hpp` at commit `11cb7d9903`: precise fixed-width
operations, efficient compiler/platform implementations, and portable fallbacks.
Its count_leading_zeros_64 and count_trailing_zeros_64 return 64 for zero. In a
probe their actual definitions compiled to CLZ and RBIT;CLZ without extra zero
branches on arm64, and LZCNT/TZCNT when cross-compiled for x86-64-v3. No x86
runtime measurements were made.

Coordinate reuse of these helpers without importing the entire WordVar branch.
Do not duplicate their definitions if the branches are later combined. Put new
population-count, mask or run operations in Support only when this work needs
them, following existing configuration and fallback conventions. Domain code
should not contain its own compiler-selection machinery. Avoid shift-by-64 and
zero-input undefined behavior; validate helper contracts at boundaries. A clear
total function can optimize better than adding caller-side checks everywhere.

## Implementation and investigation sequence

1. Repair the two exact-delta cases and the few misleading benchmark inputs.
   Add only focused semantic regressions for real missing behavior. Preserve
   all previous experiment evidence and labels explaining superseded results.
2. Integrate the stable-mode cursor into the child, with forward/backward,
   copy and real consumer checks. Inspect the complete optimized linear reset
   consumer as well as the simple traversal loops. Keep pair/bounds behavior
   native and verify its parity before changing word decoding.
3. Apply local constructor accumulation and native pair-copy state. Separately
   investigate preparing identical word domains once per array constructor.
   Verify standalone and array creation independently.
4. Complete word-native mutation: direct first split, local-word narrowing,
   no-op checks before finalization, and specialized scalar bounds/deltas.
   Dependent input must see the unchanged owner until consumed. Keep the pair
   streaming writers and their bounded rescue storage.
5. Evaluate the resulting coherent child against pinned current pairs and XOR
   in the measured linear and element consumers and correct in-process model
   runs. Include both black-hole instances zero and two, Alpha, a bounds-heavy
   control, and 1/1, 8/2, 32/33 restoration where relevant. Freeze each compared
   revision and flags within a session; do not time concurrent benchmark jobs.
6. If word decoding still dominates, investigate one measured consumer's native
   word seek/value/mask operation. Keep cheap arithmetic value iteration for
   long ranges. Do not redesign all propagators or choose admission solely by
   eligibility coverage. Aligned versus arbitrary-base admission remains open.
7. Only after focused evidence supports the combined candidate, run the full
   shared acceptance campaign and propose adoption separately. Allocated
   multiword bitsets remain a later alternative requiring demonstrated demand.

The old self-pointer requirement is superseded for the child. Preserve the
64-byte domain object, allocation-free bounds, cached cardinality, ordered
iteration, Space-local ownership and independent clones. Cloning remains the
primary compaction point; retain the existing growth and shrink policy for
external pairs until evidence justifies changing it. No acceptance waiver from
compact-015 applies to new source.

## Working and testing policy

Put common pair fixes on compact first, then refresh the child through zdev's
parent/rebase workflow when safe. Keep word-only changes on compact-word.
Pin both revisions for a comparison instead of benchmarking moving branch tips.
Use each worktree's own headers, generated configuration and libraries; never
mix cursor or IntVarImp layouts across builds. A failed experiment remains on
its branch with its findings recorded.

Use existing Int::Basic, Int::Dom and relevant consumer checks, the retained
differential driver, assertions/sanitizers for changed representation paths,
and existing fault checks when ownership/allocation changes. Correctness and
generated-code probes precede model timing. Keep probes in the existing
experiment directory; no new benchmark framework or combinatorial matrix.

This plan records accepted direction, not completed implementation or new task
statuses. The compact-word brief owns future child work and references this
shared analysis. Historical compact-001 through compact-048 remain unchanged.
