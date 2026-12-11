# Allocated aligned bitset result

Investigation, 2026-09-14. Reject the conventional allocated W1--W4
candidate. Production source and maintained tests remain unchanged. Disposable
source, builds, runners and raw results remain under `/private/tmp/compact043-*`.

## Design and algorithms

`IntVarImp` remains 64 bytes. Null storage denotes inline bounds. Range count
zero denotes an independently Space-owned `uint64_t*`, aligned base and exact
W=1..4 capacity; other sparse domains retain pairs. The base is mathematical
`floor(min/64)*64`, computed in 64-bit arithmetic, and W comes from both
outward-aligned endpoints. Construction masks ranges into words without value
expansion and retains interior zeros.

Membership indexes one word. Scalar lq/gq mask edge words; interior nq tests
and clears one indexed bit and decrements size without allocation, movement,
popcount, endpoint scan or normalization scan. A present interior value takes
one indexed word store and one cached-size decrement, then sends
`ME_INT_DOM` with `IntDelta(m,m)`; endpoint removal uses the separate commit
path. The six range/value tell families use the existing
monotone streaming machinery; bitmap intersection/subtraction use four local
words and consume dependent input before publication. Empty, no-op, value,
bounds/domain events, exact scalar deltas and `narrow_v` intersection semantics
match current compact. Median/regret and both iterator directions operate on
ordered words; runs join across boundaries.

The allocation base/capacity stay fixed during pruning, including zero end
words. Collapse frees only after the result is known. Pair conversion occurs
before publication when aligned W<=4. Clones allocate the first-to-last live
word interval, including interior zeros, and adjust base by whole words.
Requested payload/disposal capacity is exactly 8/16/24/32 bytes; Space's 8-byte
quantum does not round these further. W4 equals the minimum two-node XOR
payload. Pair payload is `8*R`.

A fresh instrumented W4 probe used nonzero first and last words with two zero
interior words. Construction requested 32 bytes, cloning requested another 32
bytes at the clone path, and collapse freed exactly 32 bytes; thus the clone
copied the full four-word first-to-last live interval, not only nonzero words.
The source and clone each acquired a 2,048-byte Space chunk: live/max chunk
capacity reached 4,096 bytes, and deletion recorded 4,096 bytes summed across
the two Spaces with a 2,048-byte per-Space maximum. A separate allocator
exercise raised max live capacity to 10,240 bytes and recorded two slack
pushes, one slack consumption, two free-list allocations (one refill and one
hit), then released 10,240 bytes summed across Spaces with an 8,192-byte
per-Space maximum. These are allocator-capacity counters, separate from bitmap
requested/live bytes. The same process separately reported peak RSS 1,867,776
bytes and physical footprint 1,147,216 bytes; neither is used as a payload
estimate.

Cursor layout is `IntVarImpFwd` 16, `IntVarImpBwd` 16, `IntVarRanges` 16 and
`IntVarValues` 24 bytes (all align 8). The 24-byte value cursor is existing
layout, not a proposed public expansion. There is no query-time conversion.

## Correctness, consumers and failure

The compact-037 differential produced 545 lines / 242,443 bytes and is byte
identical to current compact (SHA-256 `83b32978f89a2af4bd693a15116b24de3fdff8bcc339b8d31c80f9e4bcc55936`).
It covers negative/limit values, 63/64/65 boundaries, zero/full/cross-word
runs, aliases, all scalar/iterator tells with both dependency settings, deltas,
ordering, transitions and clone independence. Basic/Dom pass 17 cases. A
broader run recorded 640 consecutive Rel/Element/Linear passes before its
overbroad remainder was stopped; focused Linear Eq/Nq and Set::Int
Min/Rel/Weights controls also pass.

A Debug ASan+UBSan build passes the differential and Basic, Dom, Linear and
Set::Int controls (`detect_leaks=0`, `halt_on_error=1`). The bitmap-aware fault
build passes `Fault::IntVar::PairBuffer` plus eight selected Clone suites. It
checks failed construction; failed independent clone with intact source;
allocation-free interior nq leaving the failpoint armed; allocate-before-
publish replacement recovery; and the existing terminal contract after a
mutating pair tell begins.

Independent review found and repaired a first-draft fixed-base bug (bits changed
without authoritative bounds), then reran differential/sanitizers. It also
confirmed clone copying includes zero words and added the missing clone
failpoint.

The final interior-nq correction was rechecked with the unchanged 545-line
differential in Release and Debug ASan+UBSan; both retained the digest above.
The fresh Release run passed 41 Basic/Dom/Branch/Set::Int cases, sanitizer
controls passed 34 Basic/Dom/Set::Int cases, and all nine selected fault suites
passed. Retained outputs are `compact043-final-focused.txt`,
`compact043-final-san-tests.txt`, and `compact043-final-fault.txt` under
`/private/tmp`, respectively hashing
`2bb9011855f753cf618c146070a2247d8485cfc2ee192821cc9a51b589e80ff7`,
`97f2be6d28a152c4621416d0225a59f1cfc45f285e6082dc82196b2eb20cbd5a`, and
`c0007181e882d6e3f6551dd6121eea0b535fcb6477d6bdf344621e34f40c67d9`.
The exact Linear controls `Int::Linear::Int::Var::Eq::Bnd::11::1` and
`Int::Linear::Int::Var::Nq::Bnd::14::4` also passed in both final builds
(`compact043-final-allocated-build-linear.txt` and
`compact043-final-allocated-san-build-linear.txt`).

## Identities and reproducibility

Base/current HEAD is `ee42e0aa48c10f5d41410587e2455e9f697f8db9`;
pinned XOR is `802ef9eb3f9047dab50c9960079e0ceb69ded227`.
Candidate hashes: `380347dcda1c25428c5ae055083fe820151b763beea18b488fafa7e96d3fe075`
(`var-imp.hpp`), `04b07599966674deb0766a936e927e3c6c791df4166b925aad40999653954f74`
(`int.hpp`), `bdb035c4d5d91477e7bec1254e7ca05085cea5ac345673cd16d11efce91a2dfa`
(`int.cpp`), `12a0d8a6a2681eebdd419e12096a24053c8bdc30e95fa3a99605d81ba7bdeee9`
(fault probe), `b6390eb68bc7dd4a7eac9c7e3201992e510d52f42cfb260def5ba14d9a6843b0`
(`libgecodeint`), `bf1bb98e3c05b9368718d6e87a5bb56aef89ae09cfaacc86a68f53bac89f9677`
(alpha), `9a7d2158d5976046d201f128af65b6689b8d5ac3a818f6d35ace7925585c0f72`
(black-hole), and `3d4411ea2a81340805a3167b8526d8a6fa54d08c661fb3d2d89fe5dc3f887a67`
(all-interval).
Fixed runner source is
`c6f0255170295e2ea1e29dc0ba4d741f52613fa77e2e03559acc2ffd5fb4793c`;
candidate/current/XOR executables are
`813231376948a29bec5dc7e111014c31b351c99709182bc83a1e369e2b41745a`,
`5e1a5e4af4cb7a57571a39ecec52bc70a15d5ed852905a719838d2d07302b963`
and `ffd971231da9881e710f308983ea6bd3308f14a2fa7d2bb083255ae70b37de33`.

Release used CMake Release and `clang++ -std=c++17 -O3 -DNDEBUG` runners.
`compact043-run-fixed-final.sh` and `compact043-run-models-final.sh` contain exact
commands, alternating order and library paths (SHA-256
`067b48dc027ba726fe8aca760a40c997cc6004ff88251e620c0f6e003f2fb03d` and
`32daf547c5d60e8d67b377a9c765d37de6042db157874c4aaba2f9ace63d81c1`).
Their raw files are actual tab-separated tables; fixed final hashes
`1214e0df044517272917f9148d5fe159800f5a05cbe7ed4324131f82302a8e0a`.
Model final hashes
`d0e1e63bba55d6d5997d6135e39fb7e2659cae50b9a5266375fac249e0810adc`;
its separate semantics table hashes
`5bd1940dc1fd9f781619bfd06c23390b1fedc223168559b1b1bd4e4122d9d2b7`.
Every final fixed and model row uses 15 alternating pairs. The final model
and A15 tables supersede the v2 measurements after the interior-nq change.
All three variants' retained executables and loaded Gecode libraries are
listed in `/private/tmp/compact043-final-binaries.sha256` (SHA-256
`ab856ce3b990295ab04f2b4ba635112e78e2ca5ca951e3ed5112a38f36128a99`).
All 38 manifest entries checked successfully before and after measurement.
Rebuilding removed stale Alpha/all-interval objects from the prior memory
instrumentation run; the executable hashes above identify the actual final
rerun, rather than relabeling the earlier data.
The 303-row final campaign was correctly not run; compact-046 owns it.

The disposable memory instrumentation sources hash
`fc41d6c77b01396d5d620cba5a2acf0a31ab656f35ee142f30c3277c9f2b4ea2`
(`manager.hpp`),
`d44804cecfc04693e33a7c0b92bc8599cf466fd5aadac49165b4b49f063a86a2`
(`manager.cpp`),
`09769d499515449160539cc065b3c94839355149d243de3421aa81a8bdaa3877`
(`int.hpp`) and
`7583b1bd317c55c5ef400cb7513d7b982e6e971ac3fa96952a075e7af0e182e8`
(`int.cpp`). The focused probe source/executable/output hash
`6ec4fd3a19dfb568418c5eaf526da4956b7e67a2211f18db135a4d2f344c5d65`,
`1eb1aff7fa9d3f29d130f85cab7f6e56e71f4d4d0d0961ebbb19e10145f62695`
and `8617893d53312a75ba25c5d1d7984b3859d4ceabd54203d0f202a102b02dc658`.
The fixed-history raw/summary hashes are
`df6e7d365ffcc55a14965a1d36a387d9c33d28bf336ae78ce8dc54e6785f52c7`
and `d54c7ca09577bde9f13c2dbf9f2128bcaab479074160c0def8d12976bd136b79`.
This separate instrumented memory session predates the final interior-nq
correction and exercises unchanged construction, clone and collapse paths.
Its build directory has since been rebuilt without instrumentation for the
final performance run. The retained instrumented source is
`/private/tmp/compact043-memory-instrumented-src`; rebuild it separately to
repeat the memory probe. The original session commands were:

```sh
cmake --build /private/tmp/compact043-allocated-build -j4
clang++ -std=c++17 -O2 -I/private/tmp/compact043-reconstructed-src /private/tmp/compact043-memory-probe.cpp -L/private/tmp/compact043-allocated-build -lgecodeint -lgecodekernel -lgecodesupport -o /private/tmp/compact043-memory-probe
env DYLD_LIBRARY_PATH=/private/tmp/compact043-allocated-build /private/tmp/compact043-memory-probe
```

## Fixed work

Candidate/current medians, 15 alternating pairs for every cell after the final
interior-nq correction:

| operation | R=1 instructions/wall | R=16 | R=64 |
| --- | ---: | ---: | ---: |
| construct | 1.09 / 1.09 | 5.56 / 3.43 | 5.32 / 2.02 |
| query | 1.10 / 0.77 | 1.13 / 1.48 | 1.03 / 1.02 |
| iterate | 0.70 / 0.75 | 15.77 / 9.25 | 1.04 / 1.01 |
| clone | 1.06 / 1.01 | 1.32 / 0.91 | 1.12 / 1.02 |
| clone-first-update | 1.06 / 1.01 | 1.43 / 0.95 | 1.22 / 1.05 |
| split-collapse | 1.13 / 1.04 | 2.96 / 2.31 | 2.09 / 1.37 |
| front delete | 1.53 / 1.22 | 2.58 / 2.07 | 2.52 / 1.53 |
| wide first drop | 1.02 / 1.01 | 3.40 / 2.47 | 2.70 / 1.58 |

R1 is the bounds-heavy control, R16 the eligible fragmented target, and R64
the wide pair control. Against XOR, R16 construction is 2.20x instructions and
iteration 6.45x. These fixed-operation wall samples are short diagnostic
measurements, not qualified model searches. Candidate/current CV exceeds 3%
for query R64, clone R64, clone-first R16/R64, split-collapse R1/R16,
front-delete R1/R16, and drop-first R1/R16; those wall cells are inconclusive.
Construction and run extraction miss the targeted 10% instruction gate by a
wide margin.

## Targeted models and XOR deficits

The timed runs use one warm-up per side followed by alternating sides. Each
process contains a fixed in-process batch whose recorded iteration count makes
the median process at least 500 ms. Exact solution text (with only runtime
removed) and search tuples are retained separately and agree across all three
implementations.

| model | restoration | cand/current ins | cand/current wall | cand/XOR ins |
| --- | --- | ---: | ---: | ---: |
| Alpha | 1/1 | 1.04 | 0.97 | 1.02 |
| Alpha | 8/2 | 1.04 | 0.99 | 1.03 |
| Alpha | 32/33 | 1.11 | 1.05 | 1.17 |
| black-hole | 1/1 | 3.52 | 2.40 | 3.43 |
| black-hole | 8/2 | 3.73 | 2.53 | 3.66 |
| black-hole | 32/33 | 3.00 | 2.03 | 3.03 |
| A15 black-hole 2 (100-node control) | 32/33 | 2.24 | 1.60 external | 2.24 |
| B1 all-interval | 1/1 | 1.05 | 1.03 | 1.08 |

All seven full-solution model cells have candidate/current/XOR runtime CV
below 1.86%. Every black-hole cell has 15/15 candidate-slower pairs;
the wall ratios are 2.399, 2.530 and 2.028. Alpha 1/1 has 15/15 faster pairs,
8/2 has 14/15 faster pairs, and 32/33 has 15/15 slower pairs at 1.045.
B1 has 14/15 slower pairs at 1.033. These are individual stable sessions,
not pooled ratios. `driver_ms` is per-search time; multiply it by the retained
iteration count to recover batch time. Each model/variant median batch is
at least 500 ms.

A separate uncontended Alpha 32/33 repeat used the same frozen binaries and
15 new alternating pairs. It gave candidate/current wall 1.049 and
instructions 1.109 (candidate/XOR 1.084 and 1.169), with 15/15 slower pairs
and candidate/current/XOR CVs 0.52%/0.40%/0.34%. Both credible sessions remain
below the 5% current-compact boundary; the XOR deficit remains. The repeat
runner `compact043-run-alpha-repeat.sh` hashes
`85de73be969439229af9b0cb9ce7361f753cbae81def1a5d44a13a25f2f176fc`,
raw table `compact043-alpha-repeat.tsv` hashes
`83bc4580c2b4c106f6a57bbfac06c3f93b7e3f817df82e5b1057a661675367aa`,
and semantics table hashes
`f77070ba00b9ed62e453d237d27a3510c709659794973b9c3434eef092f07701`.
All 38 binary/library manifest entries also matched after this repeat.

The explicit A15 deterministic cutoff has identical partial-search validity
(`solutions=0`, `propagations=82422`, `nodes=101`, `failures=45`) and the B1
run has identical full solution content and search tuple. Remaining XOR
deficits are separate: fragmented
construction, decoding/iteration, ordinary trims and reified black-hole all
lose materially; a few clone wall cells win while still losing instructions.

A15 stops after 100 nodes, so the driver suppresses its in-process `runtime:`
field and it is not a full-solution comparison. A separate external capture
therefore timed 30 complete cutoff processes per row under the same 15-pair
alternating candidate/current/XOR order. Every batch lasted at least 716.62 ms;
the median paired candidate/current ratio was 1.604 and candidate/XOR was
1.604, with 15/15 candidate-slower pairs and all three CVs below 2.10%.
The final TSV retains an explicit empty `driver_ms`, the exact
semantic/search identity, and the final process-instruction row. Its runner and
TSV SHA-256 values are
`9ded1c05a68bafdc7028d4dc4a8ea95f76c97c2b6a569a6a5b4aae9345063181`
and `5cd827ba0832b4b786a86a3dca117cae40ea48179f25d0e7b7f8be8f08e081bc`.
The exact command was:

```sh
python3 /private/tmp/compact043-run-a15-final.py
```

## Disposition

Retain current compact pairs. Allocated words are semantically complete and
structurally compact, but do not remove construction, mode-dispatch or
run-decoding cost. Do not admit an R guard, W8, cursor change or production
code from this rejected experiment.
