# compact-037 investigation: 64-value inline bitmap

Status: **reject the bitmap design**.

The prototype is semantically sound after the two corrections described below, preserves the public object and iterator footprints, eliminates pair-buffer allocation for every multi-run domain whose inclusive span is at most 64, and makes clones of those domains much cheaper. It is still the wrong production trade. Fresh paired measurements show a 13.986–17.119% retired-instruction regression in reified black-hole, very large construction and ordered-run-extraction costs, worse external dependent iterator paths, and broad optimized code growth. Production sources and maintained tests remain unchanged.

## Reproducibility envelope

- Snapshot: `a439e6a09228262a4213a6583fbf6365f813478e`.
- Candidate and every auxiliary patch were applied only to detached disposable worktrees below `/private/tmp`.
- Compiler: Apple clang 21.0.0 (clang-2100.3.34.2), target `arm64-apple-darwin25.6.0`.
- Host: arm64, macOS 26.6.2 (25G83).
- CMake 3.27.6, Ninja 1.11.1.
- Release flags: `-O3 -DNDEBUG`; shared libraries.
- Sanitizer flags: `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`; both executable and shared linker flags include `-fsanitize=address,undefined`.
- Timing binaries are fresh, uninstrumented Release builds. Instrumented binaries were used only for counter traces.
- Artifact hashes are listed near the embedded sources. The final candidate patch SHA-256 is `42f5e8d3eb49b3ca6b0f896a644639beb3a94dc299b7c7c9ce1830cd2624027a`; the final fault overlay is `6c45f59eeb7114894719de5ad15429e7919301e4951a41d7f28896d0964b9763`; the counter overlay is `fedf43442b792fb2455b509736be51a8746ade1cf2399b0a6ab0ae61b0bbf6ac`.

## Representation and invariants

The 16 bytes formerly occupied by the external pointer/capacity fields are an anonymous union:

- external mode: `RangePair* _pairs`, `unsigned _capacity`, padding;
- word mode: `uint64_t _bits`, `int _base`, padding.

`dom` remains authoritative for minimum and maximum. `_size` remains the cached cardinality. `_range_count==0` means word, one means bounds, and two or more means external pairs.

Canonicalization is deterministic: one run is bounds; two or more runs with inclusive span at most 64 are a word; a wider result is external. Word `base` is set to the minimum when entering word mode. Ordinary monotone pruning preserves it while the result remains inside `[base,base+63]`. Independent replacement can rebase once when the replacement is eligible, or allocate pairs before publishing a wider replacement. This prevents representation oscillation during ordinary shrinking.

All endpoint/span arithmetic is performed in `int64_t` before narrowing. Offsets are formed only after bounds checks. `int_var_low_mask` special-cases 64. C++ never evaluates `1ULL << 64`. The count-leading/count-trailing helpers assert nonzero operands; all dynamic entry paths either test nonzero or rely on the nonempty-domain invariant. Optimized arm64 uses its defined masked register-shift semantics speculatively before a conditional select for one full-width mask, but emits no immediate shift-by-64 instruction.

The forward and backward iterators remain two words: an `IntVarImp*` plus either external pair position or remaining word bits. Ordered runs use guarded trailing/leading scans. Independent sources keep their existing iterator positions. Dependent sources are consumed before mutation; word intersection and subtraction accumulate a mask and commit only after consuming the input. A narrow result stays local/word while possible and spills through allocate-before-publish storage otherwise.

All public queries and writers were covered: min/max/val/range/assigned/width/size, both membership overloads, median, both regrets, consistency, scalar lq/gq/eq/nq, constructors, clone, commit/adoption, forward/backward/value iteration, and all six range/value narrow/inter/minus families with both dependency settings. `minus_v` retains its one-value scalar route. Scalar word lq/gq/nq pass the same exact advisor delta intervals as the pair/bounds routes.

## ABI and allocation gate

Final AppleClang arm64 probe:

~~~
IntVarImp 64 8
IntVarImpFwd 16 8
IntVarImpBwd 16 8
IntVarRanges 16 8
IntVarValues 24 8
~~~

These match current. The disposable failpoint and counter traces prove bounds and word construction/clone/mutation do not allocate auxiliary pair storage. A three-pair external construction requests 24 bytes, consistent with the unchanged eight-byte `RangePair` layout. The external discriminator and structural gate remain unchanged.

## Correctness evidence

The final differential corpus exits zero on current and candidate and is byte-identical:

- bytes: 242,443 each;
- SHA-256: `83b32978f89a2af4bd693a15116b24de3fdff8bcc339b8d31c80f9e4bcc55936`;
- cases include inclusive widths 1/63/64/65, negative bases, both `Int::Limits` endpoints, assigned/alternating/two-run/wide domains, no-op/failure/all conversions/rebase/wide replacement, every query, both directions and value order, clone independence, self-derived aliases, all six iterator families with both dependency values, 64/512-range controls, and 512 deterministic word patterns.

A first Debug black-hole run exposed one real prototype defect. Independent word narrowing that emitted more than the 16 local pairs spilled once but left `_range_count==0`; a second growth therefore treated the temporary pair buffer as a word and discarded its initialized prefix. Marking the first spill as provisional external storage fixed it. The corrected Debug and Release black-hole both produce one solution, 75,540 driver-reported propagations, 484 nodes, and 232 failures. The separate campaign’s normalized semantic counters use 70,065/109,491/322,109 propagations at restoration settings 1/1, 8/2, 32/33, with 484 nodes and 232 failures throughout.

A second review correction made word scalar lq/gq/nq pass exact pruned intervals to `IntDelta`; the default no-information delta remains confined to iterator/result commits. The final differential, focused tests, sanitizer run, and model campaign were rerun after this correction.

Fresh final candidate focused Release selection exited zero for:

~~~
^Int::Basic
^Int::Dom
^Int::Rel
^Int::Element::Int::Int
^Int::Linear::Int
^Set::Int
^Int::Branch
~~~

This includes `IteratorTellDelta` and `IteratorTellOrdering`. Current passed the same selection.

## Fault and ownership evidence

The candidate-specific fault build used `-DGECODE_ENABLE_FAULT_INJECTION=ON`. It proves:

- word construction, clone, and mutation leave the pair-buffer failpoint armed;
- a following wide construction consumes it;
- independent word-to-wide-pair replacement fails before mutation, leaves the old word intact, and retries to the exact wide result;
- wide clone fails without touching the source;
- full external scalar split fails before mutation and retries correctly;
- AdvisorCopy, PropagatorCopy, and BrancherCopy recovery still pass.

Final output:

~~~
Fault::Clone::AdvisorCopy +
Fault::Clone::BrancherCopy +
Fault::Clone::PropagatorCopy +
Fault::IntVar::PairBuffer +
~~~

## Sanitizers

The final candidate differential, Basic, Dom, and `Int::Linear::Int::Var::Eq::Bnd::11::1` all exit zero under ASan+UBSan with halt-on-error. `ASAN_OPTIONS=detect_leaks=0` is documented: Apple’s system allocator/LeakSanitizer combination on this macOS setup is not a usable leak oracle. Address/undefined behavior checks themselves were enabled.

## Disposable counter traces

The aggregate counter overlay avoids address keys, so Space-address reuse cannot merge generations. It records constructor/clone modes, pair allocation/growth and requested bytes, word transitions, popcounts, and run extractions; fixed-work units and the retained compact-033 counters provide operation/query demand. Small hand-computable traces:

~~~
word_paths
word-nq me=3 status=1 ranges=[0,0][2,2][4,4][6,6]
word-bounds me=2 status=1 ranges=[0,0][2,2]
word-source me=0 status=1 ranges=[0,0][2,4][6,6]
COMPACT037 {"construct":[1,0,0],"clone":[1,0,0],"alloc":0,"grow":0,"pair_bytes":0,"word_popcount":6,"word_runs":6,"transition":[[2,0,0],[0,0,0],[0,0,0]]}
external_to_word
external_to_word me=2 status=1 ranges=[0,0][2,4]
COMPACT037 {"construct":[0,0,1],"clone":[0,0,0],"alloc":1,"grow":0,"pair_bytes":24,"word_popcount":4,"word_runs":2,"transition":[[0,0,0],[0,0,0],[1,0,0]]}
external_growth
external_growth me=3 status=1 ranges=[0,2][100,100][102,104]
COMPACT037 {"construct":[0,0,1],"clone":[0,0,0],"alloc":1,"grow":1,"pair_bytes":40,"word_popcount":0,"word_runs":0,"transition":[[0,0,0],[0,0,0],[0,0,0]]}
bounds_two
bounds_two me=3 status=1 ranges=[0,1][3,4]
COMPACT037 {"construct":[0,1,0],"clone":[0,0,0],"alloc":1,"grow":0,"pair_bytes":16,"word_popcount":0,"word_runs":0,"transition":[[0,0,0],[0,0,0],[0,0,0]]}
failure
failure me=-1 status=1 ranges=[7,7]
COMPACT037 {"construct":[0,1,0],"clone":[0,0,0],"alloc":0,"grow":0,"pair_bytes":0,"word_popcount":0,"word_runs":0,"transition":[[0,0,0],[0,0,0],[0,0,0]]}
dependent_append
dependent_append me=3 status=1 ranges=[0,0][2,2][4,4]
COMPACT037 {"construct":[0,1,0],"clone":[0,0,0],"alloc":0,"grow":0,"pair_bytes":0,"word_popcount":3,"word_runs":3,"transition":[[0,0,0],[1,0,0],[0,0,0]]}
rescue_overflow
rescue_overflow me=3 status=1 ranges=[0,1][3,4][6,9][20,21][23,24][26,29][40,41][43,44][46,49][60,61][63,64][66,69]
COMPACT037 {"construct":[0,0,1],"clone":[0,0,0],"alloc":1,"grow":2,"pair_bytes":192,"word_popcount":0,"word_runs":0,"transition":[[0,0,0],[0,0,0],[0,0,0]]}
~~~

The mode arrays are word/bounds/external. Instrumented executables were never timed.

## Optimized arm64 code

Noinline wrappers plus `nm -nm` and `otool -tvV` delimit the optimized paths. Selected function sizes, computed from adjacent symbols:

| path | current bytes | candidate bytes |
|---|---:|---:|
| `med` | 104 | 168 |
| `in_full` | 120 | 220 |
| `lq_full` | 1,584 | 2,484 |
| `gq_full` | 1,620 | 2,516 |
| `nq_full` | 4,184 | 5,052 |
| header `inter_ranges<ProbeRanges>` | 2,240 | 2,748 |
| header dependent `narrow_ranges<Inter<...>>` | 3,004 | 2,952 |

Candidate `commit_word` alone is 1,876 bytes. The word median uses a popcount-derived rank and guarded bit clearing; membership range-checks an `int64_t` offset before the variable shift. Forward/backward extraction tests remaining bits before scans. The object scan finds `rbit/clz` sequences and no immediate `lsl #64` or `lsl #0x40`. These are arm64/AppleClang facts only; no x86-64 or cache claim is made.

## Fixed-work evidence

Five alternating current/candidate pairs were run after an untimed warm-up in each process. Every group has one checksum across both variants. Shape 16 is sixteen two-value runs over inclusive width 62 and is word-eligible. Shapes 64 and 512 are external controls.

~~~tsv
suite	op	shape	current_ins	candidate_ins	ins_delta_pct	current_ns	candidate_ns	ns_delta_pct	checksum_match
fixed	clone	1	17986142	18013841	+0.154	2401959	2382125	-0.826	True
fixed	clone	16	56281601	21972427	-60.960	5914750	2660750	-55.015	True
fixed	clone	64	80017950	82696814	+3.348	8739208	8858750	+1.368	True
fixed	clone	512	70792513	73475024	+3.789	6635167	6754917	+1.805	True
fixed	clone_first	1	9141439	9166173	+0.271	1200542	1173000	-2.294	True
fixed	clone_first	16	28594711	12468259	-56.397	3013042	1419791	-52.878	True
fixed	clone_first	64	40339256	43023336	+6.654	4428750	4515792	+1.965	True
fixed	clone_first	512	35580501	38268066	+7.553	3360958	3478041	+3.484	True
fixed	construct	1	2173056	2369681	+9.048	205875	218584	+6.173	True
fixed	construct	16	7008128	23537729	+235.863	859708	1494917	+73.887	True
fixed	construct	64	5066432	26527643	+423.596	865875	1671209	+93.008	True
fixed	construct	512	2541032	24030825	+845.711	496709	1417625	+185.404	True
fixed	iterate	1	15524175	6635612	-57.256	945417	633250	-33.019	True
fixed	iterate	16	37104420	143522089	+286.806	5262042	25991208	+393.938	True
fixed	iterate	64	36068286	36129811	+0.171	3571375	3574167	+0.078	True
fixed	iterate	512	24972828	27331394	+9.445	3091958	3173417	+2.635	True
fixed	query	1	30733340	32850248	+6.888	2608208	2188000	-16.111	True
fixed	query	16	140399923	123057295	-12.352	9587750	11763417	+22.692	True
fixed	query	64	188379032	192896699	+2.398	13988458	14374125	+2.757	True
fixed	query	512	156831430	159746945	+1.859	10994541	11005916	+0.103	True
iterator	inter_r:0	16	42805824	12490545	-70.820	2702459	1125667	-58.347	True
iterator	inter_r:0	64	76453707	77879089	+1.864	4298625	4348833	+1.168	True
iterator	inter_r:0	512	73787186	74883993	+1.486	4012000	4094875	+2.066	True
iterator	inter_r:1	16	65905014	12490545	-81.048	4212375	1124000	-73.317	True
iterator	inter_r:1	64	107333187	158038383	+47.241	7724541	10594375	+37.152	True
iterator	inter_r:1	512	94280323	144644418	+53.420	7093208	9718666	+37.014	True
iterator	inter_v:0	16	50047552	25237297	-49.573	2767416	1409333	-49.074	True
iterator	inter_v:0	64	91084594	92444465	+1.493	5218667	5267834	+0.942	True
iterator	inter_v:0	512	88542576	89558221	+1.147	5006375	5098750	+1.845	True
iterator	inter_v:1	16	74417736	25237297	-66.087	4607250	1409959	-69.397	True
iterator	inter_v:1	64	124185743	170608135	+37.381	8550625	11492875	+34.410	True
iterator	inter_v:1	512	111046099	157222829	+41.583	8039500	10625667	+32.168	True
iterator	minus_r:0	16	53582459	17209137	-67.883	3914958	1080500	-72.401	True
iterator	minus_r:0	64	95999794	97384186	+1.442	6524291	6552208	+0.428	True
iterator	minus_r:0	512	92747624	93839946	+1.178	6183791	6173833	-0.161	True
iterator	minus_r:1	16	65505254	11048753	-83.133	4183875	824042	-80.304	True
iterator	minus_r:1	64	107942632	132617140	+22.859	7716917	8836833	+14.512	True
iterator	minus_r:1	512	95397414	119563674	+25.332	7626625	8825459	+15.719	True
iterator	minus_v:0	16	52537909	25171786	-52.088	3540167	1578417	-55.414	True
iterator	minus_v:0	64	93116210	94459697	+1.443	5683375	5694292	+0.192	True
iterator	minus_v:0	512	89632562	90718001	+1.211	5289291	5304459	+0.287	True
iterator	minus_v:1	16	73239630	22779697	-68.897	4779834	1255375	-73.736	True
iterator	minus_v:1	64	121240158	145032784	+19.624	8869625	9911166	+11.743	True
iterator	minus_v:1	512	108507384	132828412	+22.414	8946875	9857334	+10.176	True
iterator	narrow_r:0	16	19699531	28676564	+45.570	1115042	1781500	+59.770	True
iterator	narrow_r:0	64	31877696	32139871	+0.822	1811542	1839000	+1.516	True
iterator	narrow_r:0	512	29687602	29717055	+0.099	1701542	1712583	+0.649	True
iterator	narrow_r:1	16	44756591	27175487	-39.282	3367125	1678417	-50.153	True
iterator	narrow_r:1	64	67674142	68057431	+0.566	6088750	6146250	+0.944	True
iterator	narrow_r:1	512	55389592	55402173	+0.023	5187291	5145791	-0.800	True
iterator	narrow_v:0	16	49982016	25171761	-49.638	2787125	1360792	-51.176	True
iterator	narrow_v:0	64	91051826	92411697	+1.494	5219042	5277125	+1.113	True
iterator	narrow_v:0	512	88465202	89544497	+1.220	4928500	5026458	+1.988	True
iterator	narrow_v:1	16	74336254	25171761	-66.138	4613041	1360625	-70.505	True
iterator	narrow_v:1	64	124139899	170557037	+37.391	8561792	11463292	+33.889	True
iterator	narrow_v:1	512	111050184	157218647	+41.574	8062084	10591041	+31.369	True
~~~

Important tradeoffs:

- Word clone is 60.960% fewer instructions and clone-first is 56.397% fewer.
- Word query aggregate is 12.352% fewer instructions, but wall time is 22.692% higher.
- Sixteen-run construction is 235.863% more instructions and ordered extraction is 286.806% more.
- External construction is 423.596% worse at 64 ranges and 845.711% worse at 512 because eligibility inspection adds another complete walk before copying.
- External clone/query/extraction regressions are smaller but systematic.
- Independent external iterator paths are generally about +0.1% to +1.9%; dependent external range/value inter/minus paths range roughly +19.6% to +53.4%.
- Narrow word paths often win sharply, but independent `narrow_r` on the 16-run word is +45.570%.

## Complete-model evidence

Nine alternating pairs at each restoration setting, fixed commands, uninstrumented Release binaries:

~~~tsv
model	setting	current_ins	candidate_ins	ins_delta_pct	current_ms	candidate_ms	ms_delta_pct	semantic_match
alpha	1/1	128767903	126913062	-1.440	6.678	6.099	-8.670	True
alpha	8/2	135849867	134934371	-0.674	6.825	6.400	-6.227	True
alpha	32/33	189244906	193539476	+2.269	11.016	10.780	-2.142	True
black-hole	1/1	202963684	231350911	+13.986	18.518	20.515	+10.784	True
black-hole	8/2	258426410	302665334	+17.119	25.534	28.798	+12.783	True
black-hole	32/33	446795534	513434907	+14.915	53.139	56.364	+6.069	True
~~~

Alpha’s runtime medians move down while retired instructions move from wins to a loss at 32/33. That is not an overall Alpha win. Reified black-hole is unambiguous: candidate retired instructions regress by 13.986%, 17.119%, and 14.915%; wall medians regress by 10.784%, 12.783%, and 6.069%. Content digests, semantic digests, solutions, propagation counts, nodes, and failures match in every pair.

## Historical controls and design comparison

These comparisons are historical and current-normalized; unlike sessions are not pooled.

Pinned XOR revision `802ef9eb3f9047dab50c9960079e0ceb69ded227` remains the reference. The retained compact controls report: at 64 ranges compact used 0.342x XOR clone instructions and 0.207x XOR iteration instructions; first split used about 4.27x XOR instructions; 512-range drop-first used 9.93x XOR instructions; the one-range lower-endpoint control was +9.43% instructions/+3.85% wall; current compact reified black-hole 32/33 was +3.01% instructions/+3.65% runtime. The bitmap keeps most large-range clone behavior but adds +3.348%/+3.789% at 64/512 ranges and adds +0.171%/+9.445% extraction instructions in this fresh session. It does not repair the split, movement, or bounds controls, and its +14.915% current-normalized black-hole 32/33 result widens the known XOR residual.

Compact-036’s two-inline-pair design eliminated allocations for exactly two runs and produced historical black-hole regressions of only +0.879% to +1.206%. This bitmap eliminates allocation for more shapes—any multi-run span up to 64—and the 16-run clone result is substantially better. The broader eligibility comes with mask-building on construction, bit-scan run extraction, larger query/mutation code, and far larger model regressions. Compact-036 was already rejected; compact-037 is less attractive at model level.

The retained compact-033/035 histories explain why: black-hole is size/query-heavy and 71–80% no-op, while Alpha is update-heavy. The bitmap’s isolated narrow-word wins do not compensate for representation checks, run extraction, and enlarged hot writers in black-hole.

## Recommendation

Reject and do not retain production or maintained-test changes. The semantic design can be made correct and ABI-neutral, but it fails the performance objective decisively. Its allocation savings are real; they are outweighed by code growth, costly construction/extraction, external dependent-path regressions, and a double-digit reified-black-hole regression.

## Exact build and validation commands

~~~sh
git worktree add --detach /private/tmp/compact037-current-src a439e6a09228262a4213a6583fbf6365f813478e
git worktree add --detach /private/tmp/compact037-candidate-src a439e6a09228262a4213a6583fbf6365f813478e
git -C /private/tmp/compact037-candidate-src apply /private/tmp/compact037-candidate.patch

cmake -S /private/tmp/compact037-VARIANT-src -B /private/tmp/compact037-VARIANT-build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE='-O3 -DNDEBUG'
cmake --build /private/tmp/compact037-VARIANT-build -j 8 --target gecode-test alpha black-hole

clang++ -std=c++17 -O3 -DNDEBUG -I/private/tmp/compact037-VARIANT-src \
  /private/tmp/compact037-differential.cpp -L/private/tmp/compact037-VARIANT-build \
  -lgecodeint -lgecodekernel -lgecodesupport -lgecodeminimodel \
  -o /private/tmp/compact037-differential-VARIANT
env DYLD_LIBRARY_PATH=/private/tmp/compact037-VARIANT-build \
  /private/tmp/compact037-differential-VARIANT > /private/tmp/compact037-differential-VARIANT.txt
cmp /private/tmp/compact037-differential-current.txt /private/tmp/compact037-differential-candidate.txt

/private/tmp/compact037-VARIANT-build/bin/gecode-test -iter 1 -threads 1 -stop true \
  -test '^Int::Basic' -test '^Int::Dom' -test '^Int::Rel' \
  -test '^Int::Element::Int::Int' -test '^Int::Linear::Int' \
  -test '^Set::Int' -test '^Int::Branch'

cmake -S /private/tmp/compact037-replay-src -B /private/tmp/compact037-replay-fault-build \
  -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE='-O3 -DNDEBUG' \
  -DGECODE_ENABLE_FAULT_INJECTION=ON
cmake --build /private/tmp/compact037-replay-fault-build -j 8 --target gecode-fault-test
/private/tmp/compact037-replay-fault-build/bin/gecode-fault-test -iter 1 -threads 1 -stop true \
  -test '^Fault::IntVar::PairBuffer' -test '^Fault::Clone::AdvisorCopy' \
  -test '^Fault::Clone::PropagatorCopy' -test '^Fault::Clone::BrancherCopy'

cmake -S /private/tmp/compact037-candidate-src -B /private/tmp/compact037-candidate-san \
  -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_CXX_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_C_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' \
  -DCMAKE_SHARED_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build /private/tmp/compact037-candidate-san -j 8 --target gecode-test
env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  /private/tmp/compact037-candidate-san/bin/gecode-test -iter 1 -threads 1 -stop true \
  -test '^Int::Basic' -test '^Int::Dom' -test '^Int::Linear::Int::Var::Eq::Bnd::11'

/private/tmp/compact037-model-campaign.sh > /private/tmp/compact037-model-raw.tsv
python3 /private/tmp/compact037-analyze-models.py /private/tmp/compact037-model-raw.tsv
/private/tmp/compact037-run-micro.sh > /private/tmp/compact037-micro-final-raw.tsv
python3 /private/tmp/compact037-analyze-micro.py /private/tmp/compact037-micro-final-raw.tsv

clang++ -std=c++17 -O3 -DNDEBUG -I/private/tmp/compact037-candidate-src \
  -c /private/tmp/compact037-codegen.cpp -o /private/tmp/compact037-codegen-candidate.o
nm -nm /private/tmp/compact037-codegen-candidate.o
otool -tvV /private/tmp/compact037-codegen-candidate.o
~~~

## Artifact hashes

~~~
2a992f604561d171296066d43eafc44ffd3f7fbf65dd48432e872a8c6d651650  compact037-abi.cpp
d15a35dbd37f31617b66690ca1c231f2cf406cf24ae37651729eb94969fae96f  compact037-differential.cpp
c6f0255170295e2ea1e29dc0ba4d741f52613fa77e2e03559acc2ffd5fb4793c  compact037-fixed-bench.cpp
5fbf82cf3846cf403a2ad41d5c42143fa7a03a49174eb880212c6cbd87e7f4f1  compact037-iterator-bench.cpp
70a58758f95f4ef738af2e0c62f65e5c6a8ce6c4b2b1416b420f110b17677cde  compact037-handtrace.cpp
8c6e6b203c925ee7eacaa9243ff4c13b075279a00468b56906e149826ce32928  compact037-codegen.cpp
a5e442008372150ecfd535f767f8b4f8886828a8503c60ea1944fd95311800a9  compact037-run-micro.sh
43b26433ac4d2b9b3c8ad4c1a86c04901ab44508dc6105b0c3c9d228afd54e56  compact037-analyze-micro.py
119cc6c543e6df337136ab3c0258db3b19d918c3d163d692b7e4fffb026a53dd  compact037-model-campaign.sh
526033cd70d78933d9dd86473dde9c0db8e2268b79e990b034f7f09f7184a70e  compact037-analyze-models.py
eb48ef8ddda16877c47d458d858c2b3d97103351cebaded73fbf85e1877af33a  compact037-model-raw.tsv
ab6a1332e7c14ce1b8385427f92584e39c78bbcfba91ca97873771eb2cc7114f  compact037-micro-final-raw.tsv
~~~

## Embedded reconstruction artifacts

Apply the candidate patch to the pinned snapshot. The fault patch is a disposable overlay on that candidate. The instrumentation diff is an overlay from candidate to instrumented source; its absolute `a/` and `b/` prefixes should be stripped to the trailing repository-relative `gecode/...` paths when applying.

### Candidate production prototype patch

~~~diff
diff --git i/gecode/int/var-imp.hpp w/gecode/int/var-imp.hpp
index 57fc97afcd..b5c9cf3771 100644
--- i/gecode/int/var-imp.hpp
+++ w/gecode/int/var-imp.hpp
@@ -36,6 +36,7 @@
  */
 
 #include <cmath>
+#include <cstdint>
 
 namespace Gecode { namespace Int {
 
@@ -115,11 +116,20 @@ namespace Gecode { namespace Int {
      *
      * Storage belongs to this space and is never shared with a clone.
      */
-    RangePair* _pairs;
-    /// Number of active ranges
+    union {
+      struct {
+        RangePair* _pairs;
+        unsigned int _capacity;
+        unsigned int _storage_pad;
+      };
+      struct {
+        std::uint64_t _bits;
+        int _base;
+        int _word_pad;
+      };
+    };
+    /// Storage mode: zero word, one bounds, at least two external ranges
     unsigned int _range_count;
-    /// Capacity of \a _pairs
-    unsigned int _capacity;
     /// Cardinality of the domain
     unsigned int _size;
 
@@ -143,6 +153,15 @@ namespace Gecode { namespace Int {
     contract_capacity(Space& home, unsigned int old_count);
     /// Normalize a single sparse pair to bounds mode
     void normalize_single_pair(Space& home);
+    /// Return whether the domain uses the inline word
+    bool word_mode(void) const;
+    /// Commit a nonempty word result, preserving the supplied base
+    GECODE_INT_EXPORT ModEvent
+    commit_word(Space& home, std::uint64_t bits, int base,
+                int old_min, int old_max, unsigned int old_size,
+                int delta_min=1, int delta_max=0);
+    /// Convert an eligible external domain to word mode
+    void normalize_word(Space& home);
     /// Find first range with maximum at least \a n
     int find_first_max_ge(int n) const;
     /// Find last range with minimum at most \a n
@@ -367,10 +386,10 @@ namespace Gecode { namespace Int {
    */
   class IntVarImpFwd {
   private:
-    /// Current range
-    const IntVarImp::RangePair* c;
-    /// End of range storage
-    const IntVarImp::RangePair* e;
+    /// Variable being traversed
+    const IntVarImp* x;
+    /// Remaining word bits, or external pair index
+    std::uint64_t state;
   public:
     /// \name Constructors and initialization
     //@{
@@ -410,10 +429,10 @@ namespace Gecode { namespace Int {
    */
   class IntVarImpBwd {
   private:
-    /// Current range
-    const IntVarImp::RangePair* c;
-    /// Beginning of range storage
-    const IntVarImp::RangePair* b;
+    /// Variable being traversed
+    const IntVarImp* x;
+    /// Remaining word bits, or external pair index plus one
+    std::uint64_t state;
   public:
     /// \name Constructors and initialization
     //@{
diff --git i/gecode/int/var-imp/int.cpp w/gecode/int/var-imp/int.cpp
index fc0d81a992..22a41bc9f6 100644
--- i/gecode/int/var-imp/int.cpp
+++ w/gecode/int/var-imp/int.cpp
@@ -49,12 +49,17 @@ namespace Gecode { namespace Int {
 
   void
   IntVarImp::ensure_capacity(Space& home, unsigned int n) {
-    if (n <= _capacity)
+    if ((_range_count > 1) && (_pairs != nullptr) && (n <= _capacity))
       return;
-    const unsigned int nc = next_capacity(_capacity,n);
-    if (_pairs == nullptr) {
+    const unsigned int old_capacity =
+      ((_range_count > 1) && (_pairs != nullptr)) ? _capacity : 0U;
+    const unsigned int nc = next_capacity(old_capacity,n);
+    if (word_mode()) {
+      _pairs = resize_buffer(home,nullptr,0,0,nc);
+    } else if (_pairs == nullptr) {
       RangePair* np = resize_buffer(home,nullptr,0,0,nc);
-      np[0] = dom;
+      if (range())
+        np[0] = dom;
       _pairs = np;
     } else {
       _pairs = resize_buffer(home,_pairs,_capacity,_range_count,nc);
@@ -65,6 +70,15 @@ namespace Gecode { namespace Int {
   void
   IntVarImp::ensure_output_capacity(Space& home, unsigned int initialized,
                                     unsigned int n) {
+    if (word_mode()) {
+      const unsigned int nc = next_capacity(0,n);
+      _pairs = resize_buffer(home,nullptr,0,0,nc);
+      _capacity = nc;
+      // The word has now been spilled to an output buffer. Mark the
+      // temporary state as external so later growth preserves its prefix.
+      _range_count = 2;
+      return;
+    }
     assert(initialized <= _capacity);
     if (n <= _capacity)
       return;
@@ -75,7 +89,7 @@ namespace Gecode { namespace Int {
 
   void
   IntVarImp::contract_capacity(Space& home, unsigned int old_count) {
-    assert((_pairs != nullptr) && (_range_count > 1));
+    assert((_range_count > 1) && (_pairs != nullptr));
     if ((_capacity <= 1U) || (_range_count >= old_count) ||
         (_range_count > (_capacity-1U)/4U))
       return;
@@ -104,6 +118,66 @@ namespace Gecode { namespace Int {
     dom = r;
   }
 
+  ModEvent
+  IntVarImp::commit_word(Space& home, std::uint64_t bits, int base,
+                         int old_min, int old_max,
+                         unsigned int old_size,
+                         int delta_min, int delta_max) {
+    if (bits == 0)
+      return fail(home);
+    const unsigned int lo = int_var_ctz(bits);
+    const unsigned int hi = 63U-int_var_clz(bits);
+    const int new_min = static_cast<int>(static_cast<std::int64_t>(base)+lo);
+    const int new_max = static_cast<int>(static_cast<std::int64_t>(base)+hi);
+    const unsigned int new_size = static_cast<unsigned int>(__builtin_popcountll(bits));
+    const ModEvent me = classify(old_min,old_max,old_size,
+                                 new_min,new_max,new_size);
+    if (me == ME_INT_NONE)
+      return me;
+    const std::uint64_t span_bits = bits >> lo;
+    const unsigned int span = hi-lo+1U;
+    const bool one_run = span_bits == int_var_low_mask(span);
+    if (_range_count > 1)
+      home.free<RangePair>(_pairs,_capacity);
+    if (one_run) {
+      _pairs = nullptr;
+      _capacity = 0;
+      _range_count = 1;
+      dom = RangePair(new_min,new_max);
+    } else {
+      _bits = bits;
+      _base = base;
+      _word_pad = 0;
+      _range_count = 0;
+      dom = RangePair(new_min,new_max);
+    }
+    _size = new_size;
+    assert(consistent());
+    IntDelta d(delta_min,delta_max);
+    return notify(home,me,d);
+  }
+
+  void
+  IntVarImp::normalize_word(Space& home) {
+    if ((_range_count < 2) ||
+        (static_cast<std::int64_t>(dom.max)-dom.min+1 > 64))
+      return;
+    const int base = dom.min;
+    std::uint64_t bits = 0;
+    for (unsigned int i=0; i<_range_count; i++) {
+      const unsigned int lo = static_cast<unsigned int>(
+        static_cast<std::int64_t>(_pairs[i].min)-base);
+      const unsigned int n = static_cast<unsigned int>(
+        static_cast<std::int64_t>(_pairs[i].max)-_pairs[i].min+1);
+      bits |= int_var_low_mask(n) << lo;
+    }
+    home.free<RangePair>(_pairs,_capacity);
+    _bits = bits;
+    _base = base;
+    _word_pad = 0;
+    _range_count = 0;
+  }
+
   int
   IntVarImp::find_first_max_ge(int n) const {
     const RangePair* p = pairs();
@@ -136,6 +210,11 @@ namespace Gecode { namespace Int {
 
   int
   IntVarImp::find_point(int n) const {
+    if (word_mode()) {
+      const std::int64_t offset = static_cast<std::int64_t>(n)-_base;
+      return ((offset >= 0) && (offset < 64) &&
+              ((_bits & (std::uint64_t(1) << offset)) != 0)) ? 0 : -1;
+    }
     const int i = find_first_max_ge(n);
     const RangePair* p = pairs();
     return ((i < static_cast<int>(_range_count)) && (p[i].min <= n))
@@ -144,9 +223,21 @@ namespace Gecode { namespace Int {
 
   bool
   IntVarImp::consistent(void) const {
-    if ((_range_count == 0) || (_size == 0))
+    if (_size == 0)
       return false;
-    if (_pairs == nullptr)
+    if (word_mode()) {
+      if (_bits == 0)
+        return false;
+      const unsigned int lo = int_var_ctz(_bits);
+      const unsigned int hi = 63U-int_var_clz(_bits);
+      if ((static_cast<std::int64_t>(_base)+lo != dom.min) ||
+          (static_cast<std::int64_t>(_base)+hi != dom.max) ||
+          (static_cast<unsigned int>(__builtin_popcountll(_bits)) != _size))
+        return false;
+      const unsigned int span = hi-lo+1U;
+      return (_bits >> lo) != int_var_low_mask(span);
+    }
+    if (range())
       return (_range_count == 1) && (_capacity == 0) &&
         (_size == dom.width());
     if ((_range_count < 2) || (_capacity < _range_count) ||
@@ -188,10 +279,22 @@ namespace Gecode { namespace Int {
     if (me == ME_INT_NONE)
       return me;
 
+    if ((n > 1) &&
+        (static_cast<std::int64_t>(p[n-1].max)-p[0].min+1 <= 64)) {
+      std::uint64_t bits = 0;
+      const int base = p[0].min;
+      for (unsigned int j=0; j<n; j++) {
+        const unsigned int lo = static_cast<unsigned int>(
+          static_cast<std::int64_t>(p[j].min)-base);
+        bits |= int_var_low_mask(p[j].width()) << lo;
+      }
+      return commit_word(home,bits,base,old_min,old_max,_size);
+    }
+
     const unsigned int old_count = _range_count;
     if (n == 1) {
       const RangePair r = p[0];
-      if (_pairs != nullptr)
+      if (_range_count > 1)
         home.free<RangePair>(_pairs,_capacity);
       _pairs = nullptr;
       _capacity = 0;
@@ -223,16 +326,28 @@ namespace Gecode { namespace Int {
     const ModEvent me = classify(old_min,old_max,old_size,
                                  p[0].min,p[n-1].max,size);
     assert(me != ME_INT_NONE);
+    if ((n > 1) &&
+        (static_cast<std::int64_t>(p[n-1].max)-p[0].min+1 <= 64)) {
+      std::uint64_t bits = 0;
+      const int base = p[0].min;
+      for (unsigned int j=0; j<n; j++) {
+        const unsigned int lo = static_cast<unsigned int>(
+          static_cast<std::int64_t>(p[j].min)-base);
+        bits |= int_var_low_mask(p[j].width()) << lo;
+      }
+      home.free<RangePair>(p,capacity);
+      return commit_word(home,bits,base,old_min,old_max,old_size);
+    }
     if (n == 1) {
       const RangePair r = p[0];
       home.free<RangePair>(p,capacity);
-      if (_pairs != nullptr)
+      if (_range_count > 1)
         home.free<RangePair>(_pairs,_capacity);
       _pairs = nullptr;
       _capacity = 0;
       dom = r;
     } else {
-      if (_pairs != nullptr)
+      if (_range_count > 1)
         home.free<RangePair>(_pairs,_capacity);
       _pairs = p;
       _capacity = capacity;
@@ -260,6 +375,8 @@ namespace Gecode { namespace Int {
     dom.max = _pairs[n-1].max;
     if (n == 1)
       normalize_single_pair(home);
+    else if (static_cast<std::int64_t>(dom.max)-dom.min+1 <= 64)
+      normalize_word(home);
     else if (n < old_count)
       contract_capacity(home,old_count);
     assert(consistent());
@@ -279,7 +396,7 @@ namespace Gecode { namespace Int {
     const ModEvent me = classify(old_min,old_max,_size,mn,mx,ns);
     if (me == ME_INT_NONE)
       return me;
-    if (_pairs != nullptr)
+    if (_range_count > 1)
       home.free<RangePair>(_pairs,_capacity);
     _pairs = nullptr;
     _capacity = 0;
@@ -298,6 +415,14 @@ namespace Gecode { namespace Int {
         static_cast<unsigned int>(min());
       return min() + static_cast<int>(d/2U);
     }
+    if (word_mode()) {
+      std::uint64_t bits = _bits;
+      unsigned int i = (_size-1U)/2U;
+      while (i-- > 0)
+        bits &= bits-1U;
+      return static_cast<int>(static_cast<std::int64_t>(_base)+
+                              int_var_ctz(bits));
+    }
     const RangePair* p = pairs();
     unsigned int i = size()/2;
     if ((size()%2) == 0)
@@ -320,7 +445,12 @@ namespace Gecode { namespace Int {
   IntVarImp::lq_full(Space& home, int m) {
     assert((m >= min()) && (m <= max()));
     const int old_max = max();
-    if (range()) {
+    if (word_mode()) {
+      const unsigned int keep = static_cast<unsigned int>(
+        static_cast<std::int64_t>(m)-_base+1);
+      return commit_word(home,_bits & int_var_low_mask(keep),_base,
+                         min(),max(),_size,m+1,old_max);
+    } else if (range()) {
       dom.max = m;
       _size = dom.width();
     } else if (m >= _pairs[_range_count-1].min) {
@@ -364,6 +494,8 @@ namespace Gecode { namespace Int {
           (_range_count <= (_capacity-1U)/4U))
         contract_capacity(home,old_count);
     }
+    if (_range_count > 1)
+      normalize_word(home);
     const ModEvent me = assigned() ? ME_INT_VAL : ME_INT_BND;
     assert(consistent());
     IntDelta d(max()+1,old_max);
@@ -374,7 +506,12 @@ namespace Gecode { namespace Int {
   IntVarImp::gq_full(Space& home, int m) {
     assert((m >= min()) && (m <= max()));
     const int old_min = min();
-    if (range()) {
+    if (word_mode()) {
+      const unsigned int drop = static_cast<unsigned int>(
+        static_cast<std::int64_t>(m)-_base);
+      return commit_word(home,_bits & ~int_var_low_mask(drop),_base,
+                         min(),max(),_size,old_min,m-1);
+    } else if (range()) {
       dom.min = m;
       _size = dom.width();
     } else if (m <= _pairs[0].max) {
@@ -426,6 +563,8 @@ namespace Gecode { namespace Int {
           contract_capacity(home,old_count);
       }
     }
+    if (_range_count > 1)
+      normalize_word(home);
     const ModEvent me = assigned() ? ME_INT_VAL : ME_INT_BND;
     assert(consistent());
     IntDelta d(old_min,min()-1);
@@ -435,10 +574,11 @@ namespace Gecode { namespace Int {
   ModEvent
   IntVarImp::eq_full(Space& home, int m) {
     // The outer bounds were checked by eq; endpoints are always members.
-    if (_pairs != nullptr) {
+    if (!range()) {
       if ((m != dom.min) && (m != dom.max) && (find_point(m) < 0))
         return fail(home);
-      home.free<RangePair>(_pairs,_capacity);
+      if (_range_count > 1)
+        home.free<RangePair>(_pairs,_capacity);
       _pairs = nullptr;
       _capacity = 0;
       _range_count = 1;
@@ -452,6 +592,14 @@ namespace Gecode { namespace Int {
 
   ModEvent
   IntVarImp::nq_full(Space& home, int m) {
+    if (word_mode()) {
+      const unsigned int offset = static_cast<unsigned int>(
+        static_cast<std::int64_t>(m)-_base);
+      const std::uint64_t bit = std::uint64_t(1) << offset;
+      if ((_bits & bit) == 0)
+        return ME_INT_NONE;
+      return commit_word(home,_bits & ~bit,_base,min(),max(),_size,m,m);
+    }
     if (range()) {
       if (_size == 1)
         return fail(home);
@@ -552,6 +700,8 @@ namespace Gecode { namespace Int {
     if ((_range_count > 1) && (_range_count < old_count) &&
         (_range_count <= (_capacity-1U)/4U))
       contract_capacity(home,old_count);
+    if (_range_count > 1)
+      normalize_word(home);
     if (_size == 1)
       me = ME_INT_VAL;
     assert(consistent());
@@ -563,7 +713,11 @@ namespace Gecode { namespace Int {
   IntVarImp::IntVarImp(Space& home, IntVarImp& x)
     : IntVarImpBase(home,x), dom(x.dom), _pairs(nullptr),
       _range_count(x._range_count), _capacity(0), _size(x._size) {
-    if (x._pairs != nullptr) {
+    if (x.word_mode()) {
+      _bits = x._bits;
+      _base = x._base;
+      _word_pad = 0;
+    } else if (x._range_count > 1) {
       _capacity = _range_count;
       _pairs = resize_buffer(home,nullptr,0,0,_capacity);
       for (unsigned int i=0; i<_range_count; i++)
diff --git i/gecode/int/var-imp/int.hpp w/gecode/int/var-imp/int.hpp
index 2c04f42371..891c127021 100644
--- i/gecode/int/var-imp/int.hpp
+++ w/gecode/int/var-imp/int.hpp
@@ -51,6 +51,24 @@ namespace Gecode { namespace Int {
       static_cast<long long>(prev_max) + 1LL;
   }
 
+  forceinline std::uint64_t
+  int_var_low_mask(unsigned int n) {
+    return (n == 64U) ? ~std::uint64_t(0)
+      : ((std::uint64_t(1) << n) - 1U);
+  }
+
+  forceinline unsigned int
+  int_var_ctz(std::uint64_t x) {
+    assert(x != 0);
+    return static_cast<unsigned int>(__builtin_ctzll(x));
+  }
+
+  forceinline unsigned int
+  int_var_clz(std::uint64_t x) {
+    assert(x != 0);
+    return static_cast<unsigned int>(__builtin_clzll(x));
+  }
+
   /*
    * Range pairs
    *
@@ -94,16 +112,24 @@ namespace Gecode { namespace Int {
 
   forceinline const IntVarImp::RangePair*
   IntVarImp::pairs(void) const {
-    return (_pairs == nullptr) ? &dom : _pairs;
+    assert(!word_mode());
+    return (_range_count == 1) ? &dom : _pairs;
+  }
+
+  forceinline bool
+  IntVarImp::word_mode(void) const {
+    return _range_count == 0;
   }
 
   forceinline const IntVarImp::RangePair*
   IntVarImp::ranges_fwd(void) const {
+    assert(!word_mode());
     return pairs();
   }
 
   forceinline const IntVarImp::RangePair*
   IntVarImp::ranges_bwd(void) const {
+    assert(!word_mode());
     return pairs() + (_range_count - 1);
   }
 
@@ -126,11 +152,26 @@ namespace Gecode { namespace Int {
       _pairs(nullptr), _range_count(1), _capacity(0), _size(d.size()) {
     assert(d.ranges() > 0);
     if (d.ranges() > 1) {
-      _range_count = static_cast<unsigned int>(d.ranges());
-      ensure_capacity(home,_range_count);
-      for (unsigned int i=0; i<_range_count; i++) {
-        _pairs[i].min = d.min(static_cast<int>(i));
-        _pairs[i].max = d.max(static_cast<int>(i));
+      const std::int64_t span = static_cast<std::int64_t>(d.max()) -
+        static_cast<std::int64_t>(d.min()) + 1;
+      if (span <= 64) {
+        _range_count = 0;
+        _base = d.min();
+        _bits = 0;
+        for (int i=0; i<d.ranges(); i++) {
+          const unsigned int lo = static_cast<unsigned int>(
+            static_cast<std::int64_t>(d.min(i)) - _base);
+          const unsigned int n = static_cast<unsigned int>(
+            static_cast<std::int64_t>(d.max(i)) - d.min(i) + 1);
+          _bits |= int_var_low_mask(n) << lo;
+        }
+      } else {
+        _range_count = static_cast<unsigned int>(d.ranges());
+        ensure_capacity(home,_range_count);
+        for (unsigned int i=0; i<_range_count; i++) {
+          _pairs[i].min = d.min(static_cast<int>(i));
+          _pairs[i].max = d.max(static_cast<int>(i));
+        }
       }
     }
     assert(consistent());
@@ -160,7 +201,7 @@ namespace Gecode { namespace Int {
 
   forceinline bool
   IntVarImp::range(void) const {
-    return _pairs == nullptr;
+    return _range_count == 1;
   }
 
   forceinline bool
@@ -180,8 +221,14 @@ namespace Gecode { namespace Int {
 
   forceinline unsigned int
   IntVarImp::regret_min(void) const {
-    if (_pairs == nullptr)
+    if (range())
       return (_size == 1) ? 0U : 1U;
+    if (word_mode()) {
+      const unsigned int lo = int_var_ctz(_bits);
+      const std::uint64_t rest = _bits & ~int_var_low_mask(lo+1U);
+      return (rest & (std::uint64_t(1) << (lo+1U))) ? 1U
+        : int_var_ctz(rest) - lo;
+    }
     if (_pairs[0].min != _pairs[0].max)
       return 1U;
     return static_cast<unsigned int>(_pairs[1].min) -
@@ -190,8 +237,15 @@ namespace Gecode { namespace Int {
 
   forceinline unsigned int
   IntVarImp::regret_max(void) const {
-    if (_pairs == nullptr)
+    if (range())
       return (_size == 1) ? 0U : 1U;
+    if (word_mode()) {
+      const unsigned int hi = 63U-int_var_clz(_bits);
+      if ((hi > 0) && ((_bits & (std::uint64_t(1) << (hi-1U))) != 0))
+        return 1U;
+      const std::uint64_t lower = _bits & int_var_low_mask(hi);
+      return hi - (63U-int_var_clz(lower));
+    }
     const RangePair& r = _pairs[_range_count-1];
     if (r.min != r.max)
       return 1U;
@@ -209,14 +263,14 @@ namespace Gecode { namespace Int {
   IntVarImp::in(int n) const {
     if ((n < min()) || (n > max()))
       return false;
-    return (_range_count == 1) || in_full(n);
+    return range() || in_full(n);
   }
 
   forceinline bool
   IntVarImp::in(long long int n) const {
     if ((n < min()) || (n > max()))
       return false;
-    return (_range_count == 1) || in_full(static_cast<int>(n));
+    return range() || in_full(static_cast<int>(n));
   }
 
 
@@ -332,41 +386,60 @@ namespace Gecode { namespace Int {
 
   forceinline
   IntVarImpFwd::IntVarImpFwd(void)
-    : c(NULL), e(NULL) {}
+    : x(nullptr), state(0) {}
 
   forceinline
   IntVarImpFwd::IntVarImpFwd(const IntVarImp* x)
-    : c(x->ranges_fwd()), e(x->ranges_fwd() + x->_range_count) {}
+    : x(x), state(x->word_mode() ? x->_bits : 0U) {}
 
   forceinline void
   IntVarImpFwd::init(const IntVarImp* x) {
-    c = x->ranges_fwd();
-    e = c + x->_range_count;
+    this->x = x;
+    state = x->word_mode() ? x->_bits : 0U;
   }
 
   forceinline bool
   IntVarImpFwd::operator ()(void) const {
-    return c < e;
+    return (x != nullptr) && (x->word_mode() ? (state != 0)
+      : (state < x->_range_count));
   }
 
   forceinline void
   IntVarImpFwd::operator ++(void) {
-    c++;
+    if (x->word_mode()) {
+      const unsigned int lo = int_var_ctz(state);
+      const std::uint64_t shifted = state >> lo;
+      const unsigned int n = (shifted == ~std::uint64_t(0)) ? 64U
+        : int_var_ctz(~shifted);
+      state &= ~(int_var_low_mask(n) << lo);
+    } else {
+      state++;
+    }
   }
 
   forceinline int
   IntVarImpFwd::min(void) const {
-    return c->min;
+    if (x->word_mode())
+      return static_cast<int>(static_cast<std::int64_t>(x->_base) +
+                              int_var_ctz(state));
+    return x->pairs()[state].min;
   }
 
   forceinline int
   IntVarImpFwd::max(void) const {
-    return c->max;
+    if (x->word_mode()) {
+      const unsigned int lo = int_var_ctz(state);
+      const std::uint64_t shifted = state >> lo;
+      const unsigned int n = (shifted == ~std::uint64_t(0)) ? 64U
+        : int_var_ctz(~shifted);
+      return static_cast<int>(static_cast<std::int64_t>(x->_base) + lo+n-1U);
+    }
+    return x->pairs()[state].max;
   }
 
   forceinline unsigned int
   IntVarImpFwd::width(void) const {
-    return c->width();
+    return int_var_width(min(),max());
   }
 
 
@@ -377,45 +450,60 @@ namespace Gecode { namespace Int {
 
   forceinline
   IntVarImpBwd::IntVarImpBwd(void)
-    : c(NULL), b(NULL) {}
+    : x(nullptr), state(0) {}
 
   forceinline
   IntVarImpBwd::IntVarImpBwd(const IntVarImp* x)
-    : c(x->ranges_bwd()), b(x->ranges_fwd()) {}
+    : x(x), state(x->word_mode() ? x->_bits : x->_range_count) {}
 
   forceinline void
   IntVarImpBwd::init(const IntVarImp* x) {
-    c = x->ranges_bwd();
-    b = x->ranges_fwd();
+    this->x = x;
+    state = x->word_mode() ? x->_bits : x->_range_count;
   }
 
   forceinline bool
   IntVarImpBwd::operator ()(void) const {
-    return c != NULL;
+    return (x != nullptr) && (state != 0);
   }
 
   forceinline void
   IntVarImpBwd::operator ++(void) {
-    if (c == b) {
-      c = NULL;
+    if (x->word_mode()) {
+      const unsigned int hi = 63U-int_var_clz(state);
+      const std::uint64_t aligned = state << (63U-hi);
+      const unsigned int n = (aligned == ~std::uint64_t(0)) ? 64U
+        : int_var_clz(~aligned);
+      const unsigned int lo = hi+1U-n;
+      state &= ~(int_var_low_mask(n) << lo);
     } else {
-      c--;
+      state--;
     }
   }
 
   forceinline int
   IntVarImpBwd::min(void) const {
-    return c->min;
+    if (x->word_mode()) {
+      const unsigned int hi = 63U-int_var_clz(state);
+      const std::uint64_t aligned = state << (63U-hi);
+      const unsigned int n = (aligned == ~std::uint64_t(0)) ? 64U
+        : int_var_clz(~aligned);
+      return static_cast<int>(static_cast<std::int64_t>(x->_base)+hi+1U-n);
+    }
+    return x->pairs()[state-1U].min;
   }
 
   forceinline int
   IntVarImpBwd::max(void) const {
-    return c->max;
+    if (x->word_mode())
+      return static_cast<int>(static_cast<std::int64_t>(x->_base)+
+                              63U-int_var_clz(state));
+    return x->pairs()[state-1U].max;
   }
 
   forceinline unsigned int
   IntVarImpBwd::width(void) const {
-    return c->width();
+    return int_var_width(min(),max());
   }
 
 
@@ -427,6 +515,47 @@ namespace Gecode { namespace Int {
   template<class I>
   forceinline ModEvent
   IntVarImp::narrow_ranges(Space& home, I& i, bool depends) {
+    if (word_mode() && depends) {
+      const int old_min = min();
+      const int old_max = max();
+      const unsigned int old_size = size();
+      RangePair local[32];
+      RangePair* out = local;
+      unsigned int n = 0;
+      unsigned int capacity = 32;
+      unsigned int s = 0;
+      while (i()) {
+        RangePair p(i.min(),i.max());
+        ++i;
+        if (p.min > p.max)
+          continue;
+        if ((n > 0) && int_var_touches(out[n-1].max,p.min)) {
+          const unsigned int old = out[n-1].width();
+          if (p.max > out[n-1].max)
+            out[n-1].max = p.max;
+          s += out[n-1].width()-old;
+          continue;
+        }
+        if (n == capacity) {
+          const unsigned int nc = next_capacity(capacity,n+1);
+          RangePair* np = resize_buffer(home,(out == local) ? nullptr : out,
+                                        (out == local) ? 0U : capacity,
+                                        (out == local) ? 0U : n,nc);
+          if (out == local)
+            for (unsigned int j=0; j<n; j++) np[j] = local[j];
+          out = np;
+          capacity = nc;
+        }
+        out[n++] = p;
+        s += p.width();
+      }
+      if (n == 0)
+        return fail(home);
+      if (out == local)
+        return commit_result(home,local,n,s,old_min,old_max);
+      return adopt_result(home,out,n,capacity,s,
+                          old_min,old_max,old_size);
+    }
     if (depends) {
       const int old_min = min();
       const int old_max = max();
@@ -522,8 +651,8 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     RangePair local[16];
-    RangePair* out = (_pairs == nullptr) ? local : _pairs;
-    unsigned int capacity = (_pairs == nullptr) ? 16U : _capacity;
+    RangePair* out = (range() || word_mode()) ? local : _pairs;
+    unsigned int capacity = (range() || word_mode()) ? 16U : _capacity;
     unsigned int n = 0;
     unsigned int s = 0;
     while (i()) {
@@ -564,6 +693,28 @@ namespace Gecode { namespace Int {
   template<class I>
   forceinline ModEvent
   IntVarImp::inter_ranges(Space& home, I& i, bool depends) {
+    if (word_mode()) {
+      const int old_min = min();
+      const int old_max = max();
+      const unsigned int old_size = size();
+      const std::uint64_t old_bits = _bits;
+      const int base = _base;
+      std::uint64_t mask = 0;
+      while (i()) {
+        const std::int64_t lo64 = std::max<std::int64_t>(
+          i.min(),static_cast<std::int64_t>(base));
+        const std::int64_t hi64 = std::min<std::int64_t>(
+          i.max(),static_cast<std::int64_t>(base)+63);
+        if (lo64 <= hi64) {
+          const unsigned int lo = static_cast<unsigned int>(lo64-base);
+          const unsigned int n = static_cast<unsigned int>(hi64-lo64+1);
+          mask |= int_var_low_mask(n) << lo;
+        }
+        ++i;
+      }
+      return commit_word(home,old_bits & mask,base,
+                         old_min,old_max,old_size);
+    }
     if (depends) {
       IntVarImpFwd j(this);
       Iter::Ranges::Inter<I,IntVarImpFwd> ij(i,j);
@@ -574,7 +725,7 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     const unsigned int old_count = _range_count;
-    if (_pairs == nullptr) {
+    if (range()) {
       while (i() && (i.max() < old_min))
         ++i;
       if (!i() || (i.min() > old_max))
@@ -757,6 +908,28 @@ namespace Gecode { namespace Int {
   template<class I>
   forceinline ModEvent
   IntVarImp::minus_ranges(Space& home, I& i, bool depends) {
+    if (word_mode()) {
+      const int old_min = min();
+      const int old_max = max();
+      const unsigned int old_size = size();
+      const std::uint64_t old_bits = _bits;
+      const int base = _base;
+      std::uint64_t mask = 0;
+      while (i()) {
+        const std::int64_t lo64 = std::max<std::int64_t>(
+          i.min(),static_cast<std::int64_t>(base));
+        const std::int64_t hi64 = std::min<std::int64_t>(
+          i.max(),static_cast<std::int64_t>(base)+63);
+        if (lo64 <= hi64) {
+          const unsigned int lo = static_cast<unsigned int>(lo64-base);
+          const unsigned int n = static_cast<unsigned int>(hi64-lo64+1);
+          mask |= int_var_low_mask(n) << lo;
+        }
+        ++i;
+      }
+      return commit_word(home,old_bits & ~mask,base,
+                         old_min,old_max,old_size);
+    }
     if (depends) {
       IntVarImpFwd j(this);
       Iter::Ranges::Diff<IntVarImpFwd,I> ij(j,i);
@@ -773,7 +946,7 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     const unsigned int old_count = _range_count;
-    if (_pairs == nullptr)
+    if (range())
       ensure_capacity(home,2);
     unsigned int read = 0;
     unsigned int n = 0;
~~~

### Disposable fault-test overlay

~~~diff
diff --git i/test/fault.cpp w/test/fault.cpp
index 92a78485e4..00b6bb8d2e 100644
--- i/test/fault.cpp
+++ w/test/fault.cpp
@@ -460,8 +460,7 @@ namespace Test { namespace Fault {
   class IntVarPairSpace : public Space {
   public:
     IntVar x;
-    IntVarPairSpace(void)
-      : x(*this,IntSet({0,1,2,5})) {}
+    explicit IntVarPairSpace(const IntSet& d) : x(*this,d) {}
     IntVarPairSpace(IntVarPairSpace& s) : Space(s) {
       x.update(*this,s.x);
     }
@@ -472,10 +471,63 @@ namespace Test { namespace Fault {
 
   bool int_var_pair_buffer_failures_are_recoverable(void) {
     FaultScope scope;
-    IntVarPairSpace source;
+    const int word_ranges[][2] = {{0,0},{2,4},{6,6}};
+    const int wide_ranges[][2] = {{0,0},{100,104},{200,200}};
+    const int wide_two[][2] = {{0,2},{100,104}};
+
+    // Word construction, cloning, and mutation allocate no pair buffer.
+    // A following wide construction must therefore consume the armed point.
+    bool still_armed = false;
+    Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
+    try {
+      IntVarPairSpace word(IntSet(word_ranges,3));
+      IntVarPairSpace* c=static_cast<IntVarPairSpace*>(word.clone());
+      Int::IntView cv(c->x);
+      (void) cv.nq(*c,3);
+      delete c;
+      IntVarPairSpace must_fail(IntSet(wide_ranges,3));
+      (void) must_fail;
+    } catch (const MemoryExhausted&) {
+      still_armed = true;
+      Support::FailPoint::reset();
+    } catch (...) {
+      Support::FailPoint::reset();
+      return false;
+    }
+    if (!still_armed)
+      return false;
+
+    // Independent replacement may move a word outside its old window and
+    // require external storage. Allocation must precede mutation.
+    IntVarPairSpace replacing(IntSet(word_ranges,3));
+    Int::IntView replacing_view(replacing.x);
+    Iter::Ranges::Array::Range replacement[]={{-100,-90},{100,110}};
+    Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
+    try {
+      Iter::Ranges::Array i(replacement,2);
+      (void) replacing_view.narrow_r(replacing,i,false);
+      Support::FailPoint::reset();
+      return false;
+    } catch (const MemoryExhausted&) {
+      Support::FailPoint::reset();
+    } catch (...) {
+      Support::FailPoint::reset();
+      return false;
+    }
+    if ((replacing.x.size()!=5) || !replacing.x.in(0) ||
+        !replacing.x.in(2) || !replacing.x.in(4) || !replacing.x.in(6))
+      return false;
+    Iter::Ranges::Array retry(replacement,2);
+    if (replacing_view.narrow_r(replacing,retry,false)==Int::ME_INT_FAILED ||
+        replacing.x.size()!=22 || replacing.x.min()!=-100 ||
+        replacing.x.max()!=110)
+      return false;
+
+    IntVarPairSpace source(IntSet(wide_two,2));
     if ((source.status() == SS_FAILED) || !source.x.in(1))
       return false;
 
+    // A wide clone allocates before publishing the clone.
     Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
     try {
       Space* failed = source.clone();
@@ -491,11 +543,13 @@ namespace Test { namespace Fault {
     if (!source.x.in(1))
       return false;
 
+    // Splitting a full external buffer grows before changing the source.
     IntVarPairSpace* clone =
       static_cast<IntVarPairSpace*>(source.clone());
+    Int::IntView clone_view(clone->x);
     Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
     try {
-      rel(*clone,clone->x,IRT_NQ,1);
+      (void) clone_view.nq(*clone,101);
       Support::FailPoint::reset();
       delete clone;
       return false;
@@ -506,13 +560,13 @@ namespace Test { namespace Fault {
       delete clone;
       return false;
     }
-    if (!clone->x.in(1)) {
+    if (!clone->x.in(101) || clone->x.size()!=8) {
       delete clone;
       return false;
     }
-    rel(*clone,clone->x,IRT_NQ,1);
+    (void) clone_view.nq(*clone,101);
     const bool ok = (clone->status() != SS_FAILED) &&
-      !clone->x.in(1) && source.x.in(1);
+      !clone->x.in(101) && source.x.in(101);
     delete clone;
     return ok;
   }
~~~

### Disposable counter overlay

~~~diff
diff --git 1/private/tmp/compact037-candidate-src/gecode/int/var-imp/int.cpp 2/private/tmp/compact037-inst-src/gecode/int/var-imp/int.cpp
index 22a41bc..8108104 100644
--- 1/private/tmp/compact037-candidate-src/gecode/int/var-imp/int.cpp
+++ 2/private/tmp/compact037-inst-src/gecode/int/var-imp/int.cpp
@@ -36,9 +36,48 @@
  */
 
 #include <gecode/int.hh>
+#include <cstdio>
 
 namespace Gecode { namespace Int {
 
+  namespace {
+    struct Compact037Counters {
+      unsigned long long construct[3]={0,0,0};
+      unsigned long long clone[3]={0,0,0};
+      unsigned long long alloc=0,grow=0,pair_bytes=0;
+      unsigned long long transition[3][3]={{0}};
+      unsigned long long popcount=0,runs=0;
+      ~Compact037Counters(void) {
+        std::fprintf(stderr,
+          "COMPACT037 {\"construct\":[%llu,%llu,%llu],"
+          "\"clone\":[%llu,%llu,%llu],\"alloc\":%llu,"
+          "\"grow\":%llu,\"pair_bytes\":%llu,"
+          "\"word_popcount\":%llu,\"word_runs\":%llu,"
+          "\"transition\":[[%llu,%llu,%llu],[%llu,%llu,%llu],"
+          "[%llu,%llu,%llu]]}\n",
+          construct[0],construct[1],construct[2],
+          clone[0],clone[1],clone[2],alloc,grow,pair_bytes,popcount,runs,
+          transition[0][0],transition[0][1],transition[0][2],
+          transition[1][0],transition[1][1],transition[1][2],
+          transition[2][0],transition[2][1],transition[2][2]);
+      }
+    } compact037;
+  }
+
+  void compact037_construct(unsigned int m,unsigned int,unsigned int) {
+    compact037.construct[m]++;
+  }
+  void compact037_clone(unsigned int m,unsigned int) { compact037.clone[m]++; }
+  void compact037_resize(unsigned int oldc,unsigned int newc) {
+    if (oldc) compact037.grow++; else compact037.alloc++;
+    compact037.pair_bytes += static_cast<unsigned long long>(newc)*8U;
+  }
+  void compact037_transition(unsigned int oldm,unsigned int newm,
+                             unsigned int pc,unsigned int r) {
+    compact037.transition[oldm][newm]++;
+    compact037.popcount+=pc; compact037.runs+=r;
+  }
+
   unsigned int
   IntVarImp::next_capacity(unsigned int current, unsigned int required) {
     if (current == 0)
@@ -134,6 +173,7 @@ namespace Gecode { namespace Int {
                                  new_min,new_max,new_size);
     if (me == ME_INT_NONE)
       return me;
+    const unsigned int old_mode=word_mode() ? 0U : (range() ? 1U : 2U);
     const std::uint64_t span_bits = bits >> lo;
     const unsigned int span = hi-lo+1U;
     const bool one_run = span_bits == int_var_low_mask(span);
@@ -152,6 +192,13 @@ namespace Gecode { namespace Int {
       dom = RangePair(new_min,new_max);
     }
     _size = new_size;
+    unsigned int nr=0; std::uint64_t rb=bits;
+    while (rb) {
+      rb >>= int_var_ctz(rb); nr++;
+      if (~rb == 0) { rb=0; break; }
+      rb >>= int_var_ctz(~rb);
+    }
+    compact037_transition(old_mode,one_run ? 1U : 0U,new_size,nr);
     assert(consistent());
     IntDelta d(delta_min,delta_max);
     return notify(home,me,d);
@@ -162,6 +209,7 @@ namespace Gecode { namespace Int {
     if ((_range_count < 2) ||
         (static_cast<std::int64_t>(dom.max)-dom.min+1 > 64))
       return;
+    const unsigned int nr = _range_count;
     const int base = dom.min;
     std::uint64_t bits = 0;
     for (unsigned int i=0; i<_range_count; i++) {
@@ -176,6 +224,7 @@ namespace Gecode { namespace Int {
     _base = base;
     _word_pad = 0;
     _range_count = 0;
+    compact037_transition(2,0,_size,nr);
   }
 
   int
@@ -676,6 +725,7 @@ namespace Gecode { namespace Int {
 #ifdef GECODE_HAS_FAULT_INJECTION
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
+        compact037_resize(_capacity,nc);
         RangePair* np = home.alloc<RangePair>(nc);
         if (idx > 0)
           std::memcpy(np,_pairs,static_cast<unsigned int>(idx)*sizeof(RangePair));
@@ -724,6 +774,7 @@ namespace Gecode { namespace Int {
         _pairs[i] = x._pairs[i];
     }
     assert(consistent());
+    compact037_clone(word_mode() ? 0U : (range() ? 1U : 2U),_size);
   }
 
   IntVarImp*
diff --git 1/private/tmp/compact037-candidate-src/gecode/int/var-imp/int.hpp 2/private/tmp/compact037-inst-src/gecode/int/var-imp/int.hpp
index 891c127..f155b59 100644
--- 1/private/tmp/compact037-candidate-src/gecode/int/var-imp/int.hpp
+++ 2/private/tmp/compact037-inst-src/gecode/int/var-imp/int.hpp
@@ -91,6 +91,7 @@ namespace Gecode { namespace Int {
 #ifdef GECODE_HAS_FAULT_INJECTION
     Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
+    compact037_resize(capacity,new_capacity);
     RangePair* np = home.alloc<RangePair>(new_capacity);
     for (unsigned int i=0; i<initialized; i++)
       np[i] = p[i];
@@ -144,6 +145,7 @@ namespace Gecode { namespace Int {
     : IntVarImpBase(home), dom(min,max), _pairs(nullptr),
       _range_count(1), _capacity(0), _size(int_var_width(min,max)) {
     assert(consistent());
+    compact037_construct(1,1,_size);
   }
 
   forceinline
@@ -175,6 +177,8 @@ namespace Gecode { namespace Int {
       }
     }
     assert(consistent());
+    compact037_construct(word_mode() ? 0U : ((_range_count==1) ? 1U : 2U),
+                         static_cast<unsigned int>(d.ranges()),_size);
   }
 
 
diff --git 1/private/tmp/compact037-candidate-src/gecode/int/var-imp.hpp 2/private/tmp/compact037-inst-src/gecode/int/var-imp.hpp
index b5c9cf3..f966cce 100644
--- 1/private/tmp/compact037-candidate-src/gecode/int/var-imp.hpp
+++ 2/private/tmp/compact037-inst-src/gecode/int/var-imp.hpp
@@ -40,6 +40,18 @@
 
 namespace Gecode { namespace Int {
 
+  GECODE_INT_EXPORT void compact037_construct(unsigned int mode,
+                                               unsigned int ranges,
+                                               unsigned int size);
+  GECODE_INT_EXPORT void compact037_clone(unsigned int mode,
+                                           unsigned int size);
+  GECODE_INT_EXPORT void compact037_resize(unsigned int old_capacity,
+                                            unsigned int new_capacity);
+  GECODE_INT_EXPORT void compact037_transition(unsigned int old_mode,
+                                                unsigned int new_mode,
+                                                unsigned int popcount,
+                                                unsigned int runs);
+
   class IntVarImp;
   class BoolVarImp;
 
~~~

### ABI probe

~~~cpp
#include <gecode/int.hh>
#include <cstdio>
using namespace Gecode;
int main() {
  std::printf("IntVarImp %zu %zu\n", sizeof(Int::IntVarImp), alignof(Int::IntVarImp));
  std::printf("IntVarImpFwd %zu %zu\n", sizeof(Int::IntVarImpFwd), alignof(Int::IntVarImpFwd));
  std::printf("IntVarImpBwd %zu %zu\n", sizeof(Int::IntVarImpBwd), alignof(Int::IntVarImpBwd));
  std::printf("IntVarRanges %zu %zu\n", sizeof(IntVarRanges), alignof(IntVarRanges));
  std::printf("IntVarValues %zu %zu\n", sizeof(IntVarValues), alignof(IntVarValues));
}
~~~

### Differential driver

~~~cpp
#include <gecode/int.hh>
#include <cstdio>
#include <string>
using namespace Gecode;

struct S : Space {
  IntVar x;
  S(const IntSet& d) : x(*this,d) {}
  S(S& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new S(*this); }
};

static void dump(const char* tag, const S& s, int me=-99) {
  std::printf("%s me=%d failed=%d min=%d max=%d size=%u range=%d assigned=%d med=%d rmin=%u rmax=%u f=",
              tag,me,s.failed(),s.x.min(),s.x.max(),s.x.size(),s.x.range(),
              s.x.assigned(),s.x.med(),s.x.regret_min(),s.x.regret_max());
  for (IntVarRanges i(s.x); i(); ++i)
    std::printf("[%d,%d]",i.min(),i.max());
  std::printf(" b=");
  Int::IntView v(s.x);
  for (Int::ViewRanges<Int::IntView> i(v); i(); ++i) {}
  Int::IntVarImpBwd b(v.varimp());
  for (; b(); ++b) std::printf("[%d,%d]",b.min(),b.max());
  std::printf(" v=");
  for (IntVarValues i(s.x); i(); ++i) std::printf("%d,",i.val());
  std::printf(" in=");
  const long long q[] = {Int::Limits::min,-65,-1,0,1,31,62,63,64,65,100,Int::Limits::max};
  for (long long n:q) std::printf("%d",s.x.in(n));
  std::printf("\n");
}

static IntSet make(const int (*p)[2], int n) { return IntSet(p,n); }

static void basics(void) {
  const int a1[][2]={{7,7}};
  const int a63[][2]={{-31,-1},{1,31}};
  const int a64[][2]={{-32,-1},{1,31}};
  const int a65[][2]={{-32,-1},{1,32}};
  const int alt[][2]={{0,0},{2,2},{4,4},{6,6},{8,8},{10,10},{12,12},{14,14},
    {16,16},{18,18},{20,20},{22,22},{24,24},{26,26},{28,28},{30,30},
    {32,32},{34,34},{36,36},{38,38},{40,40},{42,42},{44,44},{46,46},
    {48,48},{50,50},{52,52},{54,54},{56,56},{58,58},{60,60},{62,63}};
  const int limlo[][2]={{Int::Limits::min,Int::Limits::min+2},{Int::Limits::min+5,Int::Limits::min+63}};
  const int limhi[][2]={{Int::Limits::max-63,Int::Limits::max-5},{Int::Limits::max-2,Int::Limits::max}};
  S s1(make(a1,1)); dump("width1",s1);
  S s63(make(a63,2)); dump("width63",s63);
  S s64(make(a64,2)); dump("width64",s64);
  S s65(make(a65,2)); dump("width65",s65);
  S sa(make(alt,32)); dump("alternating",sa);
  S sl(make(limlo,2)); dump("limit-lo",sl);
  S sh(make(limhi,2)); dump("limit-hi",sh);
  S* c=static_cast<S*>(sa.clone());
  Int::IntView cv(c->x); int me=cv.nq(*c,10); dump("clone-mutated",*c,me); dump("clone-source",sa);
  delete c;
}

static void scalars(void) {
  const int p[][2]={{-10,-8},{-5,5},{8,20},{30,40}};
  S s(make(p,4)); Int::IntView x(s.x); dump("scalar-start",s);
  dump("scalar-gq",s,x.gq(s,-3));
  dump("scalar-lq",s,x.lq(s,18));
  dump("scalar-nq-internal",s,x.nq(s,2));
  dump("scalar-nq-hole",s,x.nq(s,7));
  dump("scalar-eq",s,x.eq(s,8));
  S f(make(p,4)); Int::IntView y(f.x); dump("scalar-fail",f,y.eq(f,7));
}

template<class Apply>
static void independent(const char* tag, Apply apply) {
  const int p[][2]={{0,9},{20,29},{40,49},{60,69}};
  Iter::Ranges::Array::Range q[]={{1,2},{4,6},{21,25},{41,45},{61,65}};
  S s(make(p,4)); Int::IntView x(s.x); Iter::Ranges::Array i(q,5);
  dump(tag,s,apply(x,s,i));
}

static void iterator_families(void) {
  independent("narrow-r-0",[](Int::IntView& x,S& s,auto& i){return x.narrow_r(s,i,false);});
  independent("inter-r-0", [](Int::IntView& x,S& s,auto& i){return x.inter_r(s,i,false);});
  independent("minus-r-0", [](Int::IntView& x,S& s,auto& i){return x.minus_r(s,i,false);});
  const int p[][2]={{0,9},{20,29},{40,49},{60,69}};
  int vals[]={1,1,3,5,21,23,41,43,61,63};
  for (int k=0;k<3;k++) {
    S s(make(p,4)); Int::IntView x(s.x); Iter::Values::Array i(vals,10);
    int me = (k==0) ? x.narrow_v(s,i,false) : (k==1) ? x.inter_v(s,i,false) : x.minus_v(s,i,false);
    dump((k==0)?"narrow-v-0":(k==1)?"inter-v-0":"minus-v-0",s,me);
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewRanges<Int::IntView> i(x);
    dump("narrow-r-1",s,x.narrow_r(s,i,true));
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewRanges<Int::IntView> i(x);
    dump("inter-r-1",s,x.inter_r(s,i,true));
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewRanges<Int::IntView> i(x);
    int me=x.minus_r(s,i,true); std::printf("minus-r-1 me=%d failed=%d\n",me,s.failed());
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewValues<Int::IntView> i(x);
    dump("narrow-v-1",s,x.narrow_v(s,i,true));
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewValues<Int::IntView> i(x);
    dump("inter-v-1",s,x.inter_v(s,i,true));
  }
  {
    S s(make(p,4)); Int::IntView x(s.x); Int::ViewValues<Int::IntView> i(x);
    int me=x.minus_v(s,i,true); std::printf("minus-v-1 me=%d failed=%d\n",me,s.failed());
  }
}

static void conversions(void) {
  const int p[][2]={{0,2},{5,7},{10,12}};
  S s(make(p,3)); Int::IntView x(s.x); dump("conv-word",s);
  Iter::Ranges::Array::Range far[]={{100,101},{104,105}};
  Iter::Ranges::Array a(far,2); dump("conv-rebase",s,x.narrow_r(s,a,false));
  Iter::Ranges::Array::Range wide[]={{-100,-90},{100,110}};
  Iter::Ranges::Array b(wide,2); dump("conv-pairs",s,x.narrow_r(s,b,false));
  Iter::Ranges::Array::Range narrow[]={{-95,-94},{-90,-90}};
  Iter::Ranges::Array c(narrow,2); dump("conv-back-word",s,x.narrow_r(s,c,false));
  Iter::Ranges::Array::Range one[]={{-94,-91}};
  Iter::Ranges::Array d(one,1); dump("conv-bounds",s,x.narrow_r(s,d,false));
}

static void patterns(void) {
  std::uint64_t z=0x9e3779b97f4a7c15ULL;
  for (int t=0;t<512;t++) {
    z ^= z << 7; z ^= z >> 9; z ^= z << 8;
    std::uint64_t bits=z | 1ULL | (1ULL<<63);
    int p[32][2]; int n=0;
    for (int k=0;k<64;) {
      if (((bits>>k)&1U)==0) { k++; continue; }
      int lo=k;
      while ((k+1<64) && ((bits>>(k+1))&1U)) k++;
      p[n][0]=-20+lo; p[n][1]=-20+k; n++; k++;
    }
    S s(make(p,n));
    std::printf("pattern-%d ",t); dump("p",s);
  }
}

int main(void) { basics(); scalars(); iterator_families(); conversions(); patterns(); }
~~~

### Fixed-work benchmark

~~~cpp
#include <gecode/int.hh>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <libproc.h>
#include <sys/resource.h>
#include <unistd.h>
#include <vector>

using namespace Gecode;

struct RawRanges {
  const int* p; int n;
  bool operator()(void) const { return n>0; }
  void operator++(void) { p+=2; --n; }
  int min(void) const { return p[0]; }
  int max(void) const { return p[1]; }
  unsigned int width(void) const {
    return static_cast<unsigned int>(p[1])-static_cast<unsigned int>(p[0])+1U;
  }
};

class BenchSpace : public Space {
public:
  IntVarArray x;
  BenchSpace(int n,const IntSet& d) : x(*this,n,d) {}
  BenchSpace(BenchSpace& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new BenchSpace(*this); }
};

static uint64_t instructions(void) {
  rusage_info_v4 ru{};
  if (proc_pid_rusage(getpid(),RUSAGE_INFO_V4,
                      reinterpret_cast<rusage_info_t*>(&ru))) return 0;
  return ru.ri_instructions;
}

int main(int argc,char** argv) {
  if (argc!=4) return 2;
  const char* op=argv[1];
  const int ranges=std::atoi(argv[2]);
  const int batches=std::atoi(argv[3]);
  if ((ranges<1)||(batches<1)) return 2;
  const bool singleton=std::strcmp(op,"front_delete")==0;
  std::vector<int> raw;
  raw.reserve(2*ranges);
  for (int k=0;k<ranges;k++) {
    const int stride = (ranges <= 16) ? 4 : 256;
    const int width = singleton ? 0 : ((ranges == 1) ? 127 :
                                       ((ranges <= 16) ? 1 : 127));
    raw.push_back(k*stride);
    raw.push_back(k*stride+width);
  }
  RawRanges rr{raw.data(),ranges};
  IntSet d(rr);
  const int variables=std::min(8192,262144/ranges);
  uint64_t total_ins=0,total_checksum=0,total_units=0;
  double total_ns=0;

  for (int batch=-1;batch<batches;batch++) {
    uint64_t checksum=0,units=0;
    const uint64_t i0=instructions();
    const auto t0=std::chrono::steady_clock::now();
    if (std::strcmp(op,"construct")==0) {
      for (int rep=0;rep<8;rep++) {
        BenchSpace* s=new BenchSpace(variables,d);
        checksum += static_cast<unsigned int>(s->status());
        checksum += s->x[0].size()+s->x[variables-1].max();
        delete s;
      }
      units=static_cast<uint64_t>(8)*variables;
    } else {
      BenchSpace* s=new BenchSpace(variables,d);
      if (s->status()==SS_FAILED) return 4;
      if (std::strcmp(op,"query")==0) {
        for (int rep=0;rep<64;rep++) for (int j=0;j<variables;j++) {
          const IntVar& x=s->x[j];
          checksum += x.min()+x.max()+x.size()+x.med()+
            x.regret_min()+x.regret_max()+x.in(x.med());
        }
        units=static_cast<uint64_t>(64)*variables;
      } else if (std::strcmp(op,"iterate")==0) {
        for (int rep=0;rep<64;rep++) for (int j=0;j<variables;j++)
          for (IntVarRanges i(s->x[j]);i();++i)
            checksum += static_cast<unsigned int>(i.min())+
              static_cast<unsigned int>(i.max());
        units=static_cast<uint64_t>(64)*variables*ranges;
      } else if (std::strcmp(op,"clone")==0) {
        for (int rep=0;rep<32;rep++) {
          BenchSpace* c=static_cast<BenchSpace*>(s->clone());
          checksum += c->x[0].size(); delete c;
        }
        units=32;
      } else if (std::strcmp(op,"clone_first")==0) {
        for (int rep=0;rep<16;rep++) {
          BenchSpace* c=static_cast<BenchSpace*>(s->clone());
          Int::IntView x(c->x[0]);
          checksum += static_cast<unsigned int>(x.nq(*c,c->x[0].min()+1));
          checksum += c->x[0].size(); delete c;
        }
        units=16;
      } else {
        for (int j=0;j<variables;j++) {
          Int::IntView x(s->x[j]);
          if (std::strcmp(op,"split_collapse")==0) {
            checksum += static_cast<unsigned int>(x.nq(*s,64));
            checksum += static_cast<unsigned int>(x.gq(*s,65));
          } else if (std::strcmp(op,"front_delete")==0) {
            checksum += static_cast<unsigned int>(x.nq(*s,0));
          } else if (std::strcmp(op,"drop_first")==0) {
            checksum += static_cast<unsigned int>(x.gq(*s,256));
          } else return 3;
        }
        units=variables;
      }
      checksum += s->x[0].size()+s->x[0].min()+s->x[0].max();
      delete s;
    }
    const auto t1=std::chrono::steady_clock::now();
    const uint64_t i1=instructions();
    if (batch>=0) {
      total_ins+=i1-i0;
      total_ns+=std::chrono::duration<double,std::nano>(t1-t0).count();
      total_checksum+=checksum;
      total_units+=units;
    }
  }
  std::printf("{\"op\":\"%s\",\"ranges\":%d,\"variables\":%d,"
              "\"batches\":%d,\"units\":%llu,\"ns\":%.0f,"
              "\"instructions\":%llu,\"checksum\":%llu}\n",
              op,ranges,variables,batches,
              static_cast<unsigned long long>(total_units),total_ns,
              static_cast<unsigned long long>(total_ins),
              static_cast<unsigned long long>(total_checksum));
  return 0;
}
~~~

### All-family iterator benchmark

~~~cpp
#include <gecode/int.hh>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <libproc.h>
#include <sys/resource.h>
#include <unistd.h>
#include <vector>

using namespace Gecode;

struct RawRanges {
  const int* p; int n;
  bool operator()(void) const { return n>0; }
  void operator++(void) { p+=2; --n; }
  int min(void) const { return p[0]; }
  int max(void) const { return p[1]; }
  unsigned int width(void) const {
    return static_cast<unsigned int>(p[1])-static_cast<unsigned int>(p[0])+1U;
  }
};

class BenchSpace : public Space {
public:
  IntVarArray x;
  BenchSpace(int n,const IntSet& d) : x(*this,n,d) {}
  BenchSpace(BenchSpace& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new BenchSpace(*this); }
};

static uint64_t instructions(void) {
  rusage_info_v4 ru{};
  if (proc_pid_rusage(getpid(),RUSAGE_INFO_V4,
                      reinterpret_cast<rusage_info_t*>(&ru)))
    return 0;
  return ru.ri_instructions;
}

int main(int argc,char** argv) {
  if (argc != 5) return 2;
  const char* family=argv[1];
  const bool depends=std::atoi(argv[2]) != 0;
  const int ranges=std::atoi(argv[3]);
  const int batches=std::atoi(argv[4]);
  if ((ranges<1) || (batches<1)) return 2;
  const char* valid[]={"narrow_r","inter_r","minus_r",
                       "narrow_v","inter_v","minus_v"};
  bool known=false;
  for (const char* v : valid) known |= std::strcmp(family,v)==0;
  if (!known) return 3;

  std::vector<int> domain, range_args, value_args;
  domain.reserve(2*ranges); range_args.reserve(2*ranges);
  value_args.reserve(ranges);
  const bool minus=std::strncmp(family,"minus",5)==0;
  for (int k=0;k<ranges;k++) {
    const int base=k*4;
    domain.push_back(base); domain.push_back(base+1);
    const int selected=base+(minus?0:1);
    range_args.push_back(selected); range_args.push_back(selected);
    value_args.push_back(selected);
  }
  RawRanges dr{domain.data(),ranges};
  IntSet d(dr);
  const int variables=std::min(4096,131072/ranges);
  const int repeats=8;
  uint64_t total_ins=0,total_checksum=0,total_units=0;
  double total_ns=0;

  for (int batch=-1;batch<batches;batch++) {
    std::vector<BenchSpace*> spaces;
    spaces.reserve(repeats);
    for (int rep=0;rep<repeats;rep++) {
      BenchSpace* s=new BenchSpace(variables,d);
      if (s->status()==SS_FAILED) return 4;
      spaces.push_back(s);
    }
    const uint64_t i0=instructions();
    const auto t0=std::chrono::steady_clock::now();
    uint64_t checksum=0;
    for (BenchSpace* s : spaces) {
      for (int j=0;j<variables;j++) {
        Int::IntView x(s->x[j]);
        ModEvent me=Int::ME_INT_FAILED;
        if (family[std::strlen(family)-1]=='r') {
          RawRanges rr{range_args.data(),ranges};
          if (family[0]=='n') me=x.narrow_r(*s,rr,depends);
          else if (family[0]=='i') me=x.inter_r(*s,rr,depends);
          else me=x.minus_r(*s,rr,depends);
        } else {
          Iter::Values::Array vi(value_args.data(),ranges);
          if (family[0]=='n') me=x.narrow_v(*s,vi,depends);
          else if (family[0]=='i') me=x.inter_v(*s,vi,depends);
          else me=x.minus_v(*s,vi,depends);
        }
        checksum += static_cast<unsigned int>(me);
      }
    }
    const auto t1=std::chrono::steady_clock::now();
    const uint64_t i1=instructions();
    for (BenchSpace* s : spaces) {
      for (int j=0;j<variables;j++)
        checksum += s->x[j].size()+s->x[j].min()+s->x[j].max();
      delete s;
    }
    if (batch>=0) {
      total_ins += i1-i0;
      total_ns += std::chrono::duration<double,std::nano>(t1-t0).count();
      total_checksum += checksum;
      total_units += static_cast<uint64_t>(repeats)*variables;
    }
  }
  std::printf("{\"family\":\"%s\",\"depends\":%d,\"ranges\":%d,"
              "\"variables\":%d,\"batches\":%d,\"units\":%llu,"
              "\"ns\":%.0f,\"instructions\":%llu,\"checksum\":%llu}\n",
              family,depends?1:0,ranges,variables,batches,
              static_cast<unsigned long long>(total_units),total_ns,
              static_cast<unsigned long long>(total_ins),
              static_cast<unsigned long long>(total_checksum));
  return 0;
}
~~~

### Counter hand-trace driver

~~~cpp
#include <gecode/int.hh>
#include <cstdio>
#include <cstring>

using namespace Gecode;

class One : public Space {
public:
  IntVar x;
  explicit One(const IntSet& d) : x(*this,d) {}
  One(One& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new One(*this); }
};

static void domain(const char* label,One& s,ModEvent me) {
  std::printf("%s me=%d status=%d ranges=",label,static_cast<int>(me),
              static_cast<int>(s.status()));
  if (!s.failed())
    for (IntVarRanges i(s.x);i();++i)
      std::printf("[%d,%d]",i.min(),i.max());
  std::printf("\n");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const char* trace=argv[1];
  if (std::strcmp(trace,"word_paths")==0) {
    const int a[][2]={{0,0},{2,4},{6,6}};
    One source(IntSet(a,3));
    One* clone=static_cast<One*>(source.clone());
    Int::IntView x(clone->x);
    domain("word-nq",*clone,x.nq(*clone,3));
    domain("word-bounds",*clone,x.lq(*clone,2));
    domain("word-source",source,Int::ME_INT_NONE);
    delete clone;
  } else if (std::strcmp(trace,"external_to_word")==0) {
    const int a[][2]={{0,0},{2,4},{200,200}};
    One s(IntSet(a,3)); Int::IntView x(s.x);
    domain(trace,s,x.lq(s,4));
  } else if (std::strcmp(trace,"external_growth")==0) {
    const int a[][2]={{0,2},{100,104}};
    One s(IntSet(a,2)); Int::IntView x(s.x);
    domain(trace,s,x.nq(s,101));
  } else if (std::strcmp(trace,"bounds_two")==0) {
    One s(IntSet(0,4)); Int::IntView x(s.x);
    domain(trace,s,x.nq(s,2));
  } else if (std::strcmp(trace,"clone_two_split")==0) {
    const int a[][2]={{0,0},{2,4}};
    One source(IntSet(a,2));
    One* clone=static_cast<One*>(source.clone());
    Int::IntView x(clone->x);
    domain("clone",*clone,x.nq(*clone,3));
    domain("source",source,Int::ME_INT_NONE);
    delete clone;
  } else if (std::strcmp(trace,"external_two_bounds")==0) {
    const int a[][2]={{0,0},{2,2},{4,4},{6,6}};
    One s(IntSet(a,4)); Int::IntView x(s.x);
    domain("external-to-inline",s,x.lq(s,2));
    domain("inline-to-bounds",s,x.nq(s,2));
  } else if (std::strcmp(trace,"failure")==0) {
    One s(IntSet(7,7)); Int::IntView x(s.x);
    domain(trace,s,x.nq(s,7));
  } else if (std::strcmp(trace,"dependent_append")==0) {
    One s(IntSet(0,4)); Int::IntView x(s.x);
    Iter::Ranges::Array::Range a[]={{0,0},{2,2},{4,4}};
    Iter::Ranges::Array i(a,3);
    domain(trace,s,x.narrow_r(s,i,true));
  } else if (std::strcmp(trace,"rescue_overflow")==0) {
    const int a[][2]={{0,9},{20,29},{40,49},{60,69}};
    One s(IntSet(a,4)); Int::IntView x(s.x);
    Iter::Ranges::Array::Range r[]={{2,2},{5,5},{22,22},{25,25},
                                    {42,42},{45,45},{62,62},{65,65}};
    Iter::Ranges::Array i(r,8);
    domain(trace,s,x.minus_r(s,i,false));
  } else return 3;
  return 0;
}
~~~

### Noinline code-generation probe

~~~cpp
#include <gecode/int.hh>
#include <cstdint>
using namespace Gecode;

struct ProbeRanges {
  const int* p; int n;
  bool operator()() const { return n != 0; }
  void operator++() { p += 2; --n; }
  int min() const { return p[0]; }
  int max() const { return p[1]; }
  unsigned int width() const {
    return static_cast<unsigned int>(p[1])-static_cast<unsigned int>(p[0])+1U;
  }
};

extern "C" __attribute__((noinline)) bool c037_member(const IntVar& x,int v) {
  return x.in(v);
}
extern "C" __attribute__((noinline)) std::uint64_t c037_queries(const IntVar& x) {
  return static_cast<unsigned int>(x.med()) + x.size() +
    static_cast<unsigned int>(x.regret_min()) +
    static_cast<unsigned int>(x.regret_max());
}
extern "C" __attribute__((noinline)) std::uint64_t c037_fwd(const IntVar& x) {
  std::uint64_t s=0; for (IntVarRanges i(x); i(); ++i) s += i.min()+i.max();
  return s;
}
extern "C" __attribute__((noinline)) std::uint64_t c037_bwd(const IntVar& x) {
  std::uint64_t s=0; Int::IntVarImpBwd i(x.varimp());
  for (; i(); ++i) s += i.min()+i.max(); return s;
}
extern "C" __attribute__((noinline)) ModEvent c037_nq(Space& h,IntVar& x,int v) {
  return Int::IntView(x).nq(h,v);
}
extern "C" __attribute__((noinline)) ModEvent c037_inter(Space& h,IntVar& x,
                                                          const int* p,int n,
                                                          bool depends) {
  ProbeRanges r{p,n}; return Int::IntView(x).inter_r(h,r,depends);
}
~~~

### Microbenchmark runner

~~~sh
#!/bin/zsh
set -eu
echo 'suite\top\tshape\tpair\torder\tvariant\tjson'
run_one() {
  local suite=$1 op=$2 shape=$3 pair=$4 order=$5 variant=$6 exe=$7 build=$8
  local out
  if [[ $suite == fixed ]]; then
    out=$(env DYLD_LIBRARY_PATH=$build $exe $op $shape 1)
  else
    local depends=${op##*:}; local family=${op%%:*}
    out=$(env DYLD_LIBRARY_PATH=$build $exe $family $depends $shape 1)
  fi
  print -r -- "$suite\t$op\t$shape\t$pair\t$order\t$variant\t$out"
}
for suite in fixed iterator; do
  if [[ $suite == fixed ]]; then
    ops=(construct query iterate clone clone_first)
    shapes=(1 16 64 512)
  else
    ops=(narrow_r:0 narrow_r:1 inter_r:0 inter_r:1 minus_r:0 minus_r:1 narrow_v:0 narrow_v:1 inter_v:0 inter_v:1 minus_v:0 minus_v:1)
    shapes=(16 64 512)
  fi
  for op in $ops; do for shape in $shapes; do for pair in 1 2 3 4 5; do
    if (( pair % 2 )); then order=current,candidate; else order=candidate,current; fi
    for variant in ${(s:,:)order}; do
      if [[ $variant == current ]]; then build=/private/tmp/compact037-current-build; else build=/private/tmp/compact037-candidate-build; fi
      if [[ $suite == fixed ]]; then exe=/private/tmp/compact037-fixed-$variant; else exe=/private/tmp/compact037-iterator-$variant; fi
      run_one $suite $op $shape $pair $order $variant $exe $build
    done
  done; done; done
done
~~~

### Microbenchmark analyzer

~~~python
#!/usr/bin/env python3
import json, statistics, sys
from collections import defaultdict

rows=[]
with open(sys.argv[1]) as f:
    next(f)
    for line in f:
        suite,op,shape,pair,order,variant,payload=line.rstrip().split('\\t',6)
        rows.append((suite,op,int(shape),int(pair),variant,json.loads(payload)))

groups=defaultdict(lambda: defaultdict(list))
for suite,op,shape,pair,variant,payload in rows:
    groups[(suite,op,shape)][variant].append(payload)

print('suite\top\tshape\tcurrent_ins\tcandidate_ins\tins_delta_pct\tcurrent_ns\tcandidate_ns\tns_delta_pct\tchecksum_match')
for key in sorted(groups):
    g=groups[key]
    ci=statistics.median(x['instructions'] for x in g['current'])
    ai=statistics.median(x['instructions'] for x in g['candidate'])
    ct=statistics.median(x['ns'] for x in g['current'])
    at=statistics.median(x['ns'] for x in g['candidate'])
    checksum={x['checksum'] for x in g['current']+g['candidate']}
    print(*key,ci,ai,f'{(ai/ci-1)*100:+.3f}',ct,at,
          f'{(at/ct-1)*100:+.3f}',len(checksum)==1,sep='\t')
~~~

### Model campaign runner

~~~sh
#!/bin/sh
set -eu
printf 'model\tcd\tad\tpair\torder\tvariant\tinstructions\truntime_ms\tpropagations\tnodes\tfailures\tsolutions\tcontent_digest\tsemantic_digest\n'
run_one() {
  model=$1; cdv=$2; adv=$3; pair=$4; order=$5; variant=$6
  build=/private/tmp/compact037-${variant}-build
  extra=
  if test "$model" = black-hole; then extra='-propagation reified'; fi
  out=$(/usr/bin/time -lp env DYLD_LIBRARY_PATH="$build" "$build/bin/$model" \
    -threads 1 -seed 1 -solutions 1 -interrupt false \
    -c-d "$cdv" -a-d "$adv" -time 30000 -mode solution $extra 2>&1)
  instructions=$(printf '%s\n' "$out" | awk '/instructions retired/{print $1; exit}')
  runtime=$(printf '%s\n' "$out" | sed -n 's/.*(\([0-9.]*\) ms).*/\1/p' | head -1)
  propagations=$(printf '%s\n' "$out" | awk '/propagations:/{print $2; exit}')
  nodes=$(printf '%s\n' "$out" | awk '/nodes:/{print $2; exit}')
  failures=$(printf '%s\n' "$out" | awk '/failures:/{print $2; exit}')
  solutions=$(printf '%s\n' "$out" | awk '/solutions:/{print $2; exit}')
  content=$(printf '%s\n' "$out" | awk '/^Initial$/{exit} {print}' | shasum -a 256 | awk '{print $1}')
  semantic=$(printf '%s\t%s\t%s\t%s\n' "$propagations" "$nodes" "$failures" "$solutions" | shasum -a 256 | awk '{print $1}')
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$model" "$cdv" "$adv" "$pair" "$order" "$variant" "$instructions" "$runtime" \
    "$propagations" "$nodes" "$failures" "$solutions" "$content" "$semantic"
}
for model in alpha black-hole; do
  for setting in 1:1 8:2 32:33; do
    cdv=${setting%:*}; adv=${setting#*:}
    run_one "$model" "$cdv" "$adv" 0 warmup current >/dev/null
    run_one "$model" "$cdv" "$adv" 0 warmup candidate >/dev/null
    pair=1
    while test "$pair" -le 9; do
      if test $((pair % 2)) -eq 1; then order=current,candidate; first=current; second=candidate
      else order=candidate,current; first=candidate; second=current; fi
      run_one "$model" "$cdv" "$adv" "$pair" "$order" "$first"
      run_one "$model" "$cdv" "$adv" "$pair" "$order" "$second"
      pair=$((pair+1))
    done
  done
done
~~~

### Model analyzer

~~~python
#!/usr/bin/env python3
import csv, statistics, sys
from collections import defaultdict

rows=list(csv.DictReader(open(sys.argv[1]),delimiter='\t'))
groups=defaultdict(list)
for r in rows:
    groups[(r['model'],r['cd'],r['ad'],r['variant'])].append(r)
print('model\tsetting\tcurrent_ins\tcandidate_ins\tins_delta_pct\tcurrent_ms\tcandidate_ms\tms_delta_pct\tsemantic_match')
for model in ('alpha','black-hole'):
  for cd,ad in (('1','1'),('8','2'),('32','33')):
    c=groups[(model,cd,ad,'current')]; a=groups[(model,cd,ad,'candidate')]
    ci=statistics.median(int(r['instructions']) for r in c)
    ai=statistics.median(int(r['instructions']) for r in a)
    ct=statistics.median(float(r['runtime_ms']) for r in c)
    at=statistics.median(float(r['runtime_ms']) for r in a)
    semantic=(len({r['content_digest'] for r in c+a})==1 and
              len({r['semantic_digest'] for r in c+a})==1 and
              len({(r['propagations'],r['nodes'],r['failures'],r['solutions']) for r in c+a})==1)
    print(model,f'{cd}/{ad}',ci,ai,f'{(ai/ci-1)*100:+.3f}',
          f'{ct:.3f}',f'{at:.3f}',f'{(at/ct-1)*100:+.3f}',semantic,sep='\t')
~~~

### Raw 108-row model campaign

~~~tsv
model	cd	ad	pair	order	variant	instructions	runtime_ms	propagations	nodes	failures	solutions	content_digest	semantic_digest
alpha	1	1	1	current,candidate	current	129049948	6.856	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	1	current,candidate	candidate	126899301	6.065	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	2	candidate,current	candidate	126913062	6.099	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	2	candidate,current	current	128755221	6.673	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	3	current,candidate	current	128782909	6.679	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	3	current,candidate	candidate	127133030	6.261	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	4	candidate,current	candidate	126875587	6.073	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	4	candidate,current	current	128755957	6.699	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	5	current,candidate	current	130478089	6.675	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	5	current,candidate	candidate	127004221	6.089	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	6	candidate,current	candidate	126874641	6.099	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	6	candidate,current	current	128749302	6.674	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	7	current,candidate	current	128722529	6.699	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	7	current,candidate	candidate	126854597	6.196	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	8	candidate,current	candidate	129024287	6.093	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	8	candidate,current	current	128767903	6.672	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	9	current,candidate	current	128784471	6.678	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	1	1	9	current,candidate	candidate	126946974	6.100	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	7dd0653fd29f2e0ed4fa3053ae84bb5a0a495bed6366ebf0f18b35894a39a586
alpha	8	2	1	current,candidate	current	135856605	6.825	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	1	current,candidate	candidate	134925829	6.385	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	2	candidate,current	candidate	134930897	6.395	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	2	candidate,current	current	135804779	6.842	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	3	current,candidate	current	135843966	6.823	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	3	current,candidate	candidate	134934371	6.400	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	4	candidate,current	candidate	134916321	6.425	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	4	candidate,current	current	135853848	6.838	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	5	current,candidate	current	136817160	6.822	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	5	current,candidate	candidate	135052194	6.456	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	6	candidate,current	candidate	134987682	6.423	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	6	candidate,current	current	135932523	7.052	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	7	current,candidate	current	135818538	6.874	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	7	current,candidate	candidate	134894382	6.386	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	8	candidate,current	candidate	134979289	6.387	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	8	candidate,current	current	135836806	6.818	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	9	current,candidate	current	135849867	6.813	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	8	2	9	current,candidate	candidate	134958904	6.411	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	ad45e427f8e5f42aff456b4bb45626a95e29636c8649a4d27c9eb7a4eb40070d
alpha	32	33	1	current,candidate	current	189278521	11.290	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	1	current,candidate	candidate	193542902	10.785	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	2	candidate,current	candidate	193476197	10.721	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	2	candidate,current	current	189237834	10.971	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	3	current,candidate	current	189220417	11.034	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	3	current,candidate	candidate	193664863	10.907	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	4	candidate,current	candidate	193478553	10.738	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	4	candidate,current	current	189209357	10.971	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	5	current,candidate	current	189209459	10.982	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	5	current,candidate	candidate	193509439	10.792	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	6	candidate,current	candidate	193539476	10.780	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	6	candidate,current	current	189263305	10.990	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	7	current,candidate	current	189244906	11.163	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	7	current,candidate	candidate	193511847	10.738	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	8	candidate,current	candidate	193551346	10.746	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	8	candidate,current	current	189273396	11.019	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	9	current,candidate	current	189253319	11.016	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
alpha	32	33	9	current,candidate	candidate	193700296	10.920	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	f0faeacf25066afe1fe96fe47d10c3d7d2a76a84db8b84e328185517361c5856
black-hole	1	1	1	current,candidate	current	202963684	18.499	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	1	current,candidate	candidate	231223126	20.507	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	2	candidate,current	candidate	232213787	20.462	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	2	candidate,current	current	202855392	18.518	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	3	current,candidate	current	202881179	18.448	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	3	current,candidate	candidate	231350911	20.517	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	4	candidate,current	candidate	231302078	20.474	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	4	candidate,current	current	203002190	18.581	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	5	current,candidate	current	203048527	18.500	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	5	current,candidate	candidate	231374781	20.576	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	6	candidate,current	candidate	231304562	20.624	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	6	candidate,current	current	204002095	18.496	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	7	current,candidate	current	202942694	18.649	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	7	current,candidate	candidate	231354703	20.515	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	8	candidate,current	candidate	231243022	20.467	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	8	candidate,current	current	203076383	18.538	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	9	current,candidate	current	202962152	18.520	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	1	1	9	current,candidate	candidate	231417097	20.547	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	3161bc78d14f5dff70bf62d31cd55ae227fcf289bc84083be4fa215c3b95cd76
black-hole	8	2	1	current,candidate	current	258331155	25.521	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	1	current,candidate	candidate	302607187	28.770	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	2	candidate,current	candidate	302576309	28.815	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	2	candidate,current	current	258362893	25.535	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	3	current,candidate	current	258426410	25.534	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	3	current,candidate	candidate	302608495	28.743	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	4	candidate,current	candidate	302917503	29.319	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	4	candidate,current	current	258593063	25.783	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	5	current,candidate	current	258485797	25.670	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	5	current,candidate	candidate	302777268	28.867	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	6	candidate,current	candidate	302818462	28.798	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	6	candidate,current	current	258366513	25.416	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	7	current,candidate	current	258494703	25.523	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	7	current,candidate	candidate	302562244	28.783	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	8	candidate,current	candidate	302801152	28.811	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	8	candidate,current	current	258368693	25.409	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	9	current,candidate	current	258517253	25.839	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	8	2	9	current,candidate	candidate	302665334	28.721	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	cb5714a2297d2131b43b8424d1b0b731f16807037126c9f77a3fc5384d20d059
black-hole	32	33	1	current,candidate	current	446755806	53.015	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	1	current,candidate	candidate	513327026	56.515	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	2	candidate,current	candidate	513439300	56.385	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	2	candidate,current	current	446781996	53.467	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	3	current,candidate	current	446819591	52.970	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	3	current,candidate	candidate	513410987	56.359	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	4	candidate,current	candidate	513654283	56.081	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	4	candidate,current	current	447162510	54.011	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	5	current,candidate	current	446720794	53.599	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	5	current,candidate	candidate	513422127	56.063	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	6	candidate,current	candidate	513337849	55.889	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	6	candidate,current	current	446795534	53.047	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	7	current,candidate	current	446771972	53.139	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	7	current,candidate	candidate	513450552	56.435	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	8	candidate,current	candidate	513589765	57.586	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	8	candidate,current	current	447013091	53.482	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	9	current,candidate	current	448239859	52.961	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
black-hole	32	33	9	current,candidate	candidate	513434907	56.364	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	7740332beaa4db81c1e2afc9c3d6865e0eca0661ab55ddbd208256ee362feecb
~~~

### Raw 560-row fixed-work campaign

~~~text
suite	op	shape	pair	order	variant	json
fixed\tconstruct\t1\t1\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":206000,"instructions":2173056,"checksum":2048}
fixed\tconstruct\t1\t1\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":227041,"instructions":2369681,"checksum":2048}
fixed\tconstruct\t1\t2\tcandidate,current\tcandidate\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":218917,"instructions":2369681,"checksum":2048}
fixed\tconstruct\t1\t2\tcandidate,current\tcurrent\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":214541,"instructions":2173056,"checksum":2048}
fixed\tconstruct\t1\t3\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":205083,"instructions":2173056,"checksum":2048}
fixed\tconstruct\t1\t3\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":218375,"instructions":2369681,"checksum":2048}
fixed\tconstruct\t1\t4\tcandidate,current\tcandidate\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":218584,"instructions":2369681,"checksum":2048}
fixed\tconstruct\t1\t4\tcandidate,current\tcurrent\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":205750,"instructions":2173056,"checksum":2048}
fixed\tconstruct\t1\t5\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":205875,"instructions":2173056,"checksum":2048}
fixed\tconstruct\t1\t5\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":1,"variables":8192,"batches":1,"units":65536,"ns":217959,"instructions":2369681,"checksum":2048}
fixed\tconstruct\t16\t1\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":915333,"instructions":7089446,"checksum":752}
fixed\tconstruct\t16\t1\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":1497500,"instructions":23537729,"checksum":752}
fixed\tconstruct\t16\t2\tcandidate,current\tcandidate\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":1494917,"instructions":23537729,"checksum":752}
fixed\tconstruct\t16\t2\tcandidate,current\tcurrent\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":856625,"instructions":7008128,"checksum":752}
fixed\tconstruct\t16\t3\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":859708,"instructions":7008128,"checksum":752}
fixed\tconstruct\t16\t3\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":1494459,"instructions":23537729,"checksum":752}
fixed\tconstruct\t16\t4\tcandidate,current\tcandidate\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":1494542,"instructions":23537729,"checksum":752}
fixed\tconstruct\t16\t4\tcandidate,current\tcurrent\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":860250,"instructions":7008159,"checksum":752}
fixed\tconstruct\t16\t5\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":858500,"instructions":7008128,"checksum":752}
fixed\tconstruct\t16\t5\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":16,"variables":8192,"batches":1,"units":65536,"ns":1495625,"instructions":23537729,"checksum":752}
fixed\tconstruct\t64\t1\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":865875,"instructions":5066432,"checksum":195584}
fixed\tconstruct\t64\t1\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":1670209,"instructions":26527593,"checksum":195584}
fixed\tconstruct\t64\t2\tcandidate,current\tcandidate\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":1671292,"instructions":26528721,"checksum":195584}
fixed\tconstruct\t64\t2\tcandidate,current\tcurrent\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":865625,"instructions":5066432,"checksum":195584}
fixed\tconstruct\t64\t3\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":865334,"instructions":5066432,"checksum":195584}
fixed\tconstruct\t64\t3\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":1670000,"instructions":26527593,"checksum":195584}
fixed\tconstruct\t64\t4\tcandidate,current\tcandidate\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":1671209,"instructions":26527643,"checksum":195584}
fixed\tconstruct\t64\t4\tcandidate,current\tcurrent\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":869250,"instructions":5066432,"checksum":195584}
fixed\tconstruct\t64\t5\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":874583,"instructions":5066432,"checksum":195584}
fixed\tconstruct\t64\t5\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":64,"variables":4096,"batches":1,"units":32768,"ns":1693125,"instructions":26533677,"checksum":195584}
fixed\tconstruct\t512\t1\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":496709,"instructions":2541032,"checksum":1571840}
fixed\tconstruct\t512\t1\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":1417166,"instructions":24030825,"checksum":1571840}
fixed\tconstruct\t512\t2\tcandidate,current\tcandidate\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":1420292,"instructions":24034295,"checksum":1571840}
fixed\tconstruct\t512\t2\tcandidate,current\tcurrent\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":506584,"instructions":2545481,"checksum":1571840}
fixed\tconstruct\t512\t3\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":500083,"instructions":2541032,"checksum":1571840}
fixed\tconstruct\t512\t3\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":1417625,"instructions":24030825,"checksum":1571840}
fixed\tconstruct\t512\t4\tcandidate,current\tcandidate\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":1417000,"instructions":24030825,"checksum":1571840}
fixed\tconstruct\t512\t4\tcandidate,current\tcurrent\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":495750,"instructions":2541032,"checksum":1571840}
fixed\tconstruct\t512\t5\tcurrent,candidate\tcurrent\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":495083,"instructions":2541032,"checksum":1571840}
fixed\tconstruct\t512\t5\tcurrent,candidate\tcandidate\t{"op":"construct","ranges":512,"variables":512,"batches":1,"units":4096,"ns":1432791,"instructions":24038514,"checksum":1571840}
fixed\tquery\t1\t1\tcurrent,candidate\tcurrent\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2612750,"instructions":30733402,"checksum":168296703}
fixed\tquery\t1\t1\tcurrent,candidate\tcandidate\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2188000,"instructions":32850248,"checksum":168296703}
fixed\tquery\t1\t2\tcandidate,current\tcandidate\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2188625,"instructions":32850285,"checksum":168296703}
fixed\tquery\t1\t2\tcandidate,current\tcurrent\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2608458,"instructions":30733256,"checksum":168296703}
fixed\tquery\t1\t3\tcurrent,candidate\tcurrent\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2607584,"instructions":30734948,"checksum":168296703}
fixed\tquery\t1\t3\tcurrent,candidate\tcandidate\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2186417,"instructions":32849993,"checksum":168296703}
fixed\tquery\t1\t4\tcandidate,current\tcandidate\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2189375,"instructions":32851365,"checksum":168296703}
fixed\tquery\t1\t4\tcandidate,current\tcurrent\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2608208,"instructions":30733340,"checksum":168296703}
fixed\tquery\t1\t5\tcurrent,candidate\tcurrent\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2608084,"instructions":30732513,"checksum":168296703}
fixed\tquery\t1\t5\tcurrent,candidate\tcandidate\t{"op":"query","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":2181583,"instructions":32849790,"checksum":168296703}
fixed\tquery\t16\t1\tcurrent,candidate\tcurrent\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":9580666,"instructions":140389220,"checksum":65536093}
fixed\tquery\t16\t1\tcurrent,candidate\tcandidate\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":11763416,"instructions":123058338,"checksum":65536093}
fixed\tquery\t16\t2\tcandidate,current\tcandidate\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":11774417,"instructions":123069284,"checksum":65536093}
fixed\tquery\t16\t2\tcandidate,current\tcurrent\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":9667625,"instructions":140404529,"checksum":65536093}
fixed\tquery\t16\t3\tcurrent,candidate\tcurrent\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":9587750,"instructions":140393144,"checksum":65536093}
fixed\tquery\t16\t3\tcurrent,candidate\tcandidate\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":11761833,"instructions":123057295,"checksum":65536093}
fixed\tquery\t16\t4\tcandidate,current\tcandidate\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":11763417,"instructions":123057150,"checksum":65536093}
fixed\tquery\t16\t4\tcandidate,current\tcurrent\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":9618417,"instructions":140406105,"checksum":65536093}
fixed\tquery\t16\t5\tcurrent,candidate\tcurrent\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":9587709,"instructions":140399923,"checksum":65536093}
fixed\tquery\t16\t5\tcurrent,candidate\tcandidate\t{"op":"query","ranges":16,"variables":8192,"batches":1,"units":524288,"ns":11765667,"instructions":123057183,"checksum":65536093}
fixed\tquery\t64\t1\tcurrent,candidate\tcurrent\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":13980542,"instructions":188379032,"checksum":8523112319}
fixed\tquery\t64\t1\tcurrent,candidate\tcandidate\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14362042,"instructions":192896570,"checksum":8523112319}
fixed\tquery\t64\t2\tcandidate,current\tcandidate\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14374125,"instructions":192896223,"checksum":8523112319}
fixed\tquery\t64\t2\tcandidate,current\tcurrent\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":13988458,"instructions":188378628,"checksum":8523112319}
fixed\tquery\t64\t3\tcurrent,candidate\tcurrent\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":13979917,"instructions":188378869,"checksum":8523112319}
fixed\tquery\t64\t3\tcurrent,candidate\tcandidate\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14370917,"instructions":192896699,"checksum":8523112319}
fixed\tquery\t64\t4\tcandidate,current\tcandidate\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14381375,"instructions":192899071,"checksum":8523112319}
fixed\tquery\t64\t4\tcandidate,current\tcurrent\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":13998125,"instructions":188381781,"checksum":8523112319}
fixed\tquery\t64\t5\tcurrent,candidate\tcurrent\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14358333,"instructions":188626154,"checksum":8523112319}
fixed\tquery\t64\t5\tcurrent,candidate\tcandidate\t{"op":"query","ranges":64,"variables":4096,"batches":1,"units":262144,"ns":14561375,"instructions":192955939,"checksum":8523112319}
fixed\tquery\t512\t1\tcurrent,candidate\tcurrent\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":11002083,"instructions":156833405,"checksum":8581775231}
fixed\tquery\t512\t1\tcurrent,candidate\tcandidate\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":11021958,"instructions":159746848,"checksum":8581775231}
fixed\tquery\t512\t2\tcandidate,current\tcandidate\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":11006041,"instructions":159746945,"checksum":8581775231}
fixed\tquery\t512\t2\tcandidate,current\tcurrent\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":10996167,"instructions":156846703,"checksum":8581775231}
fixed\tquery\t512\t3\tcurrent,candidate\tcurrent\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":10994541,"instructions":156831259,"checksum":8581775231}
fixed\tquery\t512\t3\tcurrent,candidate\tcandidate\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":11001542,"instructions":159746793,"checksum":8581775231}
fixed\tquery\t512\t4\tcandidate,current\tcandidate\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":10984667,"instructions":159747268,"checksum":8581775231}
fixed\tquery\t512\t4\tcandidate,current\tcurrent\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":10956875,"instructions":156831430,"checksum":8581775231}
fixed\tquery\t512\t5\tcurrent,candidate\tcurrent\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":10971625,"instructions":156831201,"checksum":8581775231}
fixed\tquery\t512\t5\tcurrent,candidate\tcandidate\t{"op":"query","ranges":512,"variables":512,"batches":1,"units":32768,"ns":11005916,"instructions":159756113,"checksum":8581775231}
fixed\titerate\t1\t1\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":947333,"instructions":15524176,"checksum":66584831}
fixed\titerate\t1\t1\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":629583,"instructions":6635612,"checksum":66584831}
fixed\titerate\t1\t2\tcandidate,current\tcandidate\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":632791,"instructions":6635473,"checksum":66584831}
fixed\titerate\t1\t2\tcandidate,current\tcurrent\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":945958,"instructions":15535361,"checksum":66584831}
fixed\titerate\t1\t3\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":942500,"instructions":15524175,"checksum":66584831}
fixed\titerate\t1\t3\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":633250,"instructions":6635586,"checksum":66584831}
fixed\titerate\t1\t4\tcandidate,current\tcandidate\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":633666,"instructions":6646066,"checksum":66584831}
fixed\titerate\t1\t4\tcandidate,current\tcurrent\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":945417,"instructions":15523809,"checksum":66584831}
fixed\titerate\t1\t5\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":940292,"instructions":15524023,"checksum":66584831}
fixed\titerate\t1\t5\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":1,"variables":8192,"batches":1,"units":524288,"ns":634542,"instructions":6635752,"checksum":66584831}
fixed\titerate\t16\t1\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":5282541,"instructions":37104420,"checksum":511705181}
fixed\titerate\t16\t1\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":26000292,"instructions":143509290,"checksum":511705181}
fixed\titerate\t16\t2\tcandidate,current\tcandidate\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":26019250,"instructions":143524506,"checksum":511705181}
fixed\titerate\t16\t2\tcandidate,current\tcurrent\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":5303625,"instructions":37100353,"checksum":511705181}
fixed\titerate\t16\t3\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":5259875,"instructions":37099594,"checksum":511705181}
fixed\titerate\t16\t3\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":25955041,"instructions":143522089,"checksum":511705181}
fixed\titerate\t16\t4\tcandidate,current\tcandidate\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":25939042,"instructions":143509083,"checksum":511705181}
fixed\titerate\t16\t4\tcandidate,current\tcurrent\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":5261250,"instructions":37109531,"checksum":511705181}
fixed\titerate\t16\t5\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":5262042,"instructions":37104861,"checksum":511705181}
fixed\titerate\t16\t5\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":16,"variables":8192,"batches":1,"units":8388608,"ns":25991208,"instructions":143558611,"checksum":511705181}
fixed\titerate\t64\t1\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3571375,"instructions":36068236,"checksum":272713670527}
fixed\titerate\t64\t1\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3574167,"instructions":36129811,"checksum":272713670527}
fixed\titerate\t64\t2\tcandidate,current\tcandidate\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3629875,"instructions":36129247,"checksum":272713670527}
fixed\titerate\t64\t2\tcandidate,current\tcurrent\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3570416,"instructions":36068286,"checksum":272713670527}
fixed\titerate\t64\t3\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3579417,"instructions":36068141,"checksum":272713670527}
fixed\titerate\t64\t3\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3571083,"instructions":36132872,"checksum":272713670527}
fixed\titerate\t64\t4\tcandidate,current\tcandidate\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3589083,"instructions":36132783,"checksum":272713670527}
fixed\titerate\t64\t4\tcandidate,current\tcurrent\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3612666,"instructions":36081164,"checksum":272713670527}
fixed\titerate\t64\t5\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3567208,"instructions":36072129,"checksum":272713670527}
fixed\titerate\t64\t5\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":64,"variables":4096,"batches":1,"units":16777216,"ns":3572583,"instructions":36129511,"checksum":272713670527}
fixed\titerate\t512\t1\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3091958,"instructions":24983390,"checksum":2196859191167}
fixed\titerate\t512\t1\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3161583,"instructions":27332482,"checksum":2196859191167}
fixed\titerate\t512\t2\tcandidate,current\tcandidate\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3173458,"instructions":27331319,"checksum":2196859191167}
fixed\titerate\t512\t2\tcandidate,current\tcurrent\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3080167,"instructions":24972720,"checksum":2196859191167}
fixed\titerate\t512\t3\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3095167,"instructions":24972824,"checksum":2196859191167}
fixed\titerate\t512\t3\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3173417,"instructions":27331394,"checksum":2196859191167}
fixed\titerate\t512\t4\tcandidate,current\tcandidate\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3185500,"instructions":27335154,"checksum":2196859191167}
fixed\titerate\t512\t4\tcandidate,current\tcurrent\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3087875,"instructions":24972890,"checksum":2196859191167}
fixed\titerate\t512\t5\tcurrent,candidate\tcurrent\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3091958,"instructions":24972828,"checksum":2196859191167}
fixed\titerate\t512\t5\tcurrent,candidate\tcandidate\t{"op":"iterate","ranges":512,"variables":512,"batches":1,"units":16777216,"ns":3162500,"instructions":27331342,"checksum":2196859191167}
fixed\tclone\t1\t1\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2385542,"instructions":17986056,"checksum":4351}
fixed\tclone\t1\t1\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2415834,"instructions":18085490,"checksum":4351}
fixed\tclone\t1\t2\tcandidate,current\tcandidate\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2397791,"instructions":18099217,"checksum":4351}
fixed\tclone\t1\t2\tcandidate,current\tcurrent\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2401959,"instructions":17995022,"checksum":4351}
fixed\tclone\t1\t3\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2370417,"instructions":17986259,"checksum":4351}
fixed\tclone\t1\t3\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2317125,"instructions":18010794,"checksum":4351}
fixed\tclone\t1\t4\tcandidate,current\tcandidate\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2382125,"instructions":18010681,"checksum":4351}
fixed\tclone\t1\t4\tcandidate,current\tcurrent\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2427125,"instructions":17986072,"checksum":4351}
fixed\tclone\t1\t5\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2444542,"instructions":17986142,"checksum":4351}
fixed\tclone\t1\t5\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":1,"variables":8192,"batches":1,"units":32,"ns":2328083,"instructions":18013841,"checksum":4351}
fixed\tclone\t16\t1\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":5907167,"instructions":56278471,"checksum":1117}
fixed\tclone\t16\t1\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":2660750,"instructions":21972323,"checksum":1117}
fixed\tclone\t16\t2\tcandidate,current\tcandidate\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":2671625,"instructions":21972427,"checksum":1117}
fixed\tclone\t16\t2\tcandidate,current\tcurrent\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":5914750,"instructions":56284936,"checksum":1117}
fixed\tclone\t16\t3\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":5922500,"instructions":56513234,"checksum":1117}
fixed\tclone\t16\t3\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":2657416,"instructions":21975869,"checksum":1117}
fixed\tclone\t16\t4\tcandidate,current\tcandidate\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":2666917,"instructions":21972433,"checksum":1117}
fixed\tclone\t16\t4\tcandidate,current\tcurrent\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":5934500,"instructions":56281601,"checksum":1117}
fixed\tclone\t16\t5\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":5914000,"instructions":56278479,"checksum":1117}
fixed\tclone\t16\t5\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":16,"variables":8192,"batches":1,"units":32,"ns":2658458,"instructions":21972317,"checksum":1117}
fixed\tclone\t64\t1\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8820667,"instructions":80090099,"checksum":286591}
fixed\tclone\t64\t1\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8819708,"instructions":82703382,"checksum":286591}
fixed\tclone\t64\t2\tcandidate,current\tcandidate\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8858750,"instructions":82696666,"checksum":286591}
fixed\tclone\t64\t2\tcandidate,current\tcurrent\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8725666,"instructions":80011687,"checksum":286591}
fixed\tclone\t64\t3\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8739208,"instructions":80017950,"checksum":286591}
fixed\tclone\t64\t3\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8949208,"instructions":82696814,"checksum":286591}
fixed\tclone\t64\t4\tcandidate,current\tcandidate\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8860584,"instructions":82696666,"checksum":286591}
fixed\tclone\t64\t4\tcandidate,current\tcurrent\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8726541,"instructions":80012092,"checksum":286591}
fixed\tclone\t64\t5\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8857417,"instructions":80112199,"checksum":286591}
fixed\tclone\t64\t5\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":64,"variables":4096,"batches":1,"units":32,"ns":8830250,"instructions":82696834,"checksum":286591}
fixed\tclone\t512\t1\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6631084,"instructions":70786567,"checksum":2293631}
fixed\tclone\t512\t1\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6746500,"instructions":73475100,"checksum":2293631}
fixed\tclone\t512\t2\tcandidate,current\tcandidate\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6755708,"instructions":73471754,"checksum":2293631}
fixed\tclone\t512\t2\tcandidate,current\tcurrent\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6617584,"instructions":70792513,"checksum":2293631}
fixed\tclone\t512\t3\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6635167,"instructions":70796750,"checksum":2293631}
fixed\tclone\t512\t3\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6761000,"instructions":73475100,"checksum":2293631}
fixed\tclone\t512\t4\tcandidate,current\tcandidate\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6748292,"instructions":73475024,"checksum":2293631}
fixed\tclone\t512\t4\tcandidate,current\tcurrent\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6635333,"instructions":70783362,"checksum":2293631}
fixed\tclone\t512\t5\tcurrent,candidate\tcurrent\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6664833,"instructions":70793377,"checksum":2293631}
fixed\tclone\t512\t5\tcurrent,candidate\tcandidate\t{"op":"clone","ranges":512,"variables":512,"batches":1,"units":32,"ns":6754917,"instructions":73471826,"checksum":2293631}
fixed\tclone_first\t1\t1\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1200542,"instructions":9141487,"checksum":2335}
fixed\tclone_first\t1\t1\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1173000,"instructions":9166258,"checksum":2335}
fixed\tclone_first\t1\t2\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1176625,"instructions":9166154,"checksum":2335}
fixed\tclone_first\t1\t2\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1200291,"instructions":9141328,"checksum":2335}
fixed\tclone_first\t1\t3\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1203334,"instructions":9141439,"checksum":2335}
fixed\tclone_first\t1\t3\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1172708,"instructions":9166327,"checksum":2335}
fixed\tclone_first\t1\t4\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1172167,"instructions":9166173,"checksum":2335}
fixed\tclone_first\t1\t4\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1200083,"instructions":9141365,"checksum":2335}
fixed\tclone_first\t1\t5\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1200625,"instructions":9141439,"checksum":2335}
fixed\tclone_first\t1\t5\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":1,"variables":8192,"batches":1,"units":16,"ns":1174042,"instructions":9166160,"checksum":2335}
fixed\tclone_first\t16\t1\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":3011958,"instructions":28594711,"checksum":637}
fixed\tclone_first\t16\t1\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":1426791,"instructions":12468259,"checksum":637}
fixed\tclone_first\t16\t2\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":1419791,"instructions":12468202,"checksum":637}
fixed\tclone_first\t16\t2\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":3013042,"instructions":28594876,"checksum":637}
fixed\tclone_first\t16\t3\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":3010250,"instructions":28594711,"checksum":637}
fixed\tclone_first\t16\t3\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":1419625,"instructions":12468215,"checksum":637}
fixed\tclone_first\t16\t4\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":1420459,"instructions":12468276,"checksum":637}
fixed\tclone_first\t16\t4\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":3020792,"instructions":28594648,"checksum":637}
fixed\tclone_first\t16\t5\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":3015416,"instructions":28594632,"checksum":637}
fixed\tclone_first\t16\t5\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":16,"variables":8192,"batches":1,"units":16,"ns":1419500,"instructions":12468276,"checksum":637}
fixed\tclone_first\t64\t1\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4428750,"instructions":40339134,"checksum":155551}
fixed\tclone_first\t64\t1\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4523458,"instructions":43033453,"checksum":155551}
fixed\tclone_first\t64\t2\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4511833,"instructions":43023264,"checksum":155551}
fixed\tclone_first\t64\t2\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4431625,"instructions":40342467,"checksum":155551}
fixed\tclone_first\t64\t3\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4460750,"instructions":40339220,"checksum":155551}
fixed\tclone_first\t64\t3\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4515792,"instructions":43023336,"checksum":155551}
fixed\tclone_first\t64\t4\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4515417,"instructions":43024301,"checksum":155551}
fixed\tclone_first\t64\t4\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4421750,"instructions":40339256,"checksum":155551}
fixed\tclone_first\t64\t5\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4414000,"instructions":40342486,"checksum":155551}
fixed\tclone_first\t64\t5\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":64,"variables":4096,"batches":1,"units":16,"ns":4517083,"instructions":43023324,"checksum":155551}
fixed\tclone_first\t512\t1\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3356208,"instructions":35580359,"checksum":1245087}
fixed\tclone_first\t512\t1\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3475167,"instructions":38268066,"checksum":1245087}
fixed\tclone_first\t512\t2\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3478041,"instructions":38267970,"checksum":1245087}
fixed\tclone_first\t512\t2\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3360958,"instructions":35583587,"checksum":1245087}
fixed\tclone_first\t512\t3\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3422334,"instructions":35695299,"checksum":1245087}
fixed\tclone_first\t512\t3\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3474541,"instructions":38267923,"checksum":1245087}
fixed\tclone_first\t512\t4\tcandidate,current\tcandidate\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3491958,"instructions":38271184,"checksum":1245087}
fixed\tclone_first\t512\t4\tcandidate,current\tcurrent\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3354292,"instructions":35580501,"checksum":1245087}
fixed\tclone_first\t512\t5\tcurrent,candidate\tcurrent\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3391334,"instructions":35580366,"checksum":1245087}
fixed\tclone_first\t512\t5\tcurrent,candidate\tcandidate\t{"op":"clone_first","ranges":512,"variables":512,"batches":1,"units":16,"ns":3508750,"instructions":38270012,"checksum":1245087}
iterator\tnarrow_r:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1117375,"instructions":19699531,"checksum":2621440}
iterator\tnarrow_r:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1781959,"instructions":28671697,"checksum":2621440}
iterator\tnarrow_r:0\t16\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1781500,"instructions":28676555,"checksum":2621440}
iterator\tnarrow_r:0\t16\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1112250,"instructions":19699506,"checksum":2621440}
iterator\tnarrow_r:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1111667,"instructions":19699506,"checksum":2621440}
iterator\tnarrow_r:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1780625,"instructions":28676575,"checksum":2621440}
iterator\tnarrow_r:0\t16\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1781167,"instructions":28676564,"checksum":2621440}
iterator\tnarrow_r:0\t16\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1115042,"instructions":19703004,"checksum":2621440}
iterator\tnarrow_r:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1133666,"instructions":19719537,"checksum":2621440}
iterator\tnarrow_r:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1942875,"instructions":28780066,"checksum":2621440}
iterator\tnarrow_r:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1813709,"instructions":31877696,"checksum":5242880}
iterator\tnarrow_r:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1843916,"instructions":32139875,"checksum":5242880}
iterator\tnarrow_r:0\t64\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1858833,"instructions":32139925,"checksum":5242880}
iterator\tnarrow_r:0\t64\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1820959,"instructions":31880951,"checksum":5242880}
iterator\tnarrow_r:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1809791,"instructions":31877658,"checksum":5242880}
iterator\tnarrow_r:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1838834,"instructions":32139850,"checksum":5242880}
iterator\tnarrow_r:0\t64\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1839000,"instructions":32139839,"checksum":5242880}
iterator\tnarrow_r:0\t64\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1811542,"instructions":31877707,"checksum":5242880}
iterator\tnarrow_r:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1810959,"instructions":31877696,"checksum":5242880}
iterator\tnarrow_r:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":1838667,"instructions":32139871,"checksum":5242880}
iterator\tnarrow_r:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1705667,"instructions":29687602,"checksum":5242880}
iterator\tnarrow_r:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1712583,"instructions":29708874,"checksum":5242880}
iterator\tnarrow_r:0\t512\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1717291,"instructions":29717055,"checksum":5242880}
iterator\tnarrow_r:0\t512\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1704125,"instructions":29687602,"checksum":5242880}
iterator\tnarrow_r:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1701542,"instructions":29687602,"checksum":5242880}
iterator\tnarrow_r:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1710375,"instructions":29708895,"checksum":5242880}
iterator\tnarrow_r:0\t512\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1715708,"instructions":29717055,"checksum":5242880}
iterator\tnarrow_r:0\t512\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1697500,"instructions":29687602,"checksum":5242880}
iterator\tnarrow_r:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1697709,"instructions":29687602,"checksum":5242880}
iterator\tnarrow_r:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":1711000,"instructions":29717066,"checksum":5242880}
iterator\tnarrow_r:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3354083,"instructions":44759838,"checksum":2621440}
iterator\tnarrow_r:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1678417,"instructions":27175487,"checksum":2621440}
iterator\tnarrow_r:1\t16\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1675334,"instructions":27170609,"checksum":2621440}
iterator\tnarrow_r:1\t16\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3367291,"instructions":44746750,"checksum":2621440}
iterator\tnarrow_r:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3369833,"instructions":44756591,"checksum":2621440}
iterator\tnarrow_r:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1680625,"instructions":27175487,"checksum":2621440}
iterator\tnarrow_r:1\t16\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1675416,"instructions":27170609,"checksum":2621440}
iterator\tnarrow_r:1\t16\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3367125,"instructions":44763135,"checksum":2621440}
iterator\tnarrow_r:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3354500,"instructions":44753294,"checksum":2621440}
iterator\tnarrow_r:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1678750,"instructions":27175487,"checksum":2621440}
iterator\tnarrow_r:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6020541,"instructions":67716601,"checksum":5242880}
iterator\tnarrow_r:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6410042,"instructions":68428518,"checksum":5242880}
iterator\tnarrow_r:1\t64\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6218167,"instructions":68397708,"checksum":5242880}
iterator\tnarrow_r:1\t64\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6089583,"instructions":67670557,"checksum":5242880}
iterator\tnarrow_r:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6088750,"instructions":67662256,"checksum":5242880}
iterator\tnarrow_r:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6146250,"instructions":68050887,"checksum":5242880}
iterator\tnarrow_r:1\t64\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6131875,"instructions":68037820,"checksum":5242880}
iterator\tnarrow_r:1\t64\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6035708,"instructions":67674142,"checksum":5242880}
iterator\tnarrow_r:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6152292,"instructions":67693713,"checksum":5242880}
iterator\tnarrow_r:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6080875,"instructions":68057431,"checksum":5242880}
iterator\tnarrow_r:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5156041,"instructions":55372832,"checksum":5242880}
iterator\tnarrow_r:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5159291,"instructions":55447973,"checksum":5242880}
iterator\tnarrow_r:1\t512\t2\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5119042,"instructions":55402173,"checksum":5242880}
iterator\tnarrow_r:1\t512\t2\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5097458,"instructions":55351594,"checksum":5242880}
iterator\tnarrow_r:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5295625,"instructions":55437707,"checksum":5242880}
iterator\tnarrow_r:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5163291,"instructions":55409786,"checksum":5242880}
iterator\tnarrow_r:1\t512\t4\tcandidate,current\tcandidate\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5145791,"instructions":55365946,"checksum":5242880}
iterator\tnarrow_r:1\t512\t4\tcandidate,current\tcurrent\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5187291,"instructions":55389592,"checksum":5242880}
iterator\tnarrow_r:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5195291,"instructions":55631329,"checksum":5242880}
iterator\tnarrow_r:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5105459,"instructions":55379034,"checksum":5242880}
iterator\tinter_r:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2683375,"instructions":42805813,"checksum":2621440}
iterator\tinter_r:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1121625,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:0\t16\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1127291,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:0\t16\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2702625,"instructions":42805824,"checksum":2621440}
iterator\tinter_r:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2706875,"instructions":42805899,"checksum":2621440}
iterator\tinter_r:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1125667,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:0\t16\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1127708,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:0\t16\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2675500,"instructions":42805824,"checksum":2621440}
iterator\tinter_r:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2702459,"instructions":42936885,"checksum":2621440}
iterator\tinter_r:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1123875,"instructions":12490570,"checksum":2621440}
iterator\tinter_r:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4314667,"instructions":76453707,"checksum":5242880}
iterator\tinter_r:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4348500,"instructions":77879089,"checksum":5242880}
iterator\tinter_r:0\t64\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4348833,"instructions":77880217,"checksum":5242880}
iterator\tinter_r:0\t64\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4305667,"instructions":76454810,"checksum":5242880}
iterator\tinter_r:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4289041,"instructions":76519218,"checksum":5242880}
iterator\tinter_r:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4352958,"instructions":77879089,"checksum":5242880}
iterator\tinter_r:0\t64\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4349833,"instructions":77879089,"checksum":5242880}
iterator\tinter_r:0\t64\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4281375,"instructions":76453682,"checksum":5242880}
iterator\tinter_r:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4298625,"instructions":76453682,"checksum":5242880}
iterator\tinter_r:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":4347417,"instructions":77879089,"checksum":5242880}
iterator\tinter_r:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4012792,"instructions":73787186,"checksum":5242880}
iterator\tinter_r:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4080458,"instructions":74882865,"checksum":5242880}
iterator\tinter_r:0\t512\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4087333,"instructions":74883993,"checksum":5242880}
iterator\tinter_r:0\t512\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4009625,"instructions":73787211,"checksum":5242880}
iterator\tinter_r:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4020792,"instructions":73787186,"checksum":5242880}
iterator\tinter_r:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4094875,"instructions":74882865,"checksum":5242880}
iterator\tinter_r:0\t512\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4098875,"instructions":74888670,"checksum":5242880}
iterator\tinter_r:0\t512\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4012000,"instructions":73787186,"checksum":5242880}
iterator\tinter_r:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4003667,"instructions":73787186,"checksum":5242880}
iterator\tinter_r:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4141250,"instructions":74977765,"checksum":5242880}
iterator\tinter_r:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4217875,"instructions":66009910,"checksum":2621440}
iterator\tinter_r:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1124000,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:1\t16\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1123000,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:1\t16\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4256417,"instructions":65959653,"checksum":2621440}
iterator\tinter_r:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4207667,"instructions":65891926,"checksum":2621440}
iterator\tinter_r:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1124500,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:1\t16\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1124000,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:1\t16\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4212375,"instructions":65905014,"checksum":2621440}
iterator\tinter_r:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4209667,"instructions":65885382,"checksum":2621440}
iterator\tinter_r:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1125917,"instructions":12490545,"checksum":2621440}
iterator\tinter_r:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7834208,"instructions":107359363,"checksum":5242880}
iterator\tinter_r:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10764625,"instructions":158212464,"checksum":5242880}
iterator\tinter_r:1\t64\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10562042,"instructions":158022034,"checksum":5242880}
iterator\tinter_r:1\t64\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7746666,"instructions":107346859,"checksum":5242880}
iterator\tinter_r:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7707291,"instructions":107333187,"checksum":5242880}
iterator\tinter_r:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10576334,"instructions":158054743,"checksum":5242880}
iterator\tinter_r:1\t64\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10594375,"instructions":158022034,"checksum":5242880}
iterator\tinter_r:1\t64\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7712709,"instructions":107293923,"checksum":5242880}
iterator\tinter_r:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7724541,"instructions":107310283,"checksum":5242880}
iterator\tinter_r:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10704041,"instructions":158038383,"checksum":5242880}
iterator\tinter_r:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7093208,"instructions":94293629,"checksum":5242880}
iterator\tinter_r:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9964083,"instructions":144644418,"checksum":5242880}
iterator\tinter_r:1\t512\t2\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9718666,"instructions":144655520,"checksum":5242880}
iterator\tinter_r:1\t512\t2\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7036083,"instructions":94280323,"checksum":5242880}
iterator\tinter_r:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7034500,"instructions":94280321,"checksum":5242880}
iterator\tinter_r:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9658417,"instructions":144642703,"checksum":5242880}
iterator\tinter_r:1\t512\t4\tcandidate,current\tcandidate\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9766500,"instructions":144722940,"checksum":5242880}
iterator\tinter_r:1\t512\t4\tcandidate,current\tcurrent\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7124000,"instructions":94281971,"checksum":5242880}
iterator\tinter_r:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7112875,"instructions":94263963,"checksum":5242880}
iterator\tinter_r:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"inter_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9657375,"instructions":144636170,"checksum":5242880}
iterator\tminus_r:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3909542,"instructions":53581618,"checksum":2621440}
iterator\tminus_r:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1080458,"instructions":17209137,"checksum":2621440}
iterator\tminus_r:0\t16\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1080333,"instructions":17209137,"checksum":2621440}
iterator\tminus_r:0\t16\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3912750,"instructions":53581618,"checksum":2621440}
iterator\tminus_r:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3924375,"instructions":53712690,"checksum":2621440}
iterator\tminus_r:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1080667,"instructions":17209137,"checksum":2621440}
iterator\tminus_r:0\t16\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1080500,"instructions":17209137,"checksum":2621440}
iterator\tminus_r:0\t16\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3914958,"instructions":53582459,"checksum":2621440}
iterator\tminus_r:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3937292,"instructions":53585082,"checksum":2621440}
iterator\tminus_r:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1085916,"instructions":17209137,"checksum":2621440}
iterator\tminus_r:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6512708,"instructions":95999794,"checksum":5242880}
iterator\tminus_r:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6528084,"instructions":97380916,"checksum":5242880}
iterator\tminus_r:0\t64\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6528541,"instructions":97380916,"checksum":5242880}
iterator\tminus_r:0\t64\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6512333,"instructions":95999794,"checksum":5242880}
iterator\tminus_r:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6524291,"instructions":95999794,"checksum":5242880}
iterator\tminus_r:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6552208,"instructions":97384186,"checksum":5242880}
iterator\tminus_r:0\t64\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6679042,"instructions":97703241,"checksum":5242880}
iterator\tminus_r:0\t64\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6535917,"instructions":96004672,"checksum":5242880}
iterator\tminus_r:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6585334,"instructions":96015433,"checksum":5242880}
iterator\tminus_r:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":6669666,"instructions":97447412,"checksum":5242880}
iterator\tminus_r:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6183791,"instructions":92757533,"checksum":5242880}
iterator\tminus_r:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6219083,"instructions":93839935,"checksum":5242880}
iterator\tminus_r:0\t512\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6265125,"instructions":93843974,"checksum":5242880}
iterator\tminus_r:0\t512\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6243833,"instructions":92754037,"checksum":5242880}
iterator\tminus_r:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6195541,"instructions":92745547,"checksum":5242880}
iterator\tminus_r:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6167542,"instructions":93839946,"checksum":5242880}
iterator\tminus_r:0\t512\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6168542,"instructions":93839946,"checksum":5242880}
iterator\tminus_r:0\t512\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6145292,"instructions":92747624,"checksum":5242880}
iterator\tminus_r:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6145625,"instructions":92745522,"checksum":5242880}
iterator\tminus_r:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":6173833,"instructions":93839946,"checksum":5242880}
iterator\tminus_r:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4163375,"instructions":65508526,"checksum":2621440}
iterator\tminus_r:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":824000,"instructions":11048753,"checksum":2621440}
iterator\tminus_r:1\t16\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":824042,"instructions":11048753,"checksum":2621440}
iterator\tminus_r:1\t16\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4146875,"instructions":65488894,"checksum":2621440}
iterator\tminus_r:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4187458,"instructions":65508526,"checksum":2621440}
iterator\tminus_r:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":824167,"instructions":11048753,"checksum":2621440}
iterator\tminus_r:1\t16\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":824250,"instructions":11048753,"checksum":2621440}
iterator\tminus_r:1\t16\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4190875,"instructions":65505254,"checksum":2621440}
iterator\tminus_r:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4183875,"instructions":65505254,"checksum":2621440}
iterator\tminus_r:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":823500,"instructions":11048753,"checksum":2621440}
iterator\tminus_r:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7883875,"instructions":108077584,"checksum":5242880}
iterator\tminus_r:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8831625,"instructions":132617140,"checksum":5242880}
iterator\tminus_r:1\t64\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8888417,"instructions":132616935,"checksum":5242880}
iterator\tminus_r:1\t64\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7721625,"instructions":107995080,"checksum":5242880}
iterator\tminus_r:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7680667,"instructions":107942632,"checksum":5242880}
iterator\tminus_r:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8836833,"instructions":132636896,"checksum":5242880}
iterator\tminus_r:1\t64\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8827000,"instructions":132600575,"checksum":5242880}
iterator\tminus_r:1\t64\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7716917,"instructions":107922279,"checksum":5242880}
iterator\tminus_r:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":7662708,"instructions":107916488,"checksum":5242880}
iterator\tminus_r:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8858375,"instructions":132620216,"checksum":5242880}
iterator\tminus_r:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7398417,"instructions":95268308,"checksum":5242880}
iterator\tminus_r:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8537417,"instructions":119471522,"checksum":5242880}
iterator\tminus_r:1\t512\t2\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10618959,"instructions":122892969,"checksum":5242880}
iterator\tminus_r:1\t512\t2\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7626625,"instructions":95487746,"checksum":5242880}
iterator\tminus_r:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8179292,"instructions":95397414,"checksum":5242880}
iterator\tminus_r:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8825459,"instructions":119490007,"checksum":5242880}
iterator\tminus_r:1\t512\t4\tcandidate,current\tcandidate\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8806708,"instructions":119563674,"checksum":5242880}
iterator\tminus_r:1\t512\t4\tcandidate,current\tcurrent\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7434042,"instructions":95190198,"checksum":5242880}
iterator\tminus_r:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8090000,"instructions":96641418,"checksum":5242880}
iterator\tminus_r:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"minus_r","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9788541,"instructions":121905428,"checksum":5242880}
iterator\tnarrow_v:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2832625,"instructions":50070364,"checksum":2621440}
iterator\tnarrow_v:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1388792,"instructions":25171609,"checksum":2621440}
iterator\tnarrow_v:0\t16\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360792,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:0\t16\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2782167,"instructions":49982016,"checksum":2621440}
iterator\tnarrow_v:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2783250,"instructions":49982005,"checksum":2621440}
iterator\tnarrow_v:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360292,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:0\t16\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360750,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:0\t16\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2787125,"instructions":49982016,"checksum":2621440}
iterator\tnarrow_v:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2793500,"instructions":49982116,"checksum":2621440}
iterator\tnarrow_v:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1362167,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5214625,"instructions":91051826,"checksum":5242880}
iterator\tnarrow_v:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5347666,"instructions":92538002,"checksum":5242880}
iterator\tnarrow_v:0\t64\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5277125,"instructions":92411697,"checksum":5242880}
iterator\tnarrow_v:0\t64\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5264542,"instructions":91114829,"checksum":5242880}
iterator\tnarrow_v:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5222417,"instructions":91051826,"checksum":5242880}
iterator\tnarrow_v:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5270667,"instructions":92411697,"checksum":5242880}
iterator\tnarrow_v:0\t64\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5273250,"instructions":92411697,"checksum":5242880}
iterator\tnarrow_v:0\t64\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5219042,"instructions":91051826,"checksum":5242880}
iterator\tnarrow_v:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5215375,"instructions":91051826,"checksum":5242880}
iterator\tnarrow_v:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5288958,"instructions":92411697,"checksum":5242880}
iterator\tnarrow_v:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4941959,"instructions":88471330,"checksum":5242880}
iterator\tnarrow_v:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5024000,"instructions":89544497,"checksum":5242880}
iterator\tnarrow_v:0\t512\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5137625,"instructions":89655494,"checksum":5242880}
iterator\tnarrow_v:0\t512\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4924166,"instructions":88465202,"checksum":5242880}
iterator\tnarrow_v:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4958292,"instructions":88457010,"checksum":5242880}
iterator\tnarrow_v:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5044542,"instructions":89544497,"checksum":5242880}
iterator\tnarrow_v:0\t512\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5013333,"instructions":89544497,"checksum":5242880}
iterator\tnarrow_v:0\t512\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4922209,"instructions":88465202,"checksum":5242880}
iterator\tnarrow_v:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4928500,"instructions":88465202,"checksum":5242880}
iterator\tnarrow_v:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5026458,"instructions":89544497,"checksum":5242880}
iterator\tnarrow_v:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4608833,"instructions":74336254,"checksum":2621440}
iterator\tnarrow_v:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1364125,"instructions":25178723,"checksum":2621440}
iterator\tnarrow_v:1\t16\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360625,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:1\t16\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4685500,"instructions":74416705,"checksum":2621440}
iterator\tnarrow_v:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4585792,"instructions":74329710,"checksum":2621440}
iterator\tnarrow_v:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360583,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:1\t16\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360625,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:1\t16\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4838000,"instructions":74797794,"checksum":2621440}
iterator\tnarrow_v:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4613041,"instructions":74333007,"checksum":2621440}
iterator\tnarrow_v:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1360833,"instructions":25171761,"checksum":2621440}
iterator\tnarrow_v:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8603458,"instructions":124175752,"checksum":5242880}
iterator\tnarrow_v:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11443167,"instructions":170562785,"checksum":5242880}
iterator\tnarrow_v:1\t64\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11409792,"instructions":170536103,"checksum":5242880}
iterator\tnarrow_v:1\t64\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8561792,"instructions":124113798,"checksum":5242880}
iterator\tnarrow_v:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8543625,"instructions":124133344,"checksum":5242880}
iterator\tnarrow_v:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11497666,"instructions":170557037,"checksum":5242880}
iterator\tnarrow_v:1\t64\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11687708,"instructions":170660475,"checksum":5242880}
iterator\tnarrow_v:1\t64\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9395750,"instructions":125760686,"checksum":5242880}
iterator\tnarrow_v:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8537750,"instructions":124139899,"checksum":5242880}
iterator\tnarrow_v:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11463292,"instructions":170519743,"checksum":5242880}
iterator\tnarrow_v:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8016416,"instructions":111037096,"checksum":5242880}
iterator\tnarrow_v:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10612583,"instructions":157233732,"checksum":5242880}
iterator\tnarrow_v:1\t512\t2\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10550208,"instructions":157212533,"checksum":5242880}
iterator\tnarrow_v:1\t512\t2\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8112875,"instructions":111063690,"checksum":5242880}
iterator\tnarrow_v:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8072709,"instructions":111050270,"checksum":5242880}
iterator\tnarrow_v:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10603625,"instructions":157228474,"checksum":5242880}
iterator\tnarrow_v:1\t512\t4\tcandidate,current\tcandidate\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10591041,"instructions":157218647,"checksum":5242880}
iterator\tnarrow_v:1\t512\t4\tcandidate,current\tcurrent\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8062084,"instructions":111050184,"checksum":5242880}
iterator\tnarrow_v:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8061833,"instructions":111043640,"checksum":5242880}
iterator\tnarrow_v:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"narrow_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10533416,"instructions":157202298,"checksum":5242880}
iterator\tinter_v:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2767416,"instructions":50047541,"checksum":2621440}
iterator\tinter_v:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1409333,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:0\t16\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1425000,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:0\t16\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2769250,"instructions":50047573,"checksum":2621440}
iterator\tinter_v:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2813458,"instructions":50071745,"checksum":2621440}
iterator\tinter_v:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1410459,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:0\t16\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1403709,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:0\t16\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2766458,"instructions":50047552,"checksum":2621440}
iterator\tinter_v:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":2766875,"instructions":50047541,"checksum":2621440}
iterator\tinter_v:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1408792,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5313333,"instructions":91203976,"checksum":5242880}
iterator\tinter_v:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5267834,"instructions":92444465,"checksum":5242880}
iterator\tinter_v:0\t64\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5272334,"instructions":92444465,"checksum":5242880}
iterator\tinter_v:0\t64\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5218667,"instructions":91084594,"checksum":5242880}
iterator\tinter_v:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5205000,"instructions":91084594,"checksum":5242880}
iterator\tinter_v:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5267459,"instructions":92444465,"checksum":5242880}
iterator\tinter_v:0\t64\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5265750,"instructions":92444465,"checksum":5242880}
iterator\tinter_v:0\t64\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5207750,"instructions":91084594,"checksum":5242880}
iterator\tinter_v:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5307416,"instructions":91180815,"checksum":5242880}
iterator\tinter_v:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5390542,"instructions":92623364,"checksum":5242880}
iterator\tinter_v:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5006375,"instructions":88542576,"checksum":5242880}
iterator\tinter_v:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5098750,"instructions":89558221,"checksum":5242880}
iterator\tinter_v:0\t512\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5173083,"instructions":89720282,"checksum":5242880}
iterator\tinter_v:0\t512\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5016916,"instructions":88564403,"checksum":5242880}
iterator\tinter_v:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5071583,"instructions":88586235,"checksum":5242880}
iterator\tinter_v:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5157292,"instructions":89682269,"checksum":5242880}
iterator\tinter_v:0\t512\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5024792,"instructions":89548593,"checksum":5242880}
iterator\tinter_v:0\t512\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4932542,"instructions":88461106,"checksum":5242880}
iterator\tinter_v:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":4924000,"instructions":88461106,"checksum":5242880}
iterator\tinter_v:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5020458,"instructions":89548593,"checksum":5242880}
iterator\tinter_v:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4607250,"instructions":74414878,"checksum":2621440}
iterator\tinter_v:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1402792,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:1\t16\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1409959,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:1\t16\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4607042,"instructions":74418150,"checksum":2621440}
iterator\tinter_v:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4593167,"instructions":74398518,"checksum":2621440}
iterator\tinter_v:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1410708,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:1\t16\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1409834,"instructions":25237297,"checksum":2621440}
iterator\tinter_v:1\t16\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4616500,"instructions":74418150,"checksum":2621440}
iterator\tinter_v:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4614208,"instructions":74417736,"checksum":2621440}
iterator\tinter_v:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1480084,"instructions":25268403,"checksum":2621440}
iterator\tinter_v:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8485583,"instructions":123959976,"checksum":5242880}
iterator\tinter_v:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11441583,"instructions":170591775,"checksum":5242880}
iterator\tinter_v:1\t64\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11367708,"instructions":170500074,"checksum":5242880}
iterator\tinter_v:1\t64\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8550625,"instructions":124202115,"checksum":5242880}
iterator\tinter_v:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8590875,"instructions":124185743,"checksum":5242880}
iterator\tinter_v:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11492875,"instructions":170608135,"checksum":5242880}
iterator\tinter_v:1\t64\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11741792,"instructions":171102343,"checksum":5242880}
iterator\tinter_v:1\t64\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8499708,"instructions":124156307,"checksum":5242880}
iterator\tinter_v:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8570166,"instructions":124205471,"checksum":5242880}
iterator\tinter_v:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":11643792,"instructions":171023679,"checksum":5242880}
iterator\tinter_v:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8175667,"instructions":111176089,"checksum":5242880}
iterator\tinter_v:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":12220833,"instructions":157293357,"checksum":5242880}
iterator\tinter_v:1\t512\t2\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10624959,"instructions":157276738,"checksum":5242880}
iterator\tinter_v:1\t512\t2\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8043209,"instructions":111023195,"checksum":5242880}
iterator\tinter_v:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8037417,"instructions":111046099,"checksum":5242880}
iterator\tinter_v:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10634375,"instructions":157222829,"checksum":5242880}
iterator\tinter_v:1\t512\t4\tcandidate,current\tcandidate\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10625667,"instructions":157212766,"checksum":5242880}
iterator\tinter_v:1\t512\t4\tcandidate,current\tcurrent\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8039500,"instructions":111033011,"checksum":5242880}
iterator\tinter_v:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":7984541,"instructions":111052643,"checksum":5242880}
iterator\tinter_v:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"inter_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10550125,"instructions":157197004,"checksum":5242880}
iterator\tminus_v:0\t16\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3535333,"instructions":52533042,"checksum":2621440}
iterator\tminus_v:0\t16\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1578417,"instructions":25171761,"checksum":2621440}
iterator\tminus_v:0\t16\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1606917,"instructions":25171786,"checksum":2621440}
iterator\tminus_v:0\t16\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3540417,"instructions":52537909,"checksum":2621440}
iterator\tminus_v:0\t16\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3536250,"instructions":52537920,"checksum":2621440}
iterator\tminus_v:0\t16\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1577625,"instructions":25171795,"checksum":2621440}
iterator\tminus_v:0\t16\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1576292,"instructions":25176628,"checksum":2621440}
iterator\tminus_v:0\t16\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3540167,"instructions":52537920,"checksum":2621440}
iterator\tminus_v:0\t16\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":3543667,"instructions":52537909,"checksum":2621440}
iterator\tminus_v:0\t16\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1587083,"instructions":25171761,"checksum":2621440}
iterator\tminus_v:0\t64\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5683375,"instructions":93116210,"checksum":5242880}
iterator\tminus_v:0\t64\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5692458,"instructions":94459697,"checksum":5242880}
iterator\tminus_v:0\t64\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5694292,"instructions":94459697,"checksum":5242880}
iterator\tminus_v:0\t64\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5688292,"instructions":93116210,"checksum":5242880}
iterator\tminus_v:0\t64\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5693625,"instructions":93186192,"checksum":5242880}
iterator\tminus_v:0\t64\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5706625,"instructions":94463198,"checksum":5242880}
iterator\tminus_v:0\t64\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5684000,"instructions":94459697,"checksum":5242880}
iterator\tminus_v:0\t64\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5677250,"instructions":93116210,"checksum":5242880}
iterator\tminus_v:0\t64\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5680958,"instructions":93116210,"checksum":5242880}
iterator\tminus_v:0\t64\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":5738041,"instructions":94463458,"checksum":5242880}
iterator\tminus_v:0\t512\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5300625,"instructions":89632562,"checksum":5242880}
iterator\tminus_v:0\t512\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5301000,"instructions":90718001,"checksum":5242880}
iterator\tminus_v:0\t512\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5304459,"instructions":90718001,"checksum":5242880}
iterator\tminus_v:0\t512\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5283791,"instructions":89632562,"checksum":5242880}
iterator\tminus_v:0\t512\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5290833,"instructions":89632562,"checksum":5242880}
iterator\tminus_v:0\t512\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5310500,"instructions":90721704,"checksum":5242880}
iterator\tminus_v:0\t512\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5325208,"instructions":90727671,"checksum":5242880}
iterator\tminus_v:0\t512\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5289291,"instructions":89632562,"checksum":5242880}
iterator\tminus_v:0\t512\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5286417,"instructions":89632562,"checksum":5242880}
iterator\tminus_v:0\t512\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":0,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":5302542,"instructions":90718001,"checksum":5242880}
iterator\tminus_v:1\t16\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4781792,"instructions":73231958,"checksum":2621440}
iterator\tminus_v:1\t16\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1255459,"instructions":22779697,"checksum":2621440}
iterator\tminus_v:1\t16\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1255250,"instructions":22779697,"checksum":2621440}
iterator\tminus_v:1\t16\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4779458,"instructions":73239630,"checksum":2621440}
iterator\tminus_v:1\t16\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4836917,"instructions":73241774,"checksum":2621440}
iterator\tminus_v:1\t16\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1255292,"instructions":22779697,"checksum":2621440}
iterator\tminus_v:1\t16\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1255375,"instructions":22779697,"checksum":2621440}
iterator\tminus_v:1\t16\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4779834,"instructions":73241774,"checksum":2621440}
iterator\tminus_v:1\t16\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":4771500,"instructions":73218870,"checksum":2621440}
iterator\tminus_v:1\t16\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":16,"variables":4096,"batches":1,"units":32768,"ns":1255708,"instructions":22779697,"checksum":2621440}
iterator\tminus_v:1\t64\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9038625,"instructions":121210214,"checksum":5242880}
iterator\tminus_v:1\t64\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9877292,"instructions":145039314,"checksum":5242880}
iterator\tminus_v:1\t64\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9904417,"instructions":145036117,"checksum":5242880}
iterator\tminus_v:1\t64\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9006875,"instructions":121822312,"checksum":5242880}
iterator\tminus_v:1\t64\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8869625,"instructions":121234312,"checksum":5242880}
iterator\tminus_v:1\t64\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9911166,"instructions":145032784,"checksum":5242880}
iterator\tminus_v:1\t64\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":9943417,"instructions":145032759,"checksum":5242880}
iterator\tminus_v:1\t64\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8760708,"instructions":121240158,"checksum":5242880}
iterator\tminus_v:1\t64\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":8803709,"instructions":121312090,"checksum":5242880}
iterator\tminus_v:1\t64\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":64,"variables":2048,"batches":1,"units":16384,"ns":10030375,"instructions":145029487,"checksum":5242880}
iterator\tminus_v:1\t512\t1\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8395208,"instructions":107974027,"checksum":5242880}
iterator\tminus_v:1\t512\t1\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9328375,"instructions":132018090,"checksum":5242880}
iterator\tminus_v:1\t512\t2\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9857334,"instructions":132143113,"checksum":5242880}
iterator\tminus_v:1\t512\t2\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9362917,"instructions":109217055,"checksum":5242880}
iterator\tminus_v:1\t512\t3\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8740125,"instructions":108507384,"checksum":5242880}
iterator\tminus_v:1\t512\t3\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10379917,"instructions":133523826,"checksum":5242880}
iterator\tminus_v:1\t512\t4\tcandidate,current\tcandidate\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":10786791,"instructions":133708109,"checksum":5242880}
iterator\tminus_v:1\t512\t4\tcandidate,current\tcurrent\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":8946875,"instructions":108087020,"checksum":5242880}
iterator\tminus_v:1\t512\t5\tcurrent,candidate\tcurrent\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9112041,"instructions":108865963,"checksum":5242880}
iterator\tminus_v:1\t512\t5\tcurrent,candidate\tcandidate\t{"family":"minus_v","depends":1,"ranges":512,"variables":256,"batches":1,"units":2048,"ns":9856958,"instructions":132828412,"checksum":5242880}
~~~

## Fresh extraction/replay

The final report extractor recovered 15 embedded artifacts into `/private/tmp/compact037-final-extract.H1xRUS`; every recovered SHA-256 matched the artifact table above. A clean detached worktree at the pinned snapshot accepted the recovered candidate patch and separate fault overlay. The fresh `/private/tmp/compact037-report-replay-build` then configured and built `gecode-test` and `gecode-fault-test` from scratch.

The recovered ABI probe printed `IntVarImp 64 8`, `IntVarImpFwd 16 8`, `IntVarImpBwd 16 8`, `IntVarRanges 16 8`, and `IntVarValues 24 8`. The recovered differential driver exited zero and produced 242,443 bytes with SHA-256 `83b32978f89a2af4bd693a15116b24de3fdff8bcc339b8d31c80f9e4bcc55936`, byte-identical to the current output. Basic, Dom, and `Int::Linear::Int::Var::Eq::Bnd::11::1` passed. The recovered fault build produced the four explicit plus lines above. Both recovered analyzers ran successfully on the recovered raw tables, producing seven model-summary lines and 57 micro-summary lines.

The original repository remained clean at `a439e6a09228262a4213a6583fbf6365f813478e`; no production source, maintained test, zdev state, index, or commit was changed.
