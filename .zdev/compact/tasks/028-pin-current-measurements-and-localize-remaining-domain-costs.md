+++
schema_version = 1
id = "compact-028"
key = "localize-current-performance"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Pin current measurements and localize remaining domain costs

## Outcome

A reproducible current comparison identifies the scalar, iterator, movement and allocation costs that still separate compact domains from XOR, without confusing noisy timing with implementation changes.

## Context

The September 7 investigation compared XOR infrastructure commit 802ef9eb3f with compact 6dfa15fd2f plus an uncommitted scalar correction in gecode/int/var-imp/int.cpp (SHA-256 9a8a30c1c0048277609e50caa3f44004f848636f72dad4f2e212d9439c3fd219). The same measured binaries gave Alpha at restoration 32/33 about 4.10% and 5.16% slower wall time in separate individually credible runs, while instructions consistently remained about 7.51% higher. Fresh steady sampling placed roughly 25% in bounds-linear propagation, 30% in scalar tells, 4% in IntVar cloning, and 2% in ensure_capacity. These are approximate exclusive sample shares, not causal deltas. Temporary evidence under /private/tmp/compact-perf-review-20260907 and /private/tmp/compact015 is optional input, not a prerequisite. compact-024 counters predate the consumer rerouting in 6dfa; its 80.48% iterator no-op rate is not the current scalar or iterator mix.

## Boundaries

- Keep production behavior unchanged. Reconcile the current committed implementation and any existing scalar experiment with their owner before choosing the candidate; do not overwrite or adopt unexplained working changes. Freeze separate benchmark copies and record actual source patch, executable and shared-library identities, effective flags and loaded libraries. A checkout commit alone does not identify a dirty build.
- Reuse the compact-016 protocol and model controls. Preserve the two final manifests, semantic checks and 5% gate. Investigate repeat-run sensitivity near the threshold with same-binary repetitions in separate uncontended sessions; report conflicting/inconclusive results rather than selecting a favorable run or silently changing acceptance rules.
- Use disposable branch counters, isolated fixed-work probes and steady-state profiles. Do not time every tell or use instrumented model timing as acceptance evidence. No permanent framework, profiling counters or new tests are expected.
- Keep Apple-Silicon conclusions qualified. Cache/branch hardware events are optional; their absence does not block an instruction/cost diagnosis. Do not infer cache misses from contiguous layout or whole-library text size.

## Done when

- [x] Reproduce exact solution contents and search statistics for Alpha at 1/1, 8/2 and 32/33, reified black-hole at 32/33, and one bounds-heavy control. Separate startup, calibration, profiling and timed runs; record instructions, runtime spread, raw memory units and any unavailable/timeout cases.
- [x] Measure current scalar and iterator calls by bounds/2-range/larger shape, no-op/endpoint/collapse/split/deletion, discarded and surviving ranges, copied/moved bytes, allocation reason, and first count-increasing update after an exact clone. Attribute hot work using counts plus isolated costs/profiles, not historical iterator percentages.
- [x] Produce a ranked cost account and a bounded reproduction for each supported regression. Distinguish remaining source work, generated-code overhead, allocation, and inherent packed-array movement. Record confidence and unresolved causes; missing wall-time stability must not be converted to a pass.
- [x] Retain a concise current numerical baseline, exact reproduction commands and findings in the task Result and relevant brief protocol clarification. Later tasks can reproduce the cases without /tmp files. Remove disposable instrumentation and record any proposed methodology change separately without waiving the existing gate.

## Validation

- Check counting against small hand-computable traces, verify frozen build identities before and after runs, and compare complete semantic output.
- Run the focused same-binary repetition and current-vs-XOR cases; verify instrumentation removal with the existing focused integer tests. Leave the full acceptance matrix to compact-015.

## Measurement record

Pinned a current three-way Apple-Silicon comparison without changing production:
XOR commit `802ef9eb3f9047dab50c9960079e0ceb69ded227`, committed compact
`051755b100c2645c2dc544104960c9f303fa84c2`, and committed compact plus the
owner-reconciled scalar experiment whose `gecode/int/var-imp/int.cpp` SHA-256
is `9a8a30c1c0048277609e50caa3f44004f848636f72dad4f2e212d9439c3fd219`.
The corresponding XOR and committed file hashes are `947c10864b14fd18c90fb48bf4183406ab9399c9eb1df8289ab7dfcb1d42c940`
and `40fe6479fcda16fbc8f373591d567be32a69093cb374af3f1e840b2ab3145b31`.

All builds used Apple clang 21.0.0 on arm64 macOS 26.6.2, Ninja, Release
`-O3 -DNDEBUG`, shared libraries and examples, MPFR on, and Qt/Gist off. The
reproduction build was:

```text
cmake -S <side>-src -B <side>-build -G Ninja -DCMAKE_BUILD_TYPE=Release '-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG' -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
cmake --build <side>-build
```

Model runs used `DYLD_LIBRARY_PATH=<side>-build /usr/bin/time -lp
<side>-build/bin/<example> -threads 1 -seed 1 -solutions 1 -interrupt false
-c-d <cd> -a-d <ad> -time 15000 -mode solution|time [-samples 1 -iterations
N]`, adding `-propagation reified` for black-hole. Startup, semantic checks,
calibration, instrumented counts, profiles, and timing were separate. Timed
samples alternated XOR/committed/scalar processes and used at least 500 ms of
fixed repeated search per process.

The bounds control and fixed-work regressions used the retained
[standalone C++ runner](../background/compact-028-operations.cpp), compiled
separately against each side (XOR, committed, and scalar):

```text
clang++ -O3 -DNDEBUG -std=c++17 -I<side>-src .zdev/compact/background/compact-028-operations.cpp -L<side>-build -Wl,-rpath,<side>-build -lgecodedriver -lgecodeminimodel -lgecodeint -lgecodesearch -lgecodekernel -lgecodesupport -o <side>-operations
<side>-operations <operation> <range-count> <batches>
```

Each process constructed `n=min(8192,262144/range-count)` variables.  Their
domain had `range-count` disjoint ranges `[256*k,256*k+127]`; `delete_first`
instead used singleton ranges `[256*k,256*k]`.  Batch `-1` was warm-up and was
excluded.  The operations were: `drop_first`: one `gq(256)` per variable;
`delete_first`: one `nq(0)`; `split_first`: one `nq(64)`; `assign_min`: one
`eq(0)`; `keep_last`: one `gq(256*(range-count-1))`; `clone`: clone and delete
the entire Space 32 times; and `iterate`: traverse every range of every
variable 64 times.  `lower_endpoint` and `upper_endpoint` applied 32 successive
`gq(k+1)` and `lq(256*(range-count-1)+126-k)` tells per variable.  The runner
read process instructions with `proc_pid_rusage(..., RUSAGE_INFO_V4, ...)`,
timed only the fixed work with `steady_clock`, and observed final public domains
outside that interval for its checksum.  Fixed-work diagnosis used eight
batches and five alternating side pairs.  The acceptance-relevant bounds
control was `lower_endpoint 1 128`: nine alternating side triples, 33,554,432
tells per process, also wrapped in `/usr/bin/time -lp`.  Thus the ranked ratios
below can be reconstructed without reusing instrumented model timings.

Disposable counters were added only in the instrumented source copy using the
retained [instrumentation patch](../background/compact-028-instrumentation.patch):

```text
cp -R scalar-src instrument-src
patch -d instrument-src -p1 < .zdev/compact/background/compact-028-instrumentation.patch
```

Counter
declarations lived in `gecode/int/var-imp.hpp`; scalar public wrappers and
iterator wrappers in `gecode/int/var-imp/int.hpp` classified each call; and
definitions/output plus allocation, growth, scalar move, and exact-clone hooks
lived in `gecode/int/var-imp/int.cpp`.  The iterator `resize_buffer` and its
copy/move sites were also instrumented in `int.hpp`.  Call families were
`gq`, `lq`, `eq`, `nq`, and dependent/nondependent `narrow_r`, `inter_r`,
`minus_r`, `narrow_v`, `inter_v`, `minus_v`; input shapes were one, two, or
more than two ranges.  Outcomes were no-op, endpoint/size-only, collapse,
split/count increase, or range deletion/count decrease.  The counters also
accumulated discarded/surviving ranges, moved/copied bytes, and allocations by
ordinary growth, iterator-output growth, shrink, bounds split, or exact clone.
An exact-clone address registry attributed the first later count-increasing
update to that clone.  A process-exit `COMPACT028` JSON record went to stderr.
Rebuild used the Release command above with `<side>=instrument`; representative
runs were:

```text
DYLD_LIBRARY_PATH=instrument-build instrument-build/bin/alpha -threads 1 -seed 1 -solutions 1 -interrupt false -c-d 32 -a-d 33 -time 15000 -mode solution 2>alpha-counts.json
DYLD_LIBRARY_PATH=instrument-build instrument-build/bin/black-hole -threads 1 -seed 1 -solutions 1 -interrupt false -c-d 32 -a-d 33 -time 15000 -mode solution -propagation reified 2>black-hole-counts.json
clang++ -O0 -g -std=c++17 -Iinstrument-src .zdev/compact/background/compact-028-operations.cpp -Linstrument-build -Wl,-rpath,instrument-build -lgecodedriver -lgecodeminimodel -lgecodeint -lgecodesearch -lgecodekernel -lgecodesupport -o instrument-operations
DYLD_LIBRARY_PATH=instrument-build instrument-operations split_first 2 1
```

The other hand checks substituted `delete_first 2 1`, `drop_first 8 1`, and
`clone 8 1`.  Instrumented timings were diagnostic only and were not used for
acceptance.

The Alpha, black-hole, and queens executable SHA-256 values for
XOR/committed/scalar were respectively:

- Alpha: `efe80133e6b30d5acaa69ea027f5695af5feffb93d090694914cc8e62dc236ee` / `908c79de255bcc5eb82305b6de5b84cd225f7b6d9207db04940b4f4379ddbcaf` / `58ae46eba74a02788ab1c36bd7c0392cafa46d4ba6150380ccf303b819ca9856`.
- Black-hole: `0245ab2fa0bc3fe7f2bd42ee5c02deee50898009f5e60a1a2a2d36a37ecb447c` / `ca5804df819990c32e3caa3932f89c6cc04bb3535315ff1f7f169ea113c65b87` / `23b94b56c60457dcab53316267f9fe6f2abd17da66222cf46f403e98483a5767`.
- Queens: `42d4badbcaabdbfbb61614f7c2124af857f8f58920fefa100ba818d2b0135550` / `7c8ec5c470a98f6d01fdfd911f3ce16866b959c373b56869de7bac8a1248f498` / `89646eca2143040655c683534c73131f7136004fa0d104db41ef6264089a1e54`.

The loaded local Gecode libraries, in driver/flatzinc/float/int/kernel/minimodel/search/set/support order, had these SHA-256 identities:

- XOR: `985c54aee41b0bd8ea8ad70e7326a67612659b1e90861805e0c4e53f64a816a9`, `4f95b303d211cecf10e2807217dbb5d76b5cc89b916f50df68fecf47b530c6e5`, `335f8a688b78d3e28d4c7efa5a065cd14361cb188c7c21ca349805409859f854`, `f22553e638c6963f391fb0f7814035656de7d0c5811178b6347262f0625df302`, `ce2335ed8966b890e1c402d65e192a82d76421ba1f5c9c88468836d06c39a9f5`, `bd7c1ea208fdad1a0841f9b95918f01790d65b23a7b9e0a19276964409bc90e2`, `f43b5e6ffa4f498372330e909e472fc9f12d85fa439f47aa4a353733f5b8fe83`, `c84af4dc93d4f8be4f7691dd1f25149eee36eb3e4fc1457925ef85b7a39350bb`, `02bd0762cca415ae36b4d45180c12f6935cbe9b72b8739afcedc08d55b97def8`.
- Committed compact: `744eee8a19b1df86d56fe4a5ebecdd5cb60354ad04333791009581dacc9dd29e`, `c2b60287da48fa4770998eef84db1a06e25a2be46c2f1c7ce10385a4ab62fbaa`, `9da5c59b330745feb4e5651a76e63e330045d78b271c9fa4c5d066a09af4a712`, `7ed3abc9f402b944521b8297304372396ec1de4737d822e1e8b11735b33a8529`, `b91eb80aba21539bdb64295b8cea0f4178275dd72184e66a819707d93671eead`, `c1f9957455311075dd5ae6f3645bae2ade6925008b58979df5826e5dfcdcb08f`, `106c70c3e7f9b9dd3d96120b7cf31a3dfdf2258394a94dee54666198b6277948`, `43551545271cf1eba4c86ae5b8b6e1248699c727ca0d9f9d8489aac1d956046f`, `02bd0762cca415ae36b4d45180c12f6935cbe9b72b8739afcedc08d55b97def8`.
- Scalar experiment: `3329bd123e3dce4c5c0fcd72ad95375a7e7dd664864e31ffc9635afc5970cf61`, `bad6e6251c874836fd2d000397ca3799e7a36d6e000da2048734ee73c7905194`, `e67ef7830d6df6e0c09a70f7692fc1c4ce93b2c9a0ebd35f70ac49b144c3d02e`, `4cc3ce09956fb4bde30dd7f93fd1a0af96344fe66fd8a1306c0da42341d15ca0`, `b0ce86b175f059d4bfd01762568b3a6a9565b9f5a19e0b9bac164f3eea807b79`, `5785806efcf13ae520b50c7ff640d2bbe9b2d73d8ba833546ca87e6c1ff173de`, `03956c3147446e7cbe669ed0bca2e9b6d3b83769b94c2dc80435016ea5088cd0`, `d3374a39812a270843b5a6a7ff1527031747fe923fd55a030803c985267ee84b`, `02bd0762cca415ae36b4d45180c12f6935cbe9b72b8739afcedc08d55b97def8`.

All completed models had identical solution text and search statistics. Alpha
at `(1,1)`, `(8,2)`, and `(32,33)` had 50,639, 61,002, and 135,206
propagations; the other statistics were one solution, 6,617 nodes, 3,306
failures, and zero restarts. At `(32,33)`, two fresh same-binary sessions put
committed compact at +7.76% and +8.06% wall time and +10.75% instructions
versus XOR. The scalar experiment measured +4.27% and +3.96% wall and +7.51%
and +7.50% instructions. Together with the September 7 scalar sessions at
+4.10% and +5.16%, wall evidence conflicts around the gate; the scalar
candidate is unresolved, not passed. Alpha `(1,1)` was near parity for scalar;
at `(8,2)` its wall result was inconclusive and instructions were -0.15%.

Reified black-hole `(32,33)` had one noisy 15-pair session and one credible
confirmation. The latter measured committed/scalar at +3.65%/+3.16% wall and
+3.01%/+2.29% instructions versus XOR, with one solution, 322,109
propagations, 484 nodes, 232 failures, and zero restarts. Raw maximum RSS was
4,816,896/4,833,280/4,784,128 bytes and peak footprint
2,752,920/2,851,200/2,785,640 bytes for XOR/committed/scalar.

The bounds-only fixed-work control ran 33,554,432 one-range lower-endpoint
tells per process over nine alternating pairs. Its checksum was identical;
XOR/committed/scalar CV was 0.44%/0.83%/1.18%. Committed compact was +3.85%
wall and +9.43% instructions, while scalar was +2.40% wall and +13.20%
instructions. Raw RSS was 3,145,728/3,162,112/3,178,496 bytes and footprint
2,163,024/2,195,816/2,212,200 bytes. This repeatable instruction excess is
systematic bounds follow-up evidence even though wall time is below 5%.

Current disposable counters replace compact-024's historical mix. Alpha
`(32,33)` made 231,719 `nq` calls: 104,313 bounds, 71,199 two-range, and
56,207 larger; 57,951 no-ops, 57,861 endpoint edits, 1,095 collapses, 112,691
splits, and 2,121 deletions. It moved 365,136 bytes, copied 1,591,752 bytes,
and performed 7,066 first count-increasing updates after exact clones. Reified
black-hole `(32,33)` made 86,857 nondependent and 7,105 dependent `narrow_r`,
5,556 `inter_r`, 2,523 `inter_v`, and 27,078 `minus_v` calls. It moved
3,419,768 bytes and copied 3,328,872 bytes; allocation counts/bytes were
32,048/1,664,144 ordinary growth, 18,757/1,150,064 iterator-output growth,
1,709/81,424 shrink, 6,954/111,264 bounds split, and
45,515/1,433,536 exact clone.

Hand traces verified the counters: a two-range split recorded one split, eight
moved bytes, 16 copied bytes, 16-byte initial plus 24-byte growth allocations,
and three survivors; deleting one of two singleton ranges recorded one collapse
with no move; dropping the first of eight ranges moved 56 bytes; and cloning an
eight-range domain recorded a 64-byte initial allocation plus 32 exact 64-byte
clone copies.

The ranked cost account is:

1. Inherent packed front movement: at 512 ranges, drop-first cost
   committed/scalar 9.93/8.77 times XOR instructions and singleton delete-first
   10.62/10.66 times.
2. Full-capacity copy-plus-shift: first split cost about 4.27/4.29 times XOR at
   64 ranges and 3.02/3.03 times at 512.
3. Fixed scalar source work: the experiment improves assign-min at 64 ranges
   from 0.435 to 0.245 times XOR, drop-first from 3.28 to 2.27, and keep-last
   at 512 from 0.271 to 0.034.
4. Allocation and iterator-output growth are visible but secondary in Alpha.
   Remaining generated/consumer overhead is unresolved because scalar Alpha
   still retires 7.50–7.51% more instructions.
5. `clone` and `iterate` are controls and compact wins: at 64 ranges they use
   0.342 and 0.207 times XOR instructions.

A separate five-second, 5,000-sample scalar Alpha profile attributed 18.3% of
exclusive samples to bounds-linear propagation, 8.8% to `nq_full`, 6.0% to
`gq_full`, 5.0% to `lq_full`, 2.9% to `eq_full`, 2.8% to IntVar copying, 1.8%
to `ensure_capacity`, and 0.52% to platform `memmove`. These Apple-Silicon
profiles localize work but do not prove cache misses or acceptance timing.

Validation:

- Small hand-computable traces matched every expected category and byte count.
- Source, executable, and loaded-library identities were checked before and after the same-binary sessions; complete semantic output matched.
- An assertion-enabled AppleClang 21.0.0 Debug build used `-g` with neither
  `-O3` nor `-DNDEBUG`:
  `cmake -S scalar-src -B scalar-assert-build -G Ninja -DCMAKE_BUILD_TYPE=Debug
  -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF -DGECODE_ENABLE_MPFR=ON
  -DGECODE_ENABLE_EXAMPLES=OFF -DGECODE_BUILD_SHARED=ON
  -DGECODE_BUILD_STATIC=OFF`, then
  `cmake --build scalar-assert-build --target gecode-test -j 8`.
  `scalar-assert-build/bin/gecode-test -iter 1 -threads 1 -stop true -test
  '^Int::Dom'` passed `Dom::1`, `Dom::3`, `Int::1`, `Int::3`, `Range::1`,
  `Range::3`, `Range::Empty`, `Range::Sparse::1`, `Range::Sparse::3`, and
  `SparseOrdering`.  SHA-256 was
  `d5afa0eea2cfbe23026de1593dd50b1e51366c45734c6f912498360c869e9b0b`
  for `gecode-test`,
  `f0b3b6beff4249b8e04886144b91a5b1b00da78742b738565e42dc2ea6976144`
  for `libgecodeint.6.4.0.dylib`, and
  `971a207c11ea84ddf1d0ef0291b0e51854cac93bd25cb2808b26de8da8cab47f`
  for `CMakeCache.txt`.
- Production source contains no counters or runner; its only source diff is the owner-reconciled scalar experiment with the exact SHA-256 above.

## Result

Pinned the current compact-vs-XOR numerical baseline and localized remaining scalar, iterator, movement, and allocation costs; see the task Measurement record and retained reconstruction artifacts.

Validation:

- Independent verifier passed immutable snapshot W9fd19b711610fb70.
- Frozen semantic output, search statistics, source/executable/library identities, runtime, instruction, and memory evidence matched.
- Retained runner and disposable instrumentation patch reconstruct the measured probes and counters; ten assertion-enabled Int::Dom tests passed.
