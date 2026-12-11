# Cheaper aligned inline-word result

Investigation, 2026-09-14. Reject the aligned one-word candidate. Production
and maintained tests remain unchanged. The disposable candidate, builds,
runners, disassemblies, raw tables and manifests remain under
`/private/tmp/compact044-*` for independent verification.

## Candidate

The candidate is the complete compact-040 surface reorganized around one
aligned inline `uint64_t`, bounds, and the unchanged pair fallback. Word base
is `int64(v)-int64(uint32(v)&63)`, and admission requires equal aligned bases
for both authoritative bounds. `[63,126]` and `[-1,0]` therefore stay in pair
mode. Demand did not justify a second arbitrary-base variant.

`IntVarImp` is 64 bytes. Bounds remain allocation-free. The union holds either
the existing pointer/capacity fields or bits/base; range count selects word,
bounds, or pair mode. `IntVarImpFwd`, `IntVarImpBwd`, and `IntVarRanges` remain
16 bytes; `IntVarValues` remains its existing 24 bytes. A word cursor packs its
cached 6-bit run endpoints and next scan position into its 64-bit state. It
decodes once at initialization/increment; accessors inspect the cursor tag and
cached endpoints without reloading domain mode or rescanning bits.

Eligible `IntSet` construction performs one metadata admission check and masks
ranges directly into the aligned word. Rejected input uses the original pair
copy loop. An eligible interior bounds deletion forms the word and clears the
bit directly, without pair allocation. A known-present interior word `nq`
stores one cleared word, decrements cached size, and notifies `ME_INT_DOM` with
the exact scalar delta without population count or endpoint scan. Hole deletion
returns before stores. Endpoint `nq`, `lq`, and `gq` use affected-end scans;
`eq` commits assignment directly. Bulk operations consume dependent input
before publication, return unchanged masks before recount/store, and otherwise
repair size and endpoints once. Pair-only loops and all six range/value tell
families remain those of the complete compact-040 candidate.

## Correctness and contracts

The compact-037 545-line public differential is byte-identical to current and
the allocated candidate, SHA-256
`83b32978f89a2af4bd693a15116b24de3fdff8bcc339b8d31c80f9e4bcc55936`.
It covers all scalar and iterator tells, both dependency settings, aliases,
negative/limit and 63/64/65 boundaries, zero/full words, deltas, ordering,
transitions, and clone independence. Focused `Int::Basic` and `Int::Dom` pass.
A Debug ASan+UBSan differential passes with both sanitizers halting on error
and has the same digest.

The disposable fault build passes `Fault::IntVar::PairBuffer` and selected
Advisor/Brancher/Propagator clone suites. Eligible construction, first split,
interior update, and inline clone leave the pair-buffer failpoint armed; wider
construction, replacement, pair clone, and growth retain their established
ownership/failure behavior. Inline requested/live auxiliary bytes are zero.
Pair requested bytes, Space allocator high-water, whole-process RSS, and
physical footprint remain separate categories; this candidate introduces no
new allocation category.

Apple clang 21.0.0, arm64, Release disassembly is retained in
`compact044-codegen-all.txt` and the extracted `compact044-codegen-nq.txt`.
The direct interior branch contains no `cnt`, `clz`, or `rbit`; endpoint
deletion calls the general commit. Guarded mask helpers avoid shift-by-64 and
zero scans. The complete binary and symbol/disassembly hashes are retained
beside the raw evidence.

## Measurements and qualification

Current compact and pinned XOR (`802ef9eb3f9047dab50c9960079e0ceb69ded227`)
were separate frozen builds. Fixed work used alternating candidate/current/XOR
order and identical semantic checksums. Sessions start at nine pairs and extend
to 15 when unstable. Some retained diagnostic sessions remain unstable or too
short; they are explicitly inconclusive below and excluded from disposition.
Raw and summary
tables are `compact044-fixed*.tsv`, `compact044-direct-split.tsv`, and
`compact044-*-summary.txt`.

Representative candidate/current instruction and wall ratios are:

| operation | shape | instructions | wall | result |
| --- | ---: | ---: | ---: | --- |
| direct aligned first split `[0,63] \\ {32}` | W1 | 1.238 | 0.954 | wall saving is below 10%; instructions regress |
| clone then first-run endpoint `nq(1)` | aligned R16 | 0.747 | 0.653 | clone/update combination qualifies; does not isolate interior fast path |
| cached range iteration | aligned R16 | 6.676 | 9.835 | inconclusive: XOR CV 4.18%; excluded |
| bounds query | R1 | 1.069 | 0.837 | this query mix is faster; bounds construction and traversal regress |
| bounds clone | R1 | 1.001 | 0.974 | stable, no directional XOR conclusion |
| wide pair query | R64 | 1.024 | 1.025 | neutral |
| wide pair front deletion | R64 | 2.407 | 1.483 | shared-path regression |
| wide pair first drop | R64 | 2.301 | 1.456 | shared-path regression |

Direct construction still loses 3.415x instructions and 1.508x wall at the
aligned R16 target; masking avoided buffering but did not make fragmented
construction competitive. Cached traversal removed repeated scans in source
and generated accessors but did not remove the word-run decoding and mode cost.

Targeted models used fresh exact-content/search checks and alternating nine
pairs. Every retained median batch is at least 500 ms; two marginal cells were
rerun with higher iteration counts. Ratios are instruction/wall, and CV order
is candidate/current/XOR. All candidate/current/XOR solution content and search
tuples match exactly. No 303-row campaign ran.

| model, restoration | current I/W | XOR I/W | CV % |
| --- | --- | --- | --- |
| Alpha 1/1 | 0.955/0.886 | 0.939/0.879 | 0.36/0.45/0.56 |
| Alpha 8/2 | 0.961/0.910 | 0.949/0.908 | 1.03/0.35/0.58 |
| Alpha 32/33 | 0.949/0.903 | 1.001/0.927 | 0.45/0.21/1.14 |
| reified black-hole 1/1 | 1.160/1.108 | 1.130/1.080 | 0.46/0.57/0.39 |
| reified black-hole 8/2 | 1.175/1.121 | 1.153/1.097 | 0.38/1.50/0.43 |
| reified black-hole 32/33 | 1.124/1.042 | 1.135/1.048 | 0.42/0.33/0.57 |
| B1 all-interval 1/1 | 1.040/1.025 | 1.062/1.068 | 1.49/0.61/0.28 |
| A15 black-hole 32/33, diagnostic | 1.098/1.051 | 1.100/1.052 | 1.23/1.91/2.64 |

A15 wall time comes from a separate 30-process-per-row external batch; its
near-boundary result is excluded from disposition, as detailed below.

## Fixed-work operation specification

The retained `compact037-fixed-bench.cpp` is the exact common source of all
three `compact044-fixed-*` runners (SHA-256
`c6f0255170295e2ea1e29dc0ba4d741f52613fa77e2e03559acc2ffd5fb4793c`).
A byte-identical copy is retained as `compact044-fixed-source.cpp`.
Each process runs one discarded batch, then the fixed batch count in its JSON.
Each batch times setup, operation and destruction together. It constructs
`N=min(8192,262144/R)` variables from an `IntSet`. Ordinary R1 is `[0,127]`;
R16 consists of `[4k,4k+1]`, `0<=k<16`; R64 consists of
`[256k,256k+127]`, `0<=k<64`. `front_delete` instead uses singletons at
those same strides. The operation and checksum specification is:

| TSV operation | Sequence per batch | Checksum and interpretation |
| --- | --- | --- |
| construct | Construct/status/destroy eight Spaces | Sum status, first size, last maximum |
| query | 64 passes over all variables | Sum min, max, size, median, both regrets and membership of median; median is evaluated twice |
| iterate | 64 forward range passes | Sum every range min and max; an endpoint-sum probe, supplemented by values and actual consumers below |
| clone | Clone/delete stable source 32 times | Sum first clone size |
| clone_first | Clone, `nq(min+1)` on first variable, delete; 16 repeats | Sum event and resulting size; R16 deletes run endpoint 1, R64 deletes interior 1 |
| split_collapse | `nq(64)`, then `gq(65)` on every variable | Sum events; R1 really splits then collapses; R16 is no-op then failure; R64 splits/trims its first run and remains pairs |
| front_delete | `nq(0)` on each singleton-fragmented domain | Sum events; R1 is assignment failure, R16 removes first singleton, R64 removes first pair |
| drop_first | `gq(256)` on each ordinary domain | Sum events; R1/R16 fail, R64 removes its first pair |

Except construction, each batch also adds the source's first variable size,
min and max. Failed cases record these cached fields without reusing the Space.
They are failure-path controls, not evidence of ordinary bounds updates.
Construction, bounds queries, traversal and clone provide the bounds-heavy R1
controls. The separate `compact044-direct-split.cpp` times only `nq(32)` on
8192 fresh `[0,63]` variables, excluding setup/destruction; it sums events,
including its discarded warm-up. Its SHA-256 is
`559a3c4c3fd9c6fab200617f67983e13dd1d8082410e7fb4f0a1d3fd573fc164`.

R1 starts in bounds mode on all sides. R16 is word mode only on the candidate;
current compact uses pairs and pinned XOR uses its original linked ranges.
"Pair control" below refers to the candidate/current physical representation;
the XOR side always retains its original representation.
All R64 controls use the same setup, operation sequence and checksum source
on every side. Their min/max lie in different aligned words; construction,
queries, traversal, cloning and endpoint edits leave multiple wide ranges.
Candidate admission (`int_var_same_word` in the constructor and normalizer)
therefore cannot choose word mode. The scalar R1 split at 64 similarly creates
pairs `[0,63],[65,127]` before collapsing to bounds. These facts follow from
the actual interval endpoints and admission predicate, independently of timings.
The new R512 control below similarly remains pairs throughout.

Ratios below are candidate/current and candidate/XOR, each instruction/wall.
CV lists candidate/current/XOR percentages. `Q` means all three sides have CV
at most 3%, every measured batch reaches 500 ms, and each comparison has at
least 7/9 or 12/15 agreeing directions; `I` means inconclusive and excluded.
This conservative three-side classification also excludes a stable current
comparison when its XOR control is noisy. It does not equate a small difference
with an important effect. The complete retained legacy matrix is:

| operation/R | current I/W | XOR I/W | pairs | CV % C/P/X | min ms | status |
| --- | --- | --- | ---: | --- | ---: | --- |
| direct split/[0,63] | 1.238/0.954 | 1.174/0.832 | 9 | 0.39/0.40/0.22 | 557 | Q |
| construct/1 | 1.090/1.059 | 1.124/1.150 | 15 | 2.61/0.48/0.18 | 568 | Q |
| construct/16 | 3.415/1.508 | 1.352/1.130 | 9 | 0.45/0.26/0.19 | 559 | Q |
| construct/64 | 5.268/1.950 | 1.254/1.011 | 9 | 0.20/0.30/0.89 | 518 | Q |
| query/1 | 1.069/0.837 | 1.069/0.775 | 9 | 0.16/0.10/0.45 | 545 | Q |
| query/16 | 0.877/1.224 | 0.787/1.132 | 9 | 0.87/0.42/0.44 | 528 | Q |
| query/64 | 1.024/1.025 | 0.773/0.435 | 9 | 0.36/0.56/1.37 | 711 | Q |
| iterate/1 | 0.968/1.175 | 1.465/1.416 | 9 | 0.25/0.54/0.59 | 540 | Q |
| iterate/16 | 6.676/9.835 | 2.724/4.954 | 15 | 1.09/2.54/4.18 | 526 | I |
| iterate/64 | 4.866/4.088 | 1.014/0.392 | 9 | 0.35/0.57/0.28 | 534 | Q |
| clone/1 | 1.001/0.974 | 1.016/1.002 | 9 | 0.88/0.41/0.30 | 512 | I |
| clone/16 | 0.676/0.568 | 0.167/0.205 | 9 | 1.70/4.24/2.44 | 582 | I |
| clone/64 | 1.103/1.016 | 0.129/0.194 | 9 | 11.80/12.35/11.33 | 1097 | I |
| clone_first/1 | 1.003/0.974 | 1.001/0.980 | 9 | 0.23/0.98/0.40 | 493 | I |
| clone_first/16 | 0.747/0.653 | 0.186/0.230 | 9 | 0.28/1.57/0.93 | 586 | Q |
| clone_first/64 | 1.197/1.026 | 0.142/0.185 | 9 | 6.90/5.64/6.96 | 1177 | I |
| split_collapse/1 | 1.069/1.007 | 1.288/1.246 | 15 | 0.49/3.77/7.26 | 530 | I |
| split_collapse/16 | 2.011/1.248 | 1.290/1.121 | 9 | 0.18/0.29/0.24 | 514 | Q, failure |
| split_collapse/64 | 1.945/1.316 | 1.628/1.570 | 9 | 1.94/0.57/1.75 | 647 | Q |
| front_delete/1 | 1.024/0.966 | 1.180/1.108 | 9 | 0.95/0.37/0.73 | 535 | Q, failure |
| front_delete/16 | 1.621/1.103 | 1.351/1.159 | 9 | 4.59/4.49/0.54 | 509 | I |
| front_delete/64 | 2.407/1.483 | 1.433/1.243 | 9 | 2.68/1.83/1.81 | 536 | Q |
| drop_first/1 | 0.945/0.938 | 1.104/1.108 | 15 | 12.08/7.47/8.70 | 522 | I, failure |
| drop_first/16 | 1.886/1.205 | 1.266/1.115 | 9 | 0.43/0.32/0.29 | 501 | Q, failure |
| drop_first/64 | 2.301/1.456 | 1.375/1.205 | 9 | 2.79/0.21/0.81 | 519 | Q |

Use `fixed.tsv`, override matching keys with `fixed-supplement.tsv`, then
replace with stability sessions starting at pair 1, or append stability pairs
10–15 to their matching supplement session. The old `fixed-final.tsv` covers
only a subset and omits the latest drop-first extension; it is retained as an
earlier diagnostic, not the complete qualified matrix. No different batch
counts are pooled. Every `I` comparison above, including combined aligned-R16
iteration and R1 split/collapse, is excluded from the disposition; there is no
claim that their ratios passed the stability gate.

## Focused coverage supplement

`compact044-coverage.cpp` uses 512 variables per Space, one discarded warm-up
batch, and identical source/arguments on all three sides. Setup, `status()` and
destruction are outside the measured interval. R2 is `[0,30] ∪ [32,63]`
(two long runs); R16 is `[4k,4k+1]` (16 short runs); R512 is
`[256k,256k+127]`, `0<=k<512`. R2/R16 are candidate words; R512's unchanged
domain spans `[0,130943]`, so it must remain pairs for every operation.

| operation | Exact measured sequence on each variable | Checksum |
| --- | --- | --- |
| interior/R2 | `nq(16)` once, strictly inside the first run and outer bounds | Event |
| hole/R2 | `nq(31)` once, already absent | Event |
| endpoint/R2 | `nq(0)` once | Event |
| split_collapse/R2 | `nq(16)` then `gq(32)`; three word runs become bounds `[32,63]` | Both events |
| ranges | 32 forward passes | Every min+max+width |
| values | 32 value passes | Every value |
| consumer | Construct an `IntSet` from `IntVarRanges` eight times | Each set's size+range count+min+max |

Each retained batch also adds every final variable's size+min+max outside the
timer. The consumer exercises the actual `IntSet` iterator constructor and its
range storage allocation, not just endpoint access. Every triplet of samples
has an identical full checksum. The runner's SHA-256 is
`a5ebc616022ef151ccae96939d54cfd7839fbacb2dad95e4a5f85ef423287afc`.

All six tells use the unchanged `compact037-iterator-bench.cpp`, SHA-256
`5fbf82cf3846cf403a2ad41d5c42143fa7a03a49174eb880212c6cbd87e7f4f1`.
A byte-identical copy is retained as `compact044-tells-source.cpp`.
Each batch prepares eight stable Spaces of 4096 R16 variables outside the
timer; each variable receives one tell. Narrow/intersect inputs are the sorted
singletons `{4k+1}`; minus inputs are `{4k}`. Range input represents these as
singleton pairs; value input uses `Iter::Values::Array`. Both dependency flags
are measured separately with the same immutable external arrays. Every result
is `{4k+1}` (16 singleton runs). The checksum sums events inside the timed
loop and all final sizes/minima/maxima after it; it must match on all sides.
Dependent alias visibility is covered by the separate differential, not
inferred from these immutable-input timings.

The supplement uses the same I/W ratios, CV order and qualification markers
as the legacy table. All tell rows use R16; `dep0` and `dep1` are separate
false/true dependency settings. Every `I` entry and superseded short or
unstable session is diagnostic only and excluded from disposition. The initial
15-pair hole session had CVs 7.62/5.88/6.38%; initial word split/collapse had
6.61/8.01/8.37%. Their replacement sessions double the useful batch count
symmetrically, rerun warm-ups, and restart alternating pairs in
`compact044-coverage-requalified.tsv`. Only the final session for each
operation enters the table; sessions with different work counts are never
pooled or selected by favorable ratio.

| operation | current I/W | XOR I/W | pairs | CV % C/P/X | min ms | status |
| --- | --- | --- | ---: | --- | ---: | --- |
| interior/R2 | 0.559 / 0.542 | 0.944 / 0.865 | 9 | 0.18/0.87/0.27 | 609 | Q |
| hole/R2 | 1.096 / 1.043 | 0.992 / 0.961 | 9 | 0.06/0.26/0.15 | 1402 | Q |
| endpoint/R2 | 1.168 / 1.091 | 1.293 / 1.165 | 9 | 0.75/0.16/0.11 | 700 | Q |
| split_collapse/R2 | 0.805 / 0.756 | 1.160 / 1.075 | 9 | 0.09/0.09/0.12 | 1403 | Q |
| ranges/R2 | 3.609 / 4.015 | 2.776 / 5.020 | 9 | 0.14/0.13/0.16 | 700 | Q |
| values/R2 | 0.870 / 1.001 | 1.094 / 1.000 | 9 | 0.16/0.10/0.70 | 701 | I |
| consumer/R2 | 1.043 / 1.045 | 1.043 / 1.063 | 9 | 0.45/0.33/0.56 | 684 | Q |
| values/R16 | 1.847 / 3.863 | 1.931 / 3.765 | 9 | 0.16/0.15/0.33 | 699 | Q |
| consumer/R16 | 1.218 / 1.619 | 1.192 / 1.549 | 9 | 0.48/0.44/0.39 | 687 | Q |
| ranges/R512 | 8.512 / 7.437 | 1.665 / 0.518 | 9 | 0.17/0.33/1.06 | 701 | Q |
| consumer/R512 | 1.354 / 1.323 | 1.275 / 1.014 | 15 | 9.17/9.41/10.75 | 574 | I |
| narrow_r/dep0/R16 | 1.493 / 1.703 | 1.539 / 1.484 | 9 | 0.26/0.84/0.18 | 691 | Q |
| narrow_r/dep1/R16 | 0.530 / 0.483 | 1.443 / 0.657 | 9 | 0.20/0.20/0.49 | 696 | Q |
| inter_r/dep0/R16 | 0.409 / 0.495 | 0.300 / 0.349 | 9 | 0.18/0.38/0.21 | 684 | Q |
| inter_r/dep1/R16 | 0.172 / 0.179 | 0.300 / 0.349 | 15 | 7.30/5.07/0.55 | 697 | I |
| minus_r/dep0/R16 | 0.259 / 0.247 | 0.595 / 0.553 | 9 | 0.44/0.44/1.24 | 697 | Q |
| minus_r/dep1/R16 | 0.180 / 0.206 | 0.314 / 0.366 | 9 | 0.53/1.06/0.69 | 701 | Q |
| narrow_v/dep0/R16 | 0.666 / 0.709 | 0.812 / 0.665 | 9 | 0.19/0.76/0.74 | 704 | Q |
| narrow_v/dep1/R16 | 0.323 / 0.270 | 0.941 / 0.560 | 9 | 0.29/0.54/0.54 | 696 | Q |
| inter_v/dep0/R16 | 0.655 / 0.711 | 0.534 / 0.531 | 9 | 0.10/0.59/0.39 | 701 | Q |
| inter_v/dep1/R16 | 0.314 / 0.239 | 0.534 / 0.532 | 9 | 0.22/0.22/0.21 | 700 | Q |
| minus_v/dep0/R16 | 0.451 / 0.371 | 1.127 / 0.835 | 9 | 0.26/0.17/0.36 | 689 | Q |
| minus_v/dep1/R16 | 0.321 / 0.256 | 0.522 / 0.513 | 9 | 0.22/0.33/0.37 | 694 | Q |

Both replacement scalar sessions qualified at the first doubling: hole uses
287,664 batches, word split/collapse 125,938, with nine alternating pairs each.
The earlier unstable 15-pair sessions remain excluded. Other `I` rows are not
used to decide rejection and have no claimed directional result.

## Build and source identity

The current compact control was built at
`6e3624eafef05467aa03428bdbfe5aab03b13355`. Admitted task HEAD is
`80133341c05dcd321e99038d8614e25a676f4be0`; their entire difference is `.zdev`
documentation/tasks, so production, examples, tests and build sources are
byte-identical. The candidate is reconstructible from that same source base
plus `/private/tmp/compact044-candidate.patch`, SHA-256
`73ed39c8fc53405ae875961cc4b957bc895419ad77052b37e9b535b73a32d3e8`.
An independent tracked-file comparison of candidate `gecode/`, `examples/`,
`test/`, `cmake/` and `CMakeLists.txt` finds exactly the three domain files
changed. Their SHA-256 values, in `var-imp.hpp`, `var-imp/int.hpp`,
`var-imp/int.cpp` order, are
`698dd9322eda16d582ed070d4da57e94fb280188808d19f77f7e83ec1e9c1805`,
`5314c5871a0e5eb23141962ad3eda62a1b190329152c46c3b0182d8a4cb01573`,
`e880f6bd4d4cf7fa6afd9aa3e5629f9798ed4f5b68f364b02fb97ac72d8c167b`.
The XOR source base is `802ef9eb3f9047dab50c9960079e0ceb69ded227`.

Host: `egwene.local`, MacBookPro18,4, Apple M1 Max, 10 cores (8 performance,
2 efficiency), 64 GB. OS: macOS 26.6.2 (25G83), Darwin 25.6.0, arm64.
Compiler: Apple clang 21.0.0 (`clang-2100.3.34.2`), target
`arm64-apple-darwin25.6.0`, CommandLineTools installation.

The three frozen library builds are candidate `compact044-inline-build`,
current `compact040-current-build`, XOR `compact039-xor-build`, all under
`/private/tmp`. Their corresponding source directories are
`/private/tmp/compact044-inline-src`, the admitted checkout, and
`/private/tmp/compact039-xor-src`. The retained `CMakeCache.txt` and
`build.ninja` record the exact effective settings and compiler commands.
The following explicit commands reconstruct those settings (the original
interactive shell spelling was not retained):

```sh
cmake -S "$source" -B "$build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DGECODE_ENABLE_GIST=OFF \
  -DCMAKE_CXX_COMPILER=/Library/Developer/CommandLineTools/usr/bin/c++ \
  -DCMAKE_OSX_SYSROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX27.0.sdk \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=26.6
cmake --build "$build" --parallel 4
```

Shared libraries use `-O3 -DNDEBUG -std=gnu++17`, the specified SDK,
`-mmacosx-version-min=26.6 -fPIC -fvisibility=hidden`, module-specific
`GECODE_BUILD_*`, `GECODE_NO_AUTOLINK` and export definitions. No LTO,
sanitizer or fault instrumentation is present in performance builds. The
sanitizer and fault builds are separate Debug directories, with their own
retained caches. New coverage and tell runners were compiled identically
for each source/build pair with these exact commands:

```sh
clang++ -std=c++17 -O3 -DNDEBUG -I"$build" -I"$source" \
  /private/tmp/compact044-coverage.cpp -L"$build" -Wl,-rpath,"$build" \
  -lgecodeint -lgecodekernel -lgecodesupport \
  -o /private/tmp/compact044-coverage-"$side"
clang++ -std=c++17 -O3 -DNDEBUG -I"$build" -I"$source" \
  /private/tmp/compact037-iterator-bench.cpp -L"$build" -Wl,-rpath,"$build" \
  -lgecodeint -lgecodekernel -lgecodesupport \
  -o /private/tmp/compact044-tells-"$side"
python3 /private/tmp/compact044-cover-run.py
```

These standalone runners use the compiler's default deployment target 26.0;
the linker warns that the frozen libraries target 26.6. The host is 26.6.2,
and all three runner sides use the same flags. `DYLD_LIBRARY_PATH` is set to
the corresponding frozen build for every process. Existing fixed and direct
split runners use the same `-std=c++17 -O3 -DNDEBUG` source/include/link layout
(fixed also links `-lgecodeminimodel`). Their binary hashes below identify the
actual retained executables; reconstructing a command is not a claim of a
byte-identical rebuild.

`compact044-run-fixed*.sh`, `compact044-run-models*.sh`,
`compact044-run-a15.py`, and `compact044-cover-run.py` preserve exact process
arguments, batch counts, warm-ups and alternating order. Model raw
`driver_ms` is per iteration, so measured batch duration is
`iterations*driver_ms`; process instructions are divided by iterations for
per-search comparison. A15's node-limited driver emits no `runtime` field;
its old model TSV row has shifted trailing fields and supplies instructions
only. Its content/search check comes from `model-semantics.tsv`, and the
separate `a15.tsv` supplies external wall time. That 1.051 wall ratio is
diagnostic near the boundary and is excluded from rejection; the qualified
black-hole 1/1 and 8/2 losses independently suffice.

The `variant` column selects the candidate/current/XOR source and library
directory above. This maps every measured row to its runner and library set:

| Raw evidence (`/private/tmp/compact044-` prefix) | Executable for each side |
| --- | --- |
| fixed.tsv, fixed-supplement.tsv, fixed-stability.tsv | `fixed-{candidate,current,xor}` |
| direct-split.tsv | `direct-split-{candidate,current,xor}` |
| coverage.tsv, rows with exe=coverage | `coverage-{candidate,current,xor}` |
| coverage.tsv, rows with exe=tells | `tells-{candidate,current,xor}` |
| coverage-requalified.tsv | `coverage-{candidate,current,xor}` |
| model.tsv, model-supplement.tsv | corresponding build's `bin/alpha`, `bin/black-hole` or `bin/all-interval` selected by case |
| a15.tsv | corresponding build's `bin/black-hole` |

`fixed-final.tsv` and old summary files are derivative diagnostics. The raw
selection rules above supersede them. Content files and both model semantic
TSVs preserve independent content/search checks.

## Frozen manifest

`/private/tmp/compact044-identity.sha256` contains these 91 SHA-256 entries;
its SHA-256 is
`93d65f835cfcf11acffaced19620278f5625254fa71da75c4f020d8e88485d9d`.
All entries were checked after measurements completed. The full list is kept
here so the individual current/XOR libraries, model executables, fixed runners
and their TSV identities survive removal of disposable files after verification.

```text
c6f0255170295e2ea1e29dc0ba4d741f52613fa77e2e03559acc2ffd5fb4793c  /private/tmp/compact037-fixed-bench.cpp
5fbf82cf3846cf403a2ad41d5c42143fa7a03a49174eb880212c6cbd87e7f4f1  /private/tmp/compact037-iterator-bench.cpp
ab294bf4d075e85b572e8d342684eb6b8fe62de8834b5376d93b0416b55d6b22  /private/tmp/compact039-xor-build/CMakeCache.txt
3d8a4ba05ef893ddf9830b7c7ae4f99772b0f449eb557ac02f401fb0e3f4e34d  /private/tmp/compact039-xor-build/bin/all-interval
ac4ca19f84fcbee9f3df77df9cd60c46ab893eb43bf0f27b09693f2329401e06  /private/tmp/compact039-xor-build/bin/alpha
824ffe9b4aa40e1f68e315c392f0b3f2c55606995bbab70dd98f738fa35db51d  /private/tmp/compact039-xor-build/bin/black-hole
8d305c96eda172f1e121db2143bf62cf22e9a9a0c882b47d5a2c9e45695c62c5  /private/tmp/compact039-xor-build/build.ninja
88acb60e4b263cc0af6007f439bafa6bd1c292bdaaf1a791eb20a2ff786c224e  /private/tmp/compact039-xor-build/libgecodedriver.6.4.0.dylib
ba0a5ad61a448a06fc51c857d37a8bca11fd247dc4313e0f3019c1143cd22b18  /private/tmp/compact039-xor-build/libgecodeflatzinc.6.4.0.dylib
a353e57098f8975445d5f0f00ea9421680ebcd7acc4241ff8fafc717950ee9d7  /private/tmp/compact039-xor-build/libgecodefloat.6.4.0.dylib
b2b9e099769035e7cf8698323716afc11596f5153256b43b8f2c5eb025a4e4da  /private/tmp/compact039-xor-build/libgecodeint.6.4.0.dylib
98dcee8ae5c93cc269c572adbdf9b9af5342dd05a6bb2380587b07049e1601ab  /private/tmp/compact039-xor-build/libgecodekernel.6.4.0.dylib
ed2357cb0ac422913efcb83cc6684a5b513ff638358b06cb0c18fed2dd4ae360  /private/tmp/compact039-xor-build/libgecodeminimodel.6.4.0.dylib
97feca9cd9fa4222cb12173d6c4dd047c2b5c3c3c0cdff77bd7bc06f726441cc  /private/tmp/compact039-xor-build/libgecodesearch.6.4.0.dylib
b54f26134f7e2b6cac6cc89c0248048f5694115c968a869b9c765260cb08e30b  /private/tmp/compact039-xor-build/libgecodeset.6.4.0.dylib
6cfefbf1ceb061ee0eb42917e8e5eb3203019e133dbfb50a78ee2d4cdefcc2a9  /private/tmp/compact039-xor-build/libgecodesupport.6.4.0.dylib
e1076b00d9f864c62f362ba61fc5b3c75c1cde5c0189e35a599003c5f4d9b11d  /private/tmp/compact040-current-build/CMakeCache.txt
224464c4a416306edb4eb47174216d79b38c0be2d6da7c4e3dfab635ec87cd99  /private/tmp/compact040-current-build/bin/all-interval
4dfcc0c0c8ca7dfed4d10ced7cf4d91639f8d1169eaed75284839b63760b0b9f  /private/tmp/compact040-current-build/bin/alpha
380863b98e89bbeb5d618d2a7d29b5862e4d8aa7b72d2209071e209e9aa142c7  /private/tmp/compact040-current-build/bin/black-hole
6bb3c5413b063c9c06f26a2a9af5aa74f3fbe06f835ea28926568955dc25d00c  /private/tmp/compact040-current-build/build.ninja
8143d4d63dbd08d6c5ff5e43c1cf832f61de732a9b8ebe5a9ea436ac6c1fb5b6  /private/tmp/compact040-current-build/libgecodedriver.6.4.0.dylib
f576a42a1da11cd1941bebc930ef5347536e11689721c208c3a76c22f98b5641  /private/tmp/compact040-current-build/libgecodefloat.6.4.0.dylib
9a1b447f61029acb8fa03a4b9358deeee5c0f727f2df0563e1924281b316a0be  /private/tmp/compact040-current-build/libgecodeint.6.4.0.dylib
c3794ad6731634e349319f31890a2c964def381c9d803b74a2d21770d8231495  /private/tmp/compact040-current-build/libgecodekernel.6.4.0.dylib
a902414c40d8056a20bc1c04ac643ff89a4d84b73d3a5826557463a56e23267b  /private/tmp/compact040-current-build/libgecodeminimodel.6.4.0.dylib
c24777198fb080dd64a255201bc322c26abdf312ec69a6cd2ff2ac264aa41154  /private/tmp/compact040-current-build/libgecodesearch.6.4.0.dylib
f326b5a983e29ad2c91fe2c2587b3a9201aeb32977b0b9221d268e38a00a68af  /private/tmp/compact040-current-build/libgecodeset.6.4.0.dylib
6cfefbf1ceb061ee0eb42917e8e5eb3203019e133dbfb50a78ee2d4cdefcc2a9  /private/tmp/compact040-current-build/libgecodesupport.6.4.0.dylib
5a332e3c50f70b798586cf10f2cc513fff15957a47c64afe4b2c2ae7c108957c  /private/tmp/compact044-a15.tsv
73ed39c8fc53405ae875961cc4b957bc895419ad77052b37e9b535b73a32d3e8  /private/tmp/compact044-candidate.patch
d959cbd9f4750a5b5dc5427bea75e0d369ff09844e5856d36bb855d09a003fe2  /private/tmp/compact044-cover-requalify.py
2aff3bd32e10984ab69b54ffe4467bbd3ca98d512f517646b4363aac3a72ffcc  /private/tmp/compact044-cover-run.py
6db71b3e386be4f888d5d070ab74e51bf78a1b50ec94c8016749431ecdb40329  /private/tmp/compact044-coverage-candidate
b82d7459b07d47c0064df9cc8c52c6d5cbbbb22401f67c9f7c4da110e5edc5ce  /private/tmp/compact044-coverage-current
ed44ce6cb31d0f5695d9d5d6a8aa094257478ed3e19a17223bf6601f169393a4  /private/tmp/compact044-coverage-requalified.tsv
53e8a8c24415028c502b1effefe4882cef6a8d411688aede978113807b32bb64  /private/tmp/compact044-coverage-xor
a5ebc616022ef151ccae96939d54cfd7839fbacb2dad95e4a5f85ef423287afc  /private/tmp/compact044-coverage.cpp
e8619a0f6c03537e96839165f895118cf352c0c5e67722bff4a14d725b09de0e  /private/tmp/compact044-coverage.tsv
2c7c2df9414d7ec8c3da99310ed1e4818a7d169055a2b9588a169222b2ae620b  /private/tmp/compact044-direct-split-candidate
bfb4668700545a0b03659a5770bd07421e8be9044a53ecb7dffd667b7dbb72b2  /private/tmp/compact044-direct-split-current
119d16f55299623dc8d4e69f6dade686abe40815284d50e4c6d120760baf1da5  /private/tmp/compact044-direct-split-xor
559a3c4c3fd9c6fab200617f67983e13dd1d8082410e7fb4f0a1d3fd573fc164  /private/tmp/compact044-direct-split.cpp
162d6fb568bf6e63e4d1d4c99bb82ed33a128c08df3208e4b8034fa4c2d10de3  /private/tmp/compact044-direct-split.tsv
349f99da6076c95251c29f35dbd755e857fc7f1b895b1c14cdb944b5ab1ac237  /private/tmp/compact044-fixed-candidate
5e1a5e4af4cb7a57571a39ecec52bc70a15d5ed852905a719838d2d07302b963  /private/tmp/compact044-fixed-current
0d3068f4020adcad57e84e9205d079ced619397fc934dbadc8ce15b3a2c44bb0  /private/tmp/compact044-fixed-final-summary.txt
eec1669ca1b39f720b9c1ad3897059dcc438e5ae539661c4064aff65df080c91  /private/tmp/compact044-fixed-final.tsv
c6f0255170295e2ea1e29dc0ba4d741f52613fa77e2e03559acc2ffd5fb4793c  /private/tmp/compact044-fixed-source.cpp
44a39ee3743fbfd91d4459fca6819ce85f68cfe6e175e03b0dc2e21a5dacd3cb  /private/tmp/compact044-fixed-stability-summary.txt
32b423f467fb9d0bda8780d7297a1b89872f6368b16920dcea89d203d3a84a22  /private/tmp/compact044-fixed-stability.tsv
a22ffa481ee4299a932cb14b076471c2dfe5aaf704f491bc3ef2e59197bc2df4  /private/tmp/compact044-fixed-summary.txt
7985bbd097091f355c86aac1004286cd2f38e878337aae666574a794aa673135  /private/tmp/compact044-fixed-supplement-summary.txt
0538d0cbef6ab5784a582c24163e3788d09d90097968b6df613046e9d5de626d  /private/tmp/compact044-fixed-supplement.tsv
ffd971231da9881e710f308983ea6bd3308f14a2fa7d2bb083255ae70b37de33  /private/tmp/compact044-fixed-xor
dc2d7c5a7eb7db93271534ca415ab1d8ee7a609f2396e942caef78ef177810d6  /private/tmp/compact044-fixed.tsv
89d103967ac78b84f211a32d05138d073d4afefec0f6d2d22ae48e53223935db  /private/tmp/compact044-identity.py
bd8082d9021099ec05778dfd56329fd9d61a9f6dacb842e7cda4b188da8cef87  /private/tmp/compact044-inline-build/CMakeCache.txt
e1b52b771ec3a60dff68a745531ae1418028035fcdca316698054b43f39e1b96  /private/tmp/compact044-inline-build/bin/all-interval
800f226e9a9a926efdd55a0e0c81144e9674883e8db6b7021ca8f99b117da20a  /private/tmp/compact044-inline-build/bin/alpha
bf35f43f79fe7393153ff427086b15dd22ba1780cf983407fe1ea5472fb32104  /private/tmp/compact044-inline-build/bin/black-hole
922d40cc895e0d7550598e1bff17f854b881c8e93fcad039b53368fe7c7da613  /private/tmp/compact044-inline-build/build.ninja
b5fb1093154412866ad86d41e034ce5eec72096bd5bdce3f90cf4892c89bb3ce  /private/tmp/compact044-inline-build/libgecodedriver.6.4.0.dylib
09d6b9fce6d456b7cf8660b01a5e4d36888f316e5fa6ec67f2d2cce9dfc3ca7c  /private/tmp/compact044-inline-build/libgecodeflatzinc.6.4.0.dylib
c3438279fd86bb79926e414b4cea845df0e1a00604b0d9dc0f0ac43f4fc8524d  /private/tmp/compact044-inline-build/libgecodefloat.6.4.0.dylib
0aafab264e70f378190739e85df50c4878a1b025cc0ac6f541e1e96616795f4a  /private/tmp/compact044-inline-build/libgecodeint.6.4.0.dylib
7589fbe3378ce2a7af84ca4212c2b8a7f761e1def16939c9afab7c885b87da75  /private/tmp/compact044-inline-build/libgecodekernel.6.4.0.dylib
e07704fd0c73d85b0b73e913c50efe93bc243b7fb56748cafd80b95060f8141c  /private/tmp/compact044-inline-build/libgecodeminimodel.6.4.0.dylib
a40ed9d41a80454888de7c124f2dd3dc3dbe926343143f12fb0e6372acd435a6  /private/tmp/compact044-inline-build/libgecodesearch.6.4.0.dylib
9ea18f2d487cddf9ff51d5520e2ea92523b11ebe90ac02fea9ff9bfc75f35bb3  /private/tmp/compact044-inline-build/libgecodeset.6.4.0.dylib
6cfefbf1ceb061ee0eb42917e8e5eb3203019e133dbfb50a78ee2d4cdefcc2a9  /private/tmp/compact044-inline-build/libgecodesupport.6.4.0.dylib
e880f6bd4d4cf7fa6afd9aa3e5629f9798ed4f5b68f364b02fb97ac72d8c167b  /private/tmp/compact044-inline-src/gecode/int/var-imp/int.cpp
5314c5871a0e5eb23141962ad3eda62a1b190329152c46c3b0182d8a4cb01573  /private/tmp/compact044-inline-src/gecode/int/var-imp/int.hpp
698dd9322eda16d582ed070d4da57e94fb280188808d19f77f7e83ec1e9c1805  /private/tmp/compact044-inline-src/gecode/int/var-imp.hpp
0d41d83a9d5929670b26d7e16024a03f84b43066665a43e4b229874bc1b13b9d  /private/tmp/compact044-iterator-candidate
e04a69874222dcb3a0bd64eabf50ec75e2be0d16604c86db963132c8544eafd0  /private/tmp/compact044-layout.cpp
f36bc2e59b5d2b325276cbecf671899acd50f31fe24012692eb0bf66a8b13bf9  /private/tmp/compact044-model-semantics.tsv
323175c9ace401642e5e6ad768083011bf34add0f337a5bc8c2c5df2481bcbf4  /private/tmp/compact044-model-supplement-semantics.tsv
7c7a78855d82a0b8f01b51f2932ec785cb090b2834e9c79177abf1ec883ee245  /private/tmp/compact044-model-supplement.tsv
f8878dc5eadc28c82ebef57624092663a23ec96eb94c132ef1eb779ee02d65a1  /private/tmp/compact044-model.tsv
ffb01d0ae40dd07322f92cbc4acc0886fae4d417f3e3760d0d9350e6dbac0354  /private/tmp/compact044-run-a15.py
85a5fd29c408392e34442de0a2de8f9e34b300b3046f80c9f16073dc2289858c  /private/tmp/compact044-run-fixed-stability.sh
1c4efae110b04b41c993333ef0185a3640152f788828e3ec3ca5a898314deae6  /private/tmp/compact044-run-fixed-supplement.sh
d4d08858881f8b2240e7212e39c88fa8302cb80be3103f4d6ee8333e9249051a  /private/tmp/compact044-run-fixed.sh
41f1208875a76a8d1f6c4460e4ca056dba40aed1444e19f97c0ea9c2aa81f411  /private/tmp/compact044-run-models-supplement.sh
d06c3e4ba77db3d5e41a8ac12e3cdcdf5432c1f7cac9a8da4559a3d0b53d690a  /private/tmp/compact044-run-models.sh
d65c563b64c01546213a56b4c56897d9ac177a1200c35b328f851b8954921f5c  /private/tmp/compact044-table.py
9aeb24e3aaaf1168049c5d54f5a61a7bb63ccf24ef6171259cab33059f8cfac1  /private/tmp/compact044-tells-candidate
c7d0309dd296180f1f71404ab055935ee74ae31daec29e971330490dfaf0def0  /private/tmp/compact044-tells-current
5fbf82cf3846cf403a2ad41d5c42143fa7a03a49174eb880212c6cbd87e7f4f1  /private/tmp/compact044-tells-source.cpp
c4339cf6077adbd8f21f8cbfb60e9956177096fc9e0e800a85c3776e8b75b6fb  /private/tmp/compact044-tells-xor
```

## Disposition

Retain current compact pairs. The true interior-bit deletion qualifies in
isolation (0.559 instructions and 0.542 wall versus current), and several bulk
tells improve. The candidate still misses the required 10% targeted instruction
saving for construction, substantially regresses unchanged pair operations,
and exceeds the 5% targeted-model loss limit in reified black-hole 1/1 and 8/2. Allocation
removal alone does not qualify it. Do not admit the inline tag, arbitrary-base
variant, cursor change, or production code. Remaining XOR debt stays visible
for final comparison; compact-046 owns the 303-row campaign.
