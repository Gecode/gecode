# Aligned-bitset workload demand

Measurement, 2026-09-14. The admitted production source is
`f79d1c9ebf9a03870872aba63b871e24c182a399`. This is demand evidence for the
inline-word and allocated-word experiments, not a representation decision.
Production and maintained tests were not changed.

## Method and limits

A disposable copy of the admitted tree counted calls at `IntVarImp` metadata
queries, `IntVarImpFwd/Bwd`, construction, and cloning. Each sample recorded
cardinality `N`, inclusive span `S`, run count `R`, and aligned covering word
count

`W = floor(max/64) - floor(min/64) + 1`,

where both floors are mathematical floors. The implementation widened before
subtracting the low six unsigned bits; it did not use truncating signed
division. Buckets below are `1`, `2`, `3-4`, `5-8`, and `>8` for both W and R.
Counters ran only in diagnostic binaries. They add observable calls to inline
code and therefore are not timing or compiler-code-shape evidence. Search and
solution statistics, rather than timings, were checked against the retained
controls.

Alpha and reified black-hole (`-size 2 -propagation reified`) ran at
`c-d/a-d` 1/1, 8/2, and 32/33. Bounds-heavy and wide controls used the retained
compact-028 runner at R=1,2,4,8,16. The hand probe covered `[0,63]`, `[63,126]`,
`[-1,0]`, four long runs, alternating bits, an empty interior word, and runs
crossing word boundaries. Focused `Int::Basic` and `Int::Dom` passed.
All three Alpha solution files were byte-identical (SHA-256
`fc42ecb723025a623c53db2aedbb5eb605d8ab0b2850aa315c082dfeb04f9ee6`), as
were all three black-hole files
(`23a9605eb142cb19f18f3a592319e084a7da025758b8009bab9dafae15d975af`). Search tuples matched the pinned
controls: Alpha nodes/failures 6,617/3,306 and propagations
50,639/61,002/135,206; black-hole 484/232 and
70,065/109,491/322,109.

The instrumentation counts underlying forward/backward range cursors. Public
value iteration is a range-to-values adapter and is included in those cursor
counts; it is not separable from internal range consumers in these totals.
The retained compact-040 fixed-work runner remains the distinct range/value
cost control. No model calls to membership, median, or regret were observed;
their costs are represented by that fixed-work control, not invented demand.

## Creation and clone populations

Initial creation was stable across restoration settings:

| Workload | W/R population |
| --- | --- |
| Alpha | 26 at W1/R1 |
| Reified black-hole | 206 at W1/R1, 51 at W1/R2, 51 at W2/R1 |

Thus every initial domain has `S<=64`, but 51 of 308 black-hole domains
(16.6%) cross an aligned boundary. Arbitrary-base span-64 eligibility is not
aligned one-word eligibility. The hand cases confirm `[63,126]` and `[-1,0]`
both have S<=64 and W=2.

All Alpha clones were W1. Their R distributions were:

| Setting | clones | R1 | R2 | R3-4 | R5-8 | R>8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1/1 | 86,060 | 38.60% | 22.38% | 32.48% | 6.54% | 0 |
| 8/2 | 86,060 | 42.38% | 21.32% | 36.30% | 0 | 0 |
| 32/33 | 86,008 | 77.91% | 7.14% | 14.44% | 0.50% | 0 |

Black-hole clones retained a real W2 population:

| Setting | clones | W1 | W2 | R1 | R2 | R3-4 | R5-8 | R>8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1/1 | 51,867 | 86.86% | 13.14% | 39.01% | 19.66% | 20.34% | 11.36% | 9.63% |
| 8/2 | 51,404 | 86.63% | 13.37% | 38.55% | 19.49% | 20.68% | 11.20% | 10.08% |
| 32/33 | 63,969 | 83.63% | 16.37% | 28.85% | 31.50% | 24.62% | 11.11% | 3.92% |

No model creation, clone, query, or iterator population reached W3-4, W5-8,
or W>8. Those buckets are covered only by the fixed controls: compact-028 R1
uses W2; R2 uses W6; R4/R8/R16 use W>8. The hand matrix supplies W1-W4
boundary shapes without turning them into model-frequency claims.

## Query and iterator demand

Alpha called only `range()` and `assigned()` among the instrumented queries;
all calls were W1. Counts were respectively 63,966/122,581 at 1/1,
87,622/159,320 at 8/2, and 287,517/393,368 at 32/33. It made no observed
`size`, `width`, membership, median, or regret calls through these seams.
Their call-weighted R distributions were:

| Query/setting | R1 | R2 | R3-4 | R5-8 | R>8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| range 1/1; 8/2; 32/33 | 37.02%; 36.55%; 47.24% | 26.48%; 26.50%; 26.77% | 33.17%; 33.04%; 24.77% | 3.33%; 3.85%; 1.22% | 0; 0.07%; 0.01% |
| assigned 1/1; 8/2; 32/33 | 61.54%; 59.68%; 79.33% | 18.72%; 19.46%; 10.18% | 18.65%; 19.86%; 9.93% | 1.10%; 1.00%; 0.56% | 0; 0.01%; <0.01% |

Black-hole call totals and the aligned-one-word share were:

| Setting | size | W1 | range | W1 | assigned | W1 | width | W1 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1/1 | 535,293 | 46.89% | 42,280 | 95.90% | 162,644 | 93.76% | 15,844 | 100% |
| 8/2 | 805,087 | 45.77% | 66,057 | 96.51% | 236,214 | 93.94% | 20,174 | 100% |
| 32/33 | 1,201,434 | 48.54% | 304,898 | 97.27% | 447,169 | 92.55% | 31,864 | 100% |

The corresponding call-weighted R distributions were:

| Query/setting | R1 | R2 | R3-4 | R5-8 | R>8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| size 1/1; 8/2; 32/33 | 12.58%; 12.40%; 15.25% | 7.80%; 7.47%; 8.62% | 59.12%; 60.20%; 57.45% | 9.11%; 8.79%; 7.37% | 11.38%; 11.14%; 11.30% |
| range 1/1; 8/2; 32/33 | 5.24%; 5.06%; 6.69% | 10.86%; 10.49%; 12.71% | 27.06%; 26.09%; 29.00% | 28.41%; 28.21%; 22.06% | 28.44%; 30.15%; 29.54% |
| assigned 1/1; 8/2; 32/33 | 17.12%; 17.40%; 26.32% | 14.46%; 14.01%; 17.50% | 19.44%; 19.46%; 18.89% | 20.62%; 20.33%; 14.87% | 28.36%; 28.81%; 22.42% |
| width 1/1; 8/2; 32/33 | 44.46%; 51.74%; 69.58% | 12.53%; 9.55%; 10.68% | 22.42%; 20.34%; 10.33% | 20.59%; 18.37%; 9.41% | 0; 0; 0 |

The W2 size calls are important: an aligned-only inline word would not serve
slightly more than half of black-hole's measured size demand even though all
these domains have S<=64. Membership, median, and both regrets were zero in
both models. Do not optimize them on a model-frequency claim; keep the
compact-040 fixed query matrix as the representative cost probe.

Black-hole exercised both directions. Per emitted underlying range, accessor
demand was:

| Setting | direction | emitted | min/emitted | max/emitted | width/emitted |
| --- | --- | ---: | ---: | ---: | ---: |
| 1/1 | forward | 352,552 | 2.350 | 2.198 | 0.146 |
| 8/2 | forward | 521,989 | 2.472 | 2.336 | 0.135 |
| 32/33 | forward | 921,252 | 2.829 | 2.576 | 0.116 |
| 1/1 | backward | 836,573 | 1.618 | 0.623 | 0.583 |
| 8/2 | backward | 1,292,726 | 1.616 | 0.618 | 0.586 |
| 32/33 | backward | 1,777,286 | 1.647 | 0.616 | 0.591 |

Iterator-initialization R distributions (the relevant call seam for selecting
and initializing a representation-specific cursor) were:

| Direction/setting | R1 | R2 | R3-4 | R5-8 | R>8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| forward 1/1; 8/2; 32/33 | 14.12%; 13.24%; 16.13% | 12.64%; 11.79%; 14.39% | 18.48%; 18.08%; 16.98% | 20.54%; 20.71%; 14.38% | 34.23%; 36.18%; 38.11% |
| backward 1/1; 8/2; 32/33 | 2.59%; 2.61%; 4.32% | 5.85%; 5.62%; 5.56% | 89.61%; 89.86%; 88.87% | 1.96%; 1.90%; 1.25% | 0; 0; 0 |

Repeated endpoint access is therefore real, not a synthetic-cursor artifact.
Caching a decoded run at iterator entry/increment is the right fixed-work
probe. Alpha did not exercise these cursor seams in the measured run. Forward
iterator initializations were 96.8-97.1% W1 in black-hole, but backward
initializations were only 10.8-13.3% W1: most backward cursors began on the W2
boundary-crossing population.

## Mutation and restoration histories

The following are reused from the address-reuse-safe compact-033 counters; the
six campaigns were not repeated. Changed/no-op/failed tell shares were Alpha
80.33/18.61/1.06%, 78.28/20.95/0.78%, 83.71/16.01/0.28%; black-hole
20.00/79.98/0.03%, 19.92/80.07/0.02%, 28.73/71.26/0.01%. Successful scalar
`nq` internal deletions dominated endpoints: Alpha internal counts were
19,110/33,892/147,154 versus front+tail 6,756/8,664/26,614; black-hole internal
counts were 14,511/22,836/156,642 versus front+tail 7,212/10,567/48,807.

The first important pair threshold, R2->R3, occurred
2,819/5,957/32,423 times in Alpha and 1,486/2,434/12,750 in black-hole. It
allocated 96.6-99.2% of the time in Alpha and 78.2-83.1% in black-hole.
First range-count growth after an exact-live clone occurred
14,548/24,940/52,070 times in Alpha and 6,644/9,420/20,987 in black-hole; it
allocated 99.7-100% and 83.7-91.9% respectively. Generation finalization on
constructor address reuse and process exit prevents stale-address lifetime
matches. Direct returned pair-buffer reuse was zero.
The retained compact-033 hand history separately checked clone, destruction,
constructor address reuse, and finalization counts; this task relies on that
validated lifetime method instead of reintroducing its superseded registry.

Restoration changes the history: at 32/33 Alpha generations with more than
three tells rise to 48,928, while black-hole rises to 37,932. Clone-first
update must remain a separate probe from construction and live mutation.
Compact-040 already supplies clone-first, first split, split-collapse, front
deletion, and range/value iterator families. Its qualified result found the
rejected word candidate's split-collapse 1.0212x current/1.1032x XOR and
16-run front deletion 1.1666x current/1.2638x XOR. These remain deficits a new
candidate must repair; no previous waiver converts them into passes.

## Fixed-work matrix and candidate checks

Use this small matrix before model sessions:

| Shape | Purpose | Required checks |
| --- | --- | --- |
| aligned W1 bounds and alternating R2/R8/R16 | cheap common word path | construct, size/in/median/regret, scalar interior delete, split-collapse, forward/backward range and value cursors |
| `[63,126]`, `[-1,0]` | S<=64 but W2 | alignment, edge masks, inline rejection versus arbitrary-base control |
| four long runs in `[0,223]` | W4 few-run case | pair fallback/admission guard, clone-first update, ordered extraction |
| alternating bits in W1-W4 | dense fragmentation | bulk inter/minus, popcount accounting, threshold entry |
| `[0,63] U [192,255]` | zero interior words | endpoint scan, clone interval including zero word, ordered iteration |
| `[60,68] U [126,130]` | cross-word runs | joined forward/backward ranges and value iteration |

Map results to the existing deficits rather than creating a framework:

- compact-040's 16-run construction (1.6269x current wall) and iteration
  (3.0024x) require direct construction and cached-run probes;
- the current compact/XOR first-split and front-movement debt requires interior
  bounds deletion, split-collapse, drop-first, and clone-first checks;
- reified black-hole at all three settings is mandatory because compact-040
  regressed instructions 1.1371-1.1689x current;
- Alpha 32/33 and black-hole 32/33 retain the compact-015 waived directional
  debt and must be compared to both current compact and pinned XOR
  `802ef9eb3f9047dab50c9960079e0ceb69ded227`;
- bounds-heavy R1 and wide R64/R512 controls protect unchanged paths. The full
  303-row campaign remains final validation, not this investigation.

## Recommendation

Proceed first with the allocated aligned bitset at W<=4, separately from an
inline word. W4 covers the measured hand boundary cases and has the planned
XOR payload bound, while model populations give no evidence for W8. Keep W2 in
the experiment; it is essential for black-hole and is not a reason to set a
two-word global cutoff. Do not investigate W8 yet.

For inline storage, compare aligned W1 with compact-040's arbitrary-base S<=64
only as an explicit eligibility/cost trade-off. Arbitrary-base coverage could
serve the roughly half of black-hole size calls that aligned W1 misses, but its
offset and cursor cost is unmeasured in the cheaper organization. An optional
R admission guard merits one fixed-work comparison for W4 few-run shapes;
models show meaningful R1/R2 populations, but no dynamic density controller is
supported. Rank compression, sparse word indexes, and other ideas remain
unmeasured.

## Identities and reconstruction

Exact SHA-256 identities:

| Artifact | SHA-256 |
| --- | --- |
| production `gecode/int/var-imp.hpp` | `61efbe5dba8906e2bb092470682902781215e1e3d18e951e5d5cef62540314cf` |
| production `gecode/int/var-imp/int.hpp` | `b87b35740c5441f5b39361a9f0f4be77e63cde54cce66adfde312a721fb70af8` |
| production `gecode/int/var-imp/int.cpp` | `20922ef67bcd84c5dccb68c5fea70a6ebd8251967525cde1a1cdb634ec4eeeee` |
| maintained `test/int/basic.cpp` | `f11524f0c6c048dbb3b9f8b683d7f3997b91dfad0d091a76f587fb912f95f520` |
| maintained `test/int/dom.cpp` | `69a25d7d6eaec3fa91f8fdb1200b2598697944039eb2f813fba8bf4542b1f920` |
| instrumented `gecode/int/var-imp.hpp` | `7e563635e7d5a2750b0b7947792fc4d6695b9697e9cb58fe5e317db5a66f8c56` |
| instrumented `gecode/int/var-imp/int.hpp` | `3d2d7637366a94a70661e2507cc22cba573f38c4e813b1179d3d86ae3cb0f890` |
| instrumented `gecode/int/var-imp/int.cpp` | `0f9fade15a5229eb9097d96e1bb628aa6faf0d167d875e697ecb4b6e4ecf135f` |
| instrumented Alpha executable | `4b99620615c5035b0bf8a6b666f5994732a34e8c43476038cc5a01600ee453a5` |
| instrumented black-hole executable | `f5ba39b99b266e83da2fe24604c31e446657962d0f4890d48224ffd50b423b8f` |
| instrumented `gecode-test` | `6ed861e475bbe42aa498ca93421bc15e5be0236bd7c955f6013d07753e7ca2c1` |
| retained compact-028 runner source | `e63c55cba914683d7fb1d4213a31d785976103d73ca052eb84e3affee0bded4e` |
| disposable compact-028 runner executable | `ffc01ac5cf8875de95680704ec19c355dac700e71d418365d6e71fa549c4f0b3` |
| Alpha solution output | `fc42ecb723025a623c53db2aedbb5eb605d8ab0b2850aa315c082dfeb04f9ee6` |
| black-hole solution output | `23a9605eb142cb19f18f3a592319e084a7da025758b8009bab9dafae15d975af` |

The disposable build used CMake with Ninja, `CMAKE_BUILD_TYPE=Release`,
`CMAKE_CXX_FLAGS_RELEASE='-O2 -DNDEBUG'`, shared libraries on, static libraries
off, examples and MPFR on, Gist off, and Qt auto. It ran on macOS 26.6.2
(25G83), arm64, with Apple clang 21.0.0 (`clang-2100.3.34.2`), target
`arm64-apple-darwin25.6.0`.

Reconstruct by archiving admitted HEAD to a temporary tree; add side-effecting
counter calls to the listed query, constructor/clone, and forward/backward
cursor seams; build Release shared Alpha, black-hole, and `gecode-test`; run
the following commands for each `(CD,AD)` in `(1,1)`, `(8,2)`, `(32,33)`:

```sh
DYLD_LIBRARY_PATH=BUILD BUILD/bin/alpha -threads 1 -seed 1 -solutions 1 \
  -interrupt false -c-d CD -a-d AD -time 30000 -mode solution
DYLD_LIBRARY_PATH=BUILD BUILD/bin/black-hole -threads 1 -seed 1 -solutions 1 \
  -interrupt false -c-d CD -a-d AD -time 30000 -mode solution \
  -propagation reified -size 2
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 \
  -stop true -test '^Int::Basic'
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 \
  -stop true -test '^Int::Dom'
```

Keep the
counter patch and raw JSON outside maintained source. Reuse
`compact-033-measurement-report.md` and
`compact-040-word-and-multiword-bitset-design.md` for tell/lifetime and fixed
cost evidence rather than rerunning those campaigns.

### Complete counter specification

The compact-041 population counters are fully reconstructible without a
retained source copy. Add four exported diagnostic functions beside the
`IntVarImp` declarations:

```text
shape(kind,min,max,ranges)   kind 0=create, 1=clone
scalar(kind,min,max,ranges)  0=size, 1=range, 2=assigned, 3=in,
                             4=med, 5=width, 6=regret_min, 7=regret_max
iter(kind,min,max,ranges)    kind 0=forward initialization, 1=backward
access(kind)                 0..3=forward ++/min/max/width,
                             4..7=backward ++/min/max/width
```

Call `shape(0,...)` once at the end of both public constructors, after pair
population and before the invariant assertion. Call `shape(1,...)` at the end
of the clone constructor. Call each scalar counter as the first statement of
the named method. Call `iter` in both the cursor constructor and `init`, after
receiving the owner and before returning; call `access` as the first statement
of each named cursor method. These placements count demand and complete live
populations, not attempted transitions or partially built state.

Each `shape`, `scalar`, and `iter` cell is `uint64_t cell[kind][5][5]`, indexed
by W bucket then R bucket. Bucket mapping is `1->0`, `2->1`, `3..4->2`,
`5..8->3`, larger `->4`. Compute the aligned base for an endpoint `v` as
`int64(v) - int64(uint32(v) & 63)`, then W from the widened base difference;
this gives W2 for both `[63,126]` and `[-1,0]`. `access` is eight `uint64_t`
counters. At process exit print the literal prefix `COMPACT041 ` immediately
followed by one JSON object and a newline:

```text
COMPACT041 {"shape":[[kind,w_bucket,r_bucket,count],...],
 "scalar":[[kind,w_bucket,r_bucket,count],...],
 "iter":[[kind,w_bucket,r_bucket,count],...],
 "access":[eight counts]}
```

Emit nonzero population cells in kind/W/R order. Aggregate calls by summing
the relevant kind over W or R; accessor-per-emitted-range divides min/max/width
by the matching direction's increment count. The counters store no object
address and keep no cross-event identity, so constructor address reuse cannot
misattribute a population or call. Clone/destruction/first-update lifetimes
come only from the retained exact `compact-033-instrumentation.patch`, whose
registry finalizes the old generation before erasing and recreating a reused
address and finalizes remaining generations at exit. Its hand probe is the
required address-reuse check; compact-041 deliberately does not duplicate a
second lifetime registry.
