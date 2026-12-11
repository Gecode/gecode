+++
schema_version = 1
id = "compact-039"
key = "integrate-supported-domain-design"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-032", "compact-034", "compact-035", "compact-036", "compact-037", "compact-038"]
+++
# Integrate the supported compact-domain design changes

## Outcome

The smallest justified combination of algorithm, storage, allocator and metadata choices becomes one production implementation ready for the existing final gate.

## Context

The September 11 audit reopens representation decisions because compact improves long scans yet loses on some frequent mutations. The preceding tasks provide a concrete accounting fix and independent evidence for allocator/capacity, metadata/tiny tells, inline pairs, bitmap and live-window alternatives. Their microbenchmarks are not acceptance. Current partial model rows and historical compact-028 results are separate snapshots; compact-015 remains the sole full final gate.

## Boundaries

- Select from the recorded supported alternatives; do not combine every prototype. Prefer the simpler design when evidence does not distinguish them. A measured retention of the current representation is a valid outcome, but unresolved acceptance regressions remain open in compact-015.
- Adopt a structural alternative only with unchanged base footprint, allocation-free bounds, ordered canonical public ranges, complete semantics and a reproducible model benefit tied to reduced work. No credible targeted-model regression may be averaged away to justify adoption. Inconclusive evidence calls for a bounded repeat, not a favorable selection.
- Keep one production implementation and preserve Space-local ownership, clone/recompute behavior, bounded streaming writes and wide-range controls. If two independent changes both qualify, integrate and measure sequentially so their interaction is visible.
- Update the brief to describe the selected final layout, size accounting and capacity/allocation rules. Supersede old implementation-specific decisions explicitly; retain the frozen runtime protocol and structural compactness intent. Keep the structural gate per domain-owned allocated capacity versus replaced XOR-node bytes. Compare shared Space free-list reservations/refills, actual reuse, high-water and lifetime traffic separately for both candidate and XOR; never charge a whole pool refill to one domain.

## Done when

- [x] Document each adopted/rejected alternative with checked evidence and unresolved limits; record the exact selected algorithms, complexity and representation invariants.
- [x] Complete production integration across constructors, queries, scalar and iterator tells, dependent consumers, forward/backward/value iteration, cloning, tracing and relevant set/int interop. Remove prototype backends and diagnostics.
- [x] Validate public domains, cardinality, events/deltas, order, branch ordinal mapping and clone independence. Update the existing MPG draft if the selected representation changes its explanation, leaving the MPG repository uncommitted as the brief requires.
- [x] Demonstrate targeted same-work comparisons against immediate compact parent and XOR across all restoration points; report allocator/high-water evidence and residual instruction/runtime differences. Hand the final source/build and decisions to compact-015 without declaring its gate passed.

## Validation

- Run the complete integer selection, affected consumers/tracing/set interop, and allocation/partial-clone fault suite. Add only missing public-semantic regressions required by adopted changes.
- Use compiler layout and disposable scaling/operation checks for private properties. compact-015 runs the frozen full model matrix and remaining repository-wide acceptance checks.

## Integration

### Disposition

Retain the current compact integer-domain implementation. It has two modes:
authoritative inline bounds with no auxiliary storage, and one external,
contiguous array of canonical ordered `RangePair` values for a sparse domain.
Retain cached cardinality, raw `Space` allocation, capacity 2 followed by
approximately 1.5-times growth, exact-live clone capacity, immediate collapse
of a one-range result to bounds mode, and contraction only when live ranges are
strictly below 25% of capacity. Retain pointer iterators, binary sparse lookup,
the streaming iterator writers with their bounded two-pair rescue and
exceptional direct adoption, and compact-032's kept-cardinality intersection
and two-survivor `lq`/`gq` accounting.

No production source, maintained test, generated file, or MPG file was changed.
Before this verified record was retained, the `.zdev` state was also unchanged.
No correctness defect was found. This is an integration audit, not the final
compact-015 acceptance gate.

### Identity and scope

- Immutable starting snapshot: `W4b14169c817cca97`.
- Current: `41ada2d3bcab0e9aac7311d69d483b4064715ac3`.
- Immediate compact parent: `c1103e2ad8cdbc855421b02c9b41d8d4ccdcd613`.
- Pinned XOR: `802ef9eb3f9047dab50c9960079e0ceb69ded227`.
- Host: Apple Silicon T6000, arm64, macOS 26.6.2 (25G83).
- Compiler: Apple clang 21.0.0 (`clang-2100.3.34.2`), target
  `arm64-apple-darwin25.6.0`; CMake 3.27.6; Ninja 1.11.1.
- Evidence is Apple-Silicon-only. It does not establish performance or ABI
  results for another architecture, compiler, allocator configuration, or OS.

The checkout began and ended clean. From the immediate parent to current, the
only production paths are `gecode/int/var-imp/int.cpp` and `int.hpp`, both from
`8e29e5a769 int: stop accounting discarded range tails` (compact-032). The
production diff from `8e29e5a769` to current is empty; all later commits contain
only retained compact research/state. See `source-identity.txt`.

### Final representation contract

For one live range, `dom` is authoritative, `_pairs == nullptr`,
`_range_count == 1`, `_capacity == 0`, and `_size == dom.width()`. For a sparse
domain, `_pairs` owns exactly one external array; `_range_count >= 2`,
`_capacity >= _range_count`, `dom.min/max` mirror the first/last pair, and
`_size` is the sum of inclusive pair widths. Pairs are increasing, nonempty,
disjoint, and non-adjacent, hence canonical.

`RangePair` is 8 bytes/alignment 4 and `IntVarImp` is 64 bytes/alignment 8 on
this build. The private probe observed null storage for bounds, canonical order
for eight sparse ranges, source capacity 12 cloned to exact capacity 3,
capacity 8 retained at exactly two live ranges, capacity 9 contracted at two
live ranges to 3, and immediate null-storage collapse at one live range.

Initial external capacity is `max(2, required)`. Subsequent growth is
`max(required, current + ceil(current/2))`. A successful sparse clone allocates
exactly `_range_count` pairs. A shrinking result contracts only when
`4 * live < capacity`, and its target is
`max(2, live + ceil(live/2))`. Contraction allocation failure is deliberately
non-fatal: the valid larger buffer is retained. A one-range result collapses
immediately rather than waiting for cloning.

The precise contraction statement is important. Contraction allocates and
copies a smaller buffer, then returns the old buffer to the owning `Space`.
It cannot lower a Space high-water mark already reached. Raw pair-buffer
allocations use the bump path and do **not** directly reuse those returned
buffers. Returned cells can only help later free-list allocation or shared
slack activity. Therefore neither “the pair buffer is reused” nor “contraction
releases high-water memory” is an accurate description.

#### Complexity

Let `R` be live domain ranges, `I` input iterator ranges/values, `O` output
ranges, and `V` enumerated values.

| Operation | Bound |
|---|---:|
| Bounds, assigned/range state, width, cached cardinality | `O(1)` |
| Sparse membership and endpoint ordinal lookup | `O(log R)` |
| Median | `O(1)` in bounds mode, `O(R)` sparse |
| Forward/backward range iteration | `O(R)` total, `O(1)` iterator state |
| Value iteration | `O(R + V)` total |
| Sparse construction and clone | `O(R)` time, `O(R)` pair storage |
| Scalar tells | bounds checks `O(1)`; sparse lookup `O(log R)` plus survivor movement |
| Streaming range/value writers | `O(R + I + O)`; each emitted/moved pair is handled a constant number of times |
| Growth or contraction | `O(R)` copy when it occurs; geometric growth gives amortized linear append work |

The writer rescue is bounded to two pairs. It prevents unread dependent input
from being overwritten while in-place output remains safe. If the frontier or
capacity bound is exceeded, the writer allocates owned output before
publishing it; exceptional completion may directly adopt that canonical
buffer. The public iterators remain pointer-based and expose values/ranges, not
storage ownership.

### Correctness and structure

The complete current selection

```sh
DYLD_LIBRARY_PATH=/private/tmp/compact039-current-build \
  /private/tmp/compact039-current-build/bin/gecode-test \
  -iter 1 -threads 1 -stop true -test '^Int::' -test '^Set::Int'
```

produced 25,528 result lines, all ending in `+`. The temporary verification output was recorded as
`current-complete-tests.txt`.

A disposable public-API probe covered bounds and sparse domains, forward and
backward ranges, values, membership/ordinal behavior, modifications and
events, clone independence, aliases, all six narrow/intersection/subtraction
families with dependent and independent inputs, trace-visible results, and
restoration-style replay. Current and parent are byte-identical: 52,050 bytes,
SHA-256 `6c1d4b9513661071bb90791cf3409d8d296563d55992ca9ae88d18e4d62d21ff`.
Pinned XOR differs only in its already-known overflow-unsafe median at the
positive integer limit: XOR reports `-3`, while parent/current report
`2147483645`. The exact two-line diff was checked in temporary
`public-xor-current-known.diff`; all other public output matches.

The Debug fault build enabled `GECODE_ENABLE_FAULT_INJECTION` and passed:

```text
Fault::Clone::AdvisorCopy +
Fault::Clone::BrancherCopy +
Fault::Clone::PropagatorCopy +
Fault::IntVar::PairBuffer +
```

No maintained test was added: the full surface, public differential, private
storage probe, and fault paths exposed no missing semantic behavior or defect.

### Fixed-work comparison

The compact-028 disposable operations runner was extended with
`inter_keep_first_two`, `lq_keep_first_two`, and `gq_keep_last_two`. Each row
uses internal warmup and five alternating pairs; three noisy rows were extended
symmetrically to nine. Checksums include modification events and final public
size/min/max, and match in every row. Ratios are current/other medians.

| Other | Operation | R=2 | R=8 | R=64 | R=512 | R=16384 |
|---|---|---:|---:|---:|---:|---:|
| parent | intersection instructions | 0.9196 | 0.7305 | 0.2793 | 0.04740 | 0.003223 |
| parent | intersection runtime | 0.8341 | 0.7665 | 0.2966 | 0.04431 | 0.001799 |
| parent | `lq` instructions | 0.99994 | 0.6007 | 0.1976 | 0.03067 | 0.003120 |
| parent | `lq` runtime | 1.0014 | 0.7563 | 0.2112 | 0.02232 | 0.000878 |
| parent | `gq` instructions | 0.9366 | 0.5777 | 0.2308 | 0.03810 | 0.003823 |
| parent | `gq` runtime | 1.0015 | 0.6197 | 0.2232 | 0.02214 | 0.000901 |
| XOR | intersection instructions | 1.4721 | 1.4346 | 0.5779 | 0.08613 | 0.006244 |
| XOR | intersection runtime | 1.4889 | 1.3909 | 0.1662 | 0.01824 | 0.000708 |
| XOR | `lq` instructions | 0.9993 | 0.6210 | 0.2183 | 0.03109 | 0.003120 |
| XOR | `lq` runtime | 0.9949 | 0.5717 | 0.1018 | 0.01232 | 0.000465 |
| XOR | `gq` instructions | 0.9998 | 0.6437 | 0.2245 | 0.03197 | 0.003131 |
| XOR | `gq` runtime | 0.9956 | 0.5761 | 0.09756 | 0.01222 | 0.000483 |

Instruction CVs are at most 0.1125%. Runtime CVs are at most 3% except current
`gq` at R=16384 (4.36%) and current XOR-comparison `lq` at R=16384 (3.07%);
both still have 9/9 directional pairs. The near-empty R=2 parent `lq` runtime
is parity rather than a claim (3/9 directional pairs). The large discarded-tail
wins and identical results directly support compact-032. The current/XOR R=2
and R=8 intersection ratios above 1.05 are retained compact-015 debt, not
accepted by this task.

During verification, full per-row medians, CVs, directions, work units, and raw pairs were in
`fixed-work-summary.tsv` and `fixed-work-raw.tsv`.

### Targeted model comparison

Each binary was explicitly prewarmed. Alpha and reified black-hole were then
run with one thread, seed 1, one solution, restoration settings 1/1, 8/2, and
32/33. Nine alternating pairs were collected first; every row was extended to
15 so there was no asymmetric extension choice. Runtime is driver milliseconds;
instructions are `/usr/bin/time -lp` retired instructions. The preliminary
non-prewarmed pilot was kept separately as discarded evidence and is not used.

Semantic/search tuples match for every current/parent/XOR row. Alpha has one
solution, 6,617 nodes, 3,306 failures, and 50,639/61,002/135,206 propagations.
Reified black-hole has one solution, 484 nodes, 232 failures, and
70,065/109,491/322,109 propagations.

| Other | Model | c-d/a-d | Instructions ratio | Runtime ratio | Ins CV current/other | Runtime CV current/other | Direction ins / runtime |
|---|---|---:|---:|---:|---:|---:|---:|
| parent | Alpha | 1/1 | 0.999043 | 0.987569 | 0.098/0.336% | 6.323/2.572% | 15/15; 10/15 |
| parent | Alpha | 8/2 | 0.999085 | 0.990516 | 0.062/0.064% | 0.937/1.586% | 15/15; 10/15 |
| parent | Alpha | 32/33 | 0.999553 | 1.003084 | 0.035/0.022% | 0.920/0.251% | 13/15; 4/15 |
| parent | black-hole | 1/1 | 0.999041 | 0.995881 | 0.064/0.038% | 1.237/0.802% | 14/15; 9/15 |
| parent | black-hole | 8/2 | 0.999440 | 0.998638 | 0.054/0.022% | 1.363/1.068% | 13/15; 3/15 |
| parent | black-hole | 32/33 | 0.999524 | 0.997123 | 0.127/0.091% | 2.871/1.820% | 13/15; 8/15 |
| XOR | Alpha | 1/1 | 0.987230 | 1.006281 | 0.354/0.078% | 1.711/7.846% | 14/15; 10/15 |
| XOR | Alpha | 8/2 | 0.990060 | 1.015281 | 0.189/0.496% | 2.010/2.062% | 15/15; 4/15 |
| XOR | Alpha | 32/33 | 1.040858 | 1.034277 | 0.060/0.033% | 1.524/1.688% | 0/15; 0/15 |
| XOR | black-hole | 1/1 | 0.984747 | 0.976400 | 0.045/0.037% | 1.026/0.885% | 15/15; 14/15 |
| XOR | black-hole | 8/2 | 0.988138 | 0.983997 | 0.012/0.015% | 0.817/0.627% | 15/15; 14/15 |
| XOR | black-hole | 32/33 | 1.014913 | 1.019055 | 0.098/0.110% | 1.621/1.778% | 0/15; 2/15 |

No current/parent instruction ratio is slower; the largest deviation is below
0.1%. Runtime ratios remain close to parity and do not establish a regression.
The Alpha 1/1 runtime sample remains too noisy after 15 pairs and is treated as
inconclusive. No targeted model current/XOR ratio exceeds 1.05, but Alpha and
black-hole 32/33 still show directional compact debt and remain compact-015's
responsibility. This task does not convert those rows into acceptance.

### Allocator accounting

The compact-033 instrumentation was applied only in disposable trees. For
current and parent, requested pair bytes, allocation counts, raw bump bytes,
free-list calls/refills, Space high-water, clone capacity, first growth, and
lifetime traffic were captured across all six model/settings. The only
current/parent difference is the intended compact-032 reduction in scalar
pair movement; requested bytes and allocator/high-water fields are identical.

| Model | c-d/a-d | Requested bytes current=parent | Moved bytes parent -> current | Current direct pair reuse | All raw bump bytes | Sum/max Space high-water |
|---|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 1,806,688 | 47,152 -> 32,640 | 0 | 18,294,040 | 25,134,080 / 8,192 |
| Alpha | 8/2 | 2,018,832 | 72,656 -> 56,288 | 0 | 18,537,136 | 25,101,312 / 9,216 |
| Alpha | 32/33 | 3,003,280 | 184,128 -> 133,136 | 0 | 19,976,696 | 26,292,224 / 10,240 |
| black-hole | 1/1 | 1,870,872 | 394,408 -> 380,536 | 0 | 17,608,304 | 22,564,864 / 264,192 |
| black-hole | 8/2 | 2,167,128 | 610,392 -> 588,632 | 0 | 19,227,872 | 24,811,520 / 264,192 |
| black-hole | 32/33 | 4,835,392 | 3,149,768 -> 3,091,752 | 0 | 33,482,952 | 40,273,920 / 264,192 |

Current and parent have zero free-list calls and zero refills in these pair
paths. Address-registry direct reuse is zero. The `COMPACT028` records retain
reasoned allocation counts, exact requested bytes, clone-growth and lifetime
traffic; raw stderr is retained for every row.

Pinned XOR's direct `RangeList` counters and manager-level totals provide the
structural control:

| Model | c-d/a-d | Bulk nodes | Clone nodes | Mutation free-list nodes | All `fl_alloc` calls | Shared refills | Shared refill bytes | Sum/max Space high-water |
|---|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 0 | 164,804 | 18,704 | 18,704 | 3,238 | 417,664 | 25,430,016 / 9,216 |
| Alpha | 8/2 | 0 | 147,559 | 34,337 | 34,337 | 5,630 | 766,072 | 25,480,192 / 9,216 |
| Alpha | 32/33 | 0 | 58,965 | 160,534 | 160,534 | 21,312 | 2,731,296 | 26,431,488 / 9,216 |
| black-hole | 1/1 | 102 | 151,848 | 35,498 | 35,498 | 161 | 51,544 | 22,673,408 / 264,192 |
| black-hole | 8/2 | 102 | 153,093 | 51,137 | 51,137 | 162 | 55,136 | 25,122,816 / 264,192 |
| black-hole | 32/33 | 102 | 179,192 | 187,161 | 187,161 | 450 | 294,304 | 39,094,272 / 264,192 |

`Mutation free-list nodes` is a direct domain counter. Manager `fl_alloc`
totals happen to match it in these processes, but refill reservations and
slack are shared Space resources. The table therefore reports refill calls and
bytes separately and does not charge an eight-cell reservation or its traffic
wholesale to one integer domain. Nor does `fl_alloc - refill` prove reuse of a
previously returned domain node. The retained compact-034 address-registry
experiment established actual small-class reuse separately; it also measured
the unacceptable policy cost below.

### Adopted and rejected design decisions

| Decision | Result | Evidence and limit |
|---|---|---|
| Bounds or one external canonical pair array | Adopt | 64-byte ABI, null bounds storage, simple canonical invariant, full semantic/differential pass. |
| Cached cardinality | Adopt | `size()` remains `O(1)`; compact-035 found holes accounting removes no complete writer scan and shifts arithmetic to queries. |
| Raw Space pair allocation | Adopt | Fresh direct pair reuse is zero by design. Compact-034's small-free-list candidate did reuse 12.6–83.6% by class/history, but regressed instructions by 11.35% Alpha and 3.79% black-hole at 32/33 and introduced shared cold reservations. |
| Capacity 2 then 1.5-times growth | Adopt | Structural probe and bounded streaming writers confirm the policy; no fresh correctness or model regression. |
| Exact-live clone | Adopt | Probe proves capacity 3 from source capacity 12. One-spare clone headroom avoided some first growth but paid eight bytes on every sparse clone and produced no 3% model or clone/read win. |
| Strict-below-25% contraction | Adopt | Probe distinguishes 2/8 (no contraction) from 2/9 (capacity 3). Clone-only contraction saved tiny traffic/time but can leave an individual low-live domain owning arbitrarily excessive capacity, violating the per-domain structural bound. |
| Immediate one-range collapse | Adopt | Probe gives null storage/capacity 0 immediately; avoids a permanent extra mode. |
| Pointer iterators and binary sparse lookup | Adopt | Public differential covers direction, values, ordinal behavior, aliases, and clone independence; lookup source is binary. |
| Streaming writers, two-pair rescue, direct adoption | Adopt | Full six-family dependent/independent differential, complete tests, fault recovery, and fixed-work checksums pass. |
| compact-032 kept-cardinality and two-survivor accounting | Adopt | Current/parent allocator fields are otherwise identical; moved bytes fall in all six histories, fixed-work discarded-tail instructions fall sharply, and model instructions do not regress. |
| Holes cardinality / bounds hybrid | Reject | Same object footprint but added mode-dependent meaning/branches; no writer traversal disappears; cached-query workload remains material. |
| Terminal-one-range shortcut | Reject | Isolated 8.5–14.7% win, but zero hits across all six Alpha/black-hole model histories and nine arm64 instructions of writer growth. |
| Two inline pairs | Reject | Allocation savings, but all 27 black-hole instruction pairs regressed 0.879–1.206%; also 38.6% 512-range construction and 11.6% three-range query costs. |
| 64-value bitmap | Reject | Semantically workable but reified black-hole instructions regressed 13.986–17.119%, with extraction/construction/code-size costs. |
| Movable live window | Reject | Measured all-movement ceiling only 0.045–0.056 pairs/tell Alpha and 0.216–0.384 black-hole; benefit is a strict subset while every sparse access would gain offset/ownership complexity. |

The alternatives are rejected individually. They are not combined: none
qualified independently, and combining modes would compound branches,
ownership states, testing surface, and hot-path code without evidence of an
offsetting workload win.

### Residue and documentation

Current production/generated/test searches contain no compact diagnostic or
prototype token and none of the historical XOR-list macros
`GECODE_INT_RL2PD`, `GECODE_INT_PD2RL`, or `RangeList::prevnext`. Pinned XOR
does contain those macros and calls, as expected. The XOR expression in
`gecode/int/view-val-graph/comb-ptr-flag.hpp` encodes two endpoint pointers and
is unrelated to the removed integer-domain linked list. See
`residue-audit.txt`.

`/Users/zayenz/gecode/mpg/rst/content/variables/index.rst` was inspected
read-only (SHA-256
`275a5c2af8933969090981a5bfe0dc8a175471c94e00aad4245a03185352eacf`).
Its integer-variable paragraph already documents inline bounds/no buffer,
contiguous ordered canonical range pairs managed by the Space, replacement of
the XOR list, cached cardinality, dependency-safe iterators, exact-live sparse
clone buffers, and recomputation replay. The selected design does not change
that contract, so an MPG edit or rebuild would add no value. No screenshot was
touched.

### Reproduction commands and retained artifacts

All three detached source/build pairs used this configuration:

```sh
cmake -S SRC -B BUILD -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE='-O3 -DNDEBUG' \
  -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON \
  -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
cmake --build BUILD --target gecode-test alpha black-hole -j 8
```

The source trees are `/private/tmp/compact039-{current,parent,xor}-src`; build
trees are the corresponding `-build` paths. `build-identities.txt` records
revision, compiler/host, SHA-256 for `gecode-test`, `alpha`, `black-hole`,
`libgecodeint`, and `libgecodekernel`, plus `otool -L` load commands. Each
executable's rpaths resolve its matching build libraries; MPFR/GMP resolve from
Homebrew and libc++/libSystem from macOS. `loaded-libraries.txt` records one
`DYLD_PRINT_LIBRARIES=1` execution per variant and confirms those resolved
paths at runtime.

The public/private probes were built against each matching source/build with:

```sh
c++ -O3 -DNDEBUG -std=c++17 -I SRC PROBE.cpp -L BUILD \
  -Wl,-rpath,BUILD -lgecodeminimodel -lgecodeint -lgecodesearch \
  -lgecodekernel -lgecodesupport -o PROBE
DYLD_LIBRARY_PATH=BUILD PROBE
```

The fixed runner is reproduced by `run-fixed-work.sh` and analyzed by
`analyze-fixed-work.py`. The model campaign is reproduced by
`run-models.sh 1 9` followed by `run-models.sh 10 15`, then
`analyze-models.py`. The instrumentation tree applies
`.zdev/compact/background/compact-033-instrumentation.patch` only to disposable
copies; `summarize-allocator.sh` regenerates `allocator-summary.tsv` from the
temporary per-process output.

Temporary artifacts audited by the independent verifier under
`/private/tmp/compact039-artifacts/`:

- `source-identity.txt`, `build-identities.txt`, `residue-audit.txt`,
  `loaded-libraries.txt`, `mpg-readonly.txt`;
- `current-complete-tests.txt`, `fault-tests.txt`;
- `compact039-public-differential.cpp`, `public-{current,parent,xor}.txt`, and
  both public diff files;
- `compact039-storage-probe.cpp`, `storage-probe.txt`, `record-layouts.txt`;
- `compact039-operations.cpp`, `run-fixed-work.sh`,
  `fixed-work-{raw,summary}.tsv`;
- `run-models.sh`, `analyze-models.py`, discarded
  `model-pilot-no-warmup.tsv`, accepted `model-raw.tsv`, and
  `model-summary.tsv`;
- `allocator/`, `summarize-allocator.sh`, and `allocator-summary.tsv`.

An SHA-256 manifest beside these artifacts covers their exact identities.

### Handoff

The selected implementation is ready to retain without a production change.
The frozen compact-015 task remains responsible for the final end-to-end gate,
including the pinned-XOR debts: small two/eight-range intersection setup,
previously retained split/bounds/movement controls, and the directional Alpha
and reified-black-hole 32/33 model rows. compact-039 neither waives those debts
nor claims final acceptance.

## Result

Selected the existing two-mode compact pair-buffer implementation with compact-032 accounting as the smallest supported production design; rejected all additional representation and allocator modes, with no source or test change.

Validation:

- Independent verifier audited every SHA-256 artifact, replayed analyzers, storage probes, complete Int/Set::Int tests, and PairBuffer/clone fault checks.
- Current and parent public output matched byte-for-byte; targeted model semantics/search matched all three builds and showed no credible current-versus-parent regression.
- Three-way fixed-work confirmed constant discarded-tail work; allocator accounting separated raw pair traffic, shared free-list refills, reuse, and Space high-water.
- Snapshot W4b14169c817cca97 remained equal through verification; MPG was inspected read-only and the selected representation required no update.
