# compact-036 investigation report

## Decision

Reject the two-inline-`RangePair` representation and retain current production.

The candidate keeps the measured AppleClang arm64 ABI at 64-byte size and
8-byte alignment. It removes auxiliary pair allocation from one- and two-range
domains, reduces pair-buffer bytes and Space high-water in both model histories,
and improves two-range construction, cloning, and iteration. Those gains do not
meet the adoption rule. In the fresh matched campaign, every one of the 27
reified black-hole instruction pairs favors current. Median regressions are
0.879%, 1.206%, and 1.151% at 1/1, 8/2, and 32/33. The fixed-work rerun also
shows a 38.6% 512-range construction regression, an 11.6% three-range query
regression, and several material two-range iterator-family regressions. These
are reproducible targeted costs of the added representation mode.

This report replaces the earlier compact-036 report. It includes the complete
candidate, diagnostic, poisoning, and fault patches; complete harness and
analysis sources; all 108 model samples; and all 60 paired iterator rows. A
clean checkout at the recorded HEAD is sufficient to rebuild every artifact.
No repository production file, maintained test, or zdev state was changed.

## Immutable input and artifact identities

- Task snapshot: `Wf23971a691f7d97b`, valid, clean, and safe.
- Repository HEAD: `96621386dd74ca70e45daa956e98aa222d418519`.
- Compiler: AppleClang `21.0.0.21000334`, target
  `arm64-apple-darwin25.6.0`.
- Candidate patch SHA-256:
  `7ffe5c3ac830c17e530d25da42c1aa334f9ee1cd37e323d7f7dca2dff5990f54`.
- Candidate instrumentation and poisoning patch SHA-256:
  `1f8c6e3ae95b89f89ad28b5da821ddd6dc025c25e34a12285d9b39ff2312c516`.
- Candidate fault patch SHA-256:
  `efa5ec4c8cc559f95b1482c0525e32c30a6cabe4564882fc78394661ca4caa1b`.
- Current-control compact-033 instrumentation patch SHA-256:
  `9a9dfec2c87eeaf031ee13ba1935340713006de1e1af54dd1b7394fff5113cbd`.

Release artifacts are byte-for-byte the same as in the first compact-036 run:

| artifact | current SHA-256 | candidate SHA-256 |
|---|---|---|
| `alpha` | `98e8e85c19ee85aeb51a305ff304e5d71b55ea55a8ec06ffcb85703fe6a18f20` | `ecd41957426cda78f3cedaaf4731517eaf842347aa812eead02aa0c3c2f9d237` |
| `black-hole` | `94b2a26eb2d08a610049da10e52c6deefa77190f650a5c1b7239f007f4f16709` | `68d910dd19287c49d24532e1e4d4cbae02f249d3b9f728f8b1afcf1c99a49227` |
| `libgecodeint.6.4.0.dylib` | `bbace715e8fd7ebe5af37e3f5a210817229967faa20f7b684eaa52ba6e91e040` | `c5595b49a3c7f79917e3135cfe4e3b83ed2de45d7d7a9fce93fea7f8977b3bcf` |

The corresponding Mach-O UUIDs are
`CDFD58AA-8DC5-3E78-BBBE-71924EAF5073` and
`A612139C-C4CF-34EC-97F6-FCEAE80DEBCF`. `DYLD_LIBRARY_PATH` and a one-run
`DYLD_PRINT_LIBRARIES=1` check tied each executable to its own build tree.

Harness identities:

| source | SHA-256 |
|---|---|
| `compact036-differential.cpp` | `9ee1fb605fd9f2a21b07f1b532b9ad78644331df16577cc2ff2bedc5754bc1e2` |
| `compact036-iterator-bench.cpp` | `5fbf82cf3846cf403a2ad41d5c42143fa7a03a49174eb880212c6cbd87e7f4f1` |
| `compact036-extended-operations.cpp` | `ee3b96aad6465198d21ede4fb400da13b2b85e15ff0acc501e473c011b64e602` |
| `compact036-handtrace.cpp` | `16df584fbfea567908092fbde25edc2cc6ac413871ac59906def5de0baec664f` |
| `compact036-model-campaign.sh` | `2b915c131a4954d09c70b191a56f9d8beca0a7d7be221dc372ffab5d78d5bb5f` |
| `compact036-analyze-models.py` | `7b84248c706e7afe4cb6f40fca06ff660693a53a9b3ad62b9d77336569d91663` |
| `compact036-analyze-iterators.py` | `1e42fd462eaf5dda6bd4a562856aabf90adaf85b8060840c74578635b4d83a78` |

## ABI and storage gate

| item | current | candidate |
|---|---:|---:|
| `sizeof/alignof IntVarImp` | 64 / 8 | 64 / 8 |
| `sizeof/alignof RangePair` | 8 / 4 | 8 / 4 |
| `dom` offset | 32 | 32 |
| current pairs / candidate `PairStorage` offset | 40 | 40 |
| current range-count / candidate range-count offset | 48 | 56 |
| current capacity offset | 52 | external member +8 |
| current size / candidate size offset | 56 | 60 |
| `sizeof/alignof PairStorage` | n/a | 16 / 8 |
| `sizeof/alignof InlinePairs` | n/a | 16 / 4 |
| `sizeof/alignof ExternalPairs` | n/a | 16 / 8 |

One range is authoritative `dom`, two ranges are two complete inline pairs,
and more than two ranges use the external pointer/capacity member. The common
range count is the only mode discriminator. Bounds and inline modes request no
pair-buffer bytes. External accounting is `capacity * sizeof(RangePair)`.

## Correctness and failure safety

The separately compiled differential driver produced byte-identical current,
candidate, and poisoned-instrumented output at 37 checkpoints. The canonical
output is 52,050 bytes with SHA-256
`6c1d4b9513661071bb90791cf3409d8d296563d55992ca9ae88d18e4d62d21ff`.
It covers bounds, assigned, inline, external, negative, `Int::Limits`, no-op,
failure, split, collapse, cloning, forward/backward/value order, membership,
queries, modification events, advisor deltas, self-derived aliases, all six
iterator families with both dependence settings, and a 512-range case.

Both fresh Release builds passed the same 1,199 focused cases. Their complete
test output is byte-identical with SHA-256
`cd4a879d90602d434078cf48a7e5462868246b7138b9d59c1745a9e8ef45801b`.
The selection contains `Int::Basic`, `Int::Dom`, `Int::Rel`,
`Int::Element::Int::Int`, `Int::Linear::Int`, `Set::Int`, and `Int::Branch`,
including the maintained `IteratorTellDelta` and `IteratorTellOrdering` cases.

The candidate-specific fault test proves that two-range construction and clone
leave the pair-buffer failpoint armed, a 2-to-3 split fails before mutation and
then retries, and an external clone fails before source mutation and then
retries independently. The unaffected AdvisorCopy, PropagatorCopy, and
BrancherCopy checks also pass. The complete patch and raw four-line result are
included below.

The prior proportional ASan/UBSan run used the identical candidate patch and
passed the differential driver, Basic, Dom, and a representative Linear case.
The broad Linear sanitizer selection emitted no diagnostic before being stopped
after 16 minutes; the full Release selection passed. macOS ASan required
`ASAN_OPTIONS=detect_leaks=0` because leak detection is unsupported. This
remains the principal validation limit.

## Alternating model campaign

Each setting has nine pairs. Odd pairs run current then candidate; even pairs
run candidate then current, giving five current-first and four candidate-first
pairs in every row. No sample is silently removed. Instruction summaries use
all nine samples. Runtime summaries symmetrically exclude pair 1 as the
predeclared cold-loader pair and use pairs 2-9. CV is the population standard
deviation divided by the arithmetic mean. Runtime is the model-reported
millisecond value; instructions are process instructions retired from
`/usr/bin/time -lp`.

| model | setting | current median instructions (CV) | candidate (CV) | delta | candidate-faster pairs | current median runtime ms (CV) | candidate (CV) | delta | candidate-faster pairs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 102,949,492 (0.467%) | 101,709,829 (1.474%) | -1.204% | 8/9 | 6.920 (2.460%) | 6.919 (3.774%) | -0.014% | 4/8 |
| Alpha | 8/2 | 110,035,872 (0.132%) | 108,685,937 (0.037%) | -1.227% | 9/9 | 7.153 (2.150%) | 7.058 (1.612%) | -1.335% | 7/8 |
| Alpha | 32/33 | 163,375,616 (0.077%) | 162,236,012 (0.072%) | -0.698% | 9/9 | 11.415 (2.090%) | 11.414 (1.168%) | -0.004% | 3/8 |
| Reified black-hole | 1/1 | 177,477,467 (0.314%) | 179,036,645 (0.363%) | +0.879% | 0/9 | 19.346 (2.370%) | 19.645 (1.659%) | +1.548% | 4/8 |
| Reified black-hole | 8/2 | 232,987,820 (0.242%) | 235,797,439 (0.247%) | +1.206% | 0/9 | 26.701 (2.825%) | 26.895 (15.588%) | +0.728% | 2/8 |
| Reified black-hole | 32/33 | 421,545,281 (0.041%) | 426,398,355 (0.023%) | +1.151% | 0/9 | 55.883 (0.871%) | 56.477 (0.649%) | +1.062% | 2/8 |

The black-hole 8/2 candidate runtime CV includes the retained 40.395 ms sample
from pair 4. It is neither a warmup nor grounds for a post-hoc exclusion. The
instruction result is not ambiguous: current wins all 27 black-hole pairs.

Every current/candidate pair has identical solution content, solution count,
propagations, nodes, failures, and semantic digest. Alpha has 6,617 nodes and
3,306 failures, with 50,639, 61,002, and 135,206 propagations. Reified
black-hole has 484 nodes and 232 failures, with 70,065, 109,491, and 322,109
propagations. The per-process table below records both content and semantic
digests, so these checks are independently recomputable.

Canonical Alpha solution content:

```text
Alpha
	a=5, b=13, c=9, d=16, e=20, f=4, g=24, h=21, 
	i=25, j=17, k=23, l=2, m=8, n=12, o=10, p=19, 
	q=7, r=11, s=15, t=3, u=1, v=26, w=6, x=22, 
	y=14, z=18
```

Canonical reified black-hole solution content:

```text
Black Hole patience
Layout:
 3S  7S  5H   	 7C 11C  1C   	 9H 10H  2C 
12D  2S  9S   	 3H  3C 12S   	 3D  8H  1D 
10C  5C 13C   	 5D  7D 13S   	10D  6C 12C 
12H  5S  8S   	 9D  7H  8D   	 4H 13D  8C 
 4S 11S 13H   	 9C  6H  2D   	 2H 11D  4D 
 6D  1H  6S   	10S 11H  4C   	

Solution:
 1S  2H  3S  4H  3D  4S  5D  6D  7C  8H  9C 10S 11C 
12D 11H 12H 13D  1H  2S  3H  4C  5S  6H  7S  8S  9H 
10C 11D 10D  9D  8C  7D  6C  5H  4D  5C  6S  7H  8D 
 9S 10H 11S 12C 13C  1C  2C  3C  2D  1D 13S 12S 13H
```

## Storage, transitions, initialized prefixes, and Space accounting

The candidate diagnostic patch wraps only private integer-domain operations.
Every allocation records capacity and the live prefix copied at that point;
manual constructor and clone fills add their exact live counts. Unused slots
are filled with invalid `RangePair(0,-1)` sentinels before live entries are
written. Reads and copies remain restricted to the recorded live prefix.
Movement counts cover the explicit `memmove` paths. Mode changes are recorded
only at the outermost public tell, avoiding double-counting when a value-family
operation delegates to a scalar tell. Clone mode and first post-clone allocation
are kept separately. Address reuse closes the preceding lifetime generation.

The six fresh candidate rows reproduce the earlier allocation, freed-byte,
mode-transition, lifetime, and Space numbers exactly. The new initialized-prefix
and copy counters are stricter because every manual constructor/clone prefix is
now explicit. The raw JSON is included below. `COMPACT036_MM` appears once per
loaded library because the counter is an inline diagnostic header object; the
non-zero record emitted by the kernel library is the applicable Space record.

Current pair bytes come from the embedded compact-033 control patch, whose four
instrumented production blobs match this HEAD byte-for-byte. Candidate values
come from the newly rebuilt combined patch.

| model | setting | current pair bytes | candidate pair bytes | delta | current Space sum | candidate | delta | current/candidate max |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 1,806,688 | 1,436,096 | -20.5% | 25,134,080 | 24,579,072 | -2.2% | 8,192 / 8,192 |
| Alpha | 8/2 | 2,018,832 | 1,608,336 | -20.3% | 25,101,312 | 24,665,088 | -1.7% | 9,216 / 8,192 |
| Alpha | 32/33 | 3,003,280 | 2,165,856 | -27.9% | 26,292,224 | 25,893,888 | -1.5% | 10,240 / 9,216 |
| Reified black-hole | 1/1 | 1,870,872 | 1,681,800 | -10.1% | 22,564,864 | 22,179,840 | -1.7% | 264,192 / 264,192 |
| Reified black-hole | 8/2 | 2,167,128 | 1,969,584 | -9.1% | 24,811,520 | 24,160,256 | -2.6% | 264,192 / 264,192 |
| Reified black-hole | 32/33 | 4,835,392 | 4,449,560 | -8.0% | 40,273,920 | 39,798,784 | -1.2% | 264,192 / 264,192 |

The hand traces are separately compiled processes, so each counter record can
be checked without subtraction. They cover B-to-I, inline clone then I-to-E,
E-to-I-to-B, failure, dependent B-to-E, and result-rescue growth. The output
contains final canonical domains and all accounting fields.

## Representation integration notes

`n_ranges` is the sole mode discriminator: one means bounds in `dom`, two
means the `InlinePairs` union member is active, and values above two mean the
`ExternalPairs` member is active. Every test for storage kind follows those
three cases; code must not inspect the inactive union member. Construction,
copy, destruction, spill, collapse, and adoption explicitly end the old union
member lifetime before starting the new one.

The 2-to-3 spill allocates and completely initializes a temporary external
buffer before changing `n_ranges` or ending the inline member lifetime. If
allocation fails, the inline domain and its mode remain unchanged. External
growth keeps the existing 1.5-times policy; clones allocate only the exact live
prefix. Reads and copies use `n_ranges`, never capacity, so spare and poisoned
slots are not observed.

When an external result collapses to two ranges, both live pairs are copied to
temporaries, the external buffer is freed using its recorded capacity, the
external member lifetime ends, and the inline member is started from those
temporaries. A collapse to bounds performs the corresponding free and ends in
`dom`. Result adoption follows the same ownership rule: either transfer a
fully initialized external allocation and neutralize the donor, or copy the
small result into the active bounds/inline member and release donor storage.

All six range/value families initialize forward and backward cursors through
the centralized active-range accessors. Bounds produce the single `dom` range,
inline produces exactly the two inline pairs, and external produces only its
live prefix. This keeps forward, backward, and value iteration from depending
on union layout or external capacity and covers self-derived aliases and
output-overtakes-source cases through the existing buffered commit seam.

## Fixed-work and all-family iterator evidence

The extended-operation rerun uses three measured batches after one unreported
warmup batch. Checksums match for every pair. The decision-relevant rows are:

- 512-range construction: 7,631,898 current versus 10,581,024 candidate
  instructions, +38.6%.
- three-range query bundle: 223,324,974 versus 249,271,914, +11.6%.
- two-range construction: 19,657,695 versus 10,336,354, -47.4%.
- two-range clone: 78,434,005 versus 59,293,899, -24.4%.
- two-range iteration: 56,179,374 versus 51,945,583, -7.5%.

The all-family run contains six families, both `depends` settings, and 1, 2,
3, 64, and 512 input ranges: exactly 60 paired rows. Each row has three measured
batches after one warmup batch, alternates candidate/current process order with
the neighboring row, and records both raw instruction totals and raw wall
nanoseconds. All 60 checksums match. Active two-range reductions expose material
nondependent costs: `narrow_r` +43.1%, `inter_r` +23.8%, `minus_r` +12.8%,
`narrow_v` +19.9%, `inter_v` +20.5%, and `minus_v` +15.6%. Dependent two-range
rows improve by 7.7-10.5%. This mixed result is consistent with the model-level
decision: inline storage is useful, but the added mode is not uniformly cheap.

## Relation to pinned XOR controls

The current compact bounds path remains +9.43% instructions and +3.85% wall
against the pinned XOR control. Current compact reified black-hole 32/33 remains
+3.01% instructions and +3.65% runtime against XOR. The inline candidate does
not change bounds representation and adds another 1.151% median instructions
to reified black-hole 32/33. It therefore widens that residual while preserving
the known compact clone/iteration strengths.

## Exact reconstruction commands

Create four detached copies at the immutable HEAD. Apply `candidate.patch` to
the candidate copies, then apply the instrumentation or fault patch where
shown. Every named patch appears in full later in this report.

```sh
git worktree add --detach /private/tmp/compact036-current-src 96621386dd74ca70e45daa956e98aa222d418519
git worktree add --detach /private/tmp/compact036-candidate-src 96621386dd74ca70e45daa956e98aa222d418519
git worktree add --detach /private/tmp/compact036-candidate-inst-src 96621386dd74ca70e45daa956e98aa222d418519
git worktree add --detach /private/tmp/compact036-candidate-fault-src 96621386dd74ca70e45daa956e98aa222d418519
git -C /private/tmp/compact036-candidate-src apply candidate.patch
git -C /private/tmp/compact036-candidate-inst-src apply candidate.patch
git -C /private/tmp/compact036-candidate-inst-src apply instrumentation.patch
git -C /private/tmp/compact036-candidate-fault-src apply candidate.patch
git -C /private/tmp/compact036-candidate-fault-src apply fault.patch
```

Matched Release configuration and build:

```sh
for variant in current candidate; do
  cmake -S /private/tmp/compact036-${variant}-src     -B /private/tmp/compact036-${variant}-build -G Ninja     -DCMAKE_BUILD_TYPE=Release '-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG'     -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF     -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON     -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
  cmake --build /private/tmp/compact036-${variant}-build     --target alpha black-hole gecode-test -j 8
done
```

Compile and compare the standalone sources:

```sh
for variant in current candidate; do
  src=/private/tmp/compact036-${variant}-src
  build=/private/tmp/compact036-${variant}-build
  for name in differential iterator-bench extended-operations; do
    clang++ -std=c++17 -O3 -DNDEBUG -I "$src" -I "$build"       compact036-${name}.cpp -L "$build" -lgecodeint -lgecodesearch       -lgecodekernel -lgecodesupport -o compact036-${name}-${variant}
  done
done
DYLD_LIBRARY_PATH=/private/tmp/compact036-current-build ./compact036-differential-current > current.txt
DYLD_LIBRARY_PATH=/private/tmp/compact036-candidate-build ./compact036-differential-candidate > candidate.txt
cmp current.txt candidate.txt
```

Focused selection:

```sh
BUILD/bin/gecode-test -iter 1 -threads 1   -test '^Int::Basic' -test '^Int::Dom' -test '^Int::Rel'   -test '^Int::Element::Int::Int' -test '^Int::Linear::Int'   -test '^Set::Int' -test '^Int::Branch'
```

Iterator collection, with `variant` order reversed on even rows exactly as in
the retained raw table:

```sh
row=0
for family in narrow_r inter_r minus_r narrow_v inter_v minus_v; do
  for depends in 0 1; do
    for ranges in 1 2 3 64 512; do
      row=$((row+1))
      if (( row % 2 )); then order='current candidate'; else order='candidate current'; fi
      for variant in $order; do
        DYLD_LIBRARY_PATH=/private/tmp/compact036-${variant}-build           ./compact036-iterator-bench-${variant} "$family" "$depends" "$ranges" 3
      done
    done
  done
done
```

The paired TSV is itself the raw retained evidence: it has explicit process
order, both instruction and wall-time values, and both current/candidate
checksums. Extract that block and the analyzer from this report, then validate
and reproduce the summaries with these exact commands:

```sh
python3 - /private/tmp/compact036-investigation-report.md <<'PY'
import re
import sys
from pathlib import Path

report = Path(sys.argv[1]).read_text()
blocks = (
    ("Raw 60 paired all-family iterator rows", "tsv",
     Path("/private/tmp/compact036-iterator-paired-60.tsv")),
    ("Complete iterator analyzer", "python",
     Path("/private/tmp/compact036-analyze-iterators.py")),
)
for heading, language, output in blocks:
    pattern = rf"^### {re.escape(heading)}\n\n```{language}\n(.*?)\n```$"
    matches = re.findall(pattern, report, re.MULTILINE | re.DOTALL)
    if len(matches) != 1:
        raise SystemExit(f"expected one {heading} block, found {len(matches)}")
    output.write_text(matches[0] + "\n")
PY
shasum -a 256 /private/tmp/compact036-iterator-paired-60.tsv /private/tmp/compact036-analyze-iterators.py
python3 /private/tmp/compact036-analyze-iterators.py /private/tmp/compact036-iterator-paired-60.tsv
```

The expected TSV SHA-256 is `775473d7ad28501711501aca3dd93bcf9f2b174ce9cbdc7418b51d54d98d200c` and the analyzer SHA-256 is
`1e42fd462eaf5dda6bd4a562856aabf90adaf85b8060840c74578635b4d83a78`. The executed output and its hash are retained immediately
after the raw table below.

Extended-operation collection uses the same alternating rule:

```sh
for op in construct query iterate clone clone_first; do
  for ranges in 1 2 3 64 512; do
    ./compact036-extended-operations-VARIANT "$op" "$ranges" 3
  done
done
./compact036-extended-operations-VARIANT split_collapse 1 3
./compact036-extended-operations-VARIANT front_delete 3 3
./compact036-extended-operations-VARIANT drop_first 3 3
```

Instrumented candidate and hand traces:

```sh
cmake -S /private/tmp/compact036-candidate-inst-src   -B /private/tmp/compact036-candidate-inst-build -G Ninja   -DCMAKE_BUILD_TYPE=Release '-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG'   -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF   -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON   -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
cmake --build /private/tmp/compact036-candidate-inst-build   --target alpha black-hole -j 8
clang++ -std=c++17 -O2 -DNDEBUG   -I /private/tmp/compact036-candidate-inst-src   -I /private/tmp/compact036-candidate-inst-build compact036-handtrace.cpp   -L /private/tmp/compact036-candidate-inst-build -lgecodeint -lgecodesearch   -lgecodekernel -lgecodesupport -o compact036-handtrace
for trace in bounds_two clone_two_split external_two_bounds failure dependent_append rescue_overflow; do
  DYLD_LIBRARY_PATH=/private/tmp/compact036-candidate-inst-build     ./compact036-handtrace "$trace"
done
```

Candidate fault build and checks:

```sh
cmake -S /private/tmp/compact036-candidate-fault-src   -B /private/tmp/compact036-candidate-fault-build -G Ninja   -DCMAKE_BUILD_TYPE=Release -DGECODE_ENABLE_FAULT_INJECTION=ON   -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF   -DGECODE_ENABLE_EXAMPLES=OFF -DGECODE_BUILD_SHARED=ON   -DGECODE_BUILD_STATIC=OFF
cmake --build /private/tmp/compact036-candidate-fault-build   --target gecode-fault-test -j 8
for test in '^Fault::IntVar::PairBuffer' '^Fault::Clone::AdvisorCopy'             '^Fault::Clone::PropagatorCopy' '^Fault::Clone::BrancherCopy'; do
  DYLD_LIBRARY_PATH=/private/tmp/compact036-candidate-fault-build     /private/tmp/compact036-candidate-fault-build/bin/gecode-fault-test     -iter 1 -threads 1 -test "$test"
done
```

For a fresh current accounting control, apply the embedded
`current-instrumentation.patch` directly to a clean HEAD copy and use the same
instrumented model commands. The patch's production-blob preimages match HEAD.

The full model collector and both analyzers are included below. Run the model
collector outside a restricted sandbox because `/usr/bin/time -lp` reads the
macOS clock-rate sysctl. The exact model option is `-propagation reified`.

ASan/UBSan configuration used for the proportional diagnostic run:

```sh
cmake -S SRC -B SAN -G Ninja -DCMAKE_BUILD_TYPE=Debug   '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer'   '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer'   '-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address,undefined'   '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'   -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF
ASAN_OPTIONS=detect_leaks=0 DYLD_LIBRARY_PATH=SAN ./compact036-differential-sanitize
```

## Raw and source appendices

### Raw 108-process model table

```tsv
model	cd	ad	pair	position	variant	instructions	runtime_ms	propagations	nodes	failures	solutions	content_digest	semantic_digest
alpha	1	1	1	1	current	104472515	6.806	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	1	2	candidate	106482876	9.015	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	2	1	candidate	102834735	7.060	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	2	2	current	102949492	6.776	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	3	1	current	102911695	6.830	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	3	2	candidate	101709829	6.837	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	4	1	candidate	101938854	7.021	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	4	2	current	103209068	6.877	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	5	1	current	102994823	7.334	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	5	2	candidate	101725899	7.613	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	6	1	candidate	101672030	6.878	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	6	2	current	102917579	7.015	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	7	1	current	102938585	7.005	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	7	2	candidate	101558123	6.901	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	8	1	candidate	101562212	6.650	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	8	2	current	102864145	6.780	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	9	1	current	102962956	6.963	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	1	1	9	2	candidate	101653580	6.937	50639	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	652f672119d31623100ef272ae5b29ca61f106c107838bc6ad196bb39ae440d7
alpha	8	2	1	1	current	110032847	7.122	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	1	2	candidate	108663678	7.035	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	2	1	candidate	108722145	7.029	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	2	2	current	110035872	7.093	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	3	1	current	110329235	7.130	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	3	2	candidate	108624295	7.028	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	4	1	candidate	108719831	7.087	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	4	2	current	109906683	7.116	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	5	1	current	110336255	7.593	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	5	2	candidate	108685937	6.850	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	6	1	candidate	108691823	7.154	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	6	2	current	110067581	7.203	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	7	1	current	110089170	7.269	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	7	2	candidate	108779770	7.263	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	8	1	candidate	108684859	7.141	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	8	2	current	109947833	7.100	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	9	1	current	109978553	7.177	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	8	2	9	2	candidate	108679723	7.020	61002	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	5f4fb6bb0082eeb5b355a4b7d794170f8ea6df5b874967216958ccf3836ba63e
alpha	32	33	1	1	current	163507594	11.397	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	1	2	candidate	162252875	11.369	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	2	1	candidate	162396764	11.532	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	2	2	current	163312618	11.155	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	3	1	current	163334470	11.470	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	3	2	candidate	162171549	11.482	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	4	1	candidate	162275439	11.752	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	4	2	current	163619760	11.727	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	5	1	current	163453251	11.856	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	5	2	candidate	162496723	11.324	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	6	1	candidate	162149590	11.339	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	6	2	current	163372709	11.359	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	7	1	current	163694206	11.690	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	7	2	candidate	162236012	11.338	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	8	1	candidate	162124923	11.433	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	8	2	current	163362517	11.204	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	9	1	current	163375616	11.348	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
alpha	32	33	9	2	candidate	162156003	11.395	135206	6617	3306	1	ee5542c06ac40141c2f1c7e34da360c73af9f5d3a7bb5e74499d197fe6828a50	515994fe2678b37d5ca34f6d963d827e86ddcc5e3f2d9072a509750e686e527b
black-hole	1	1	1	1	current	179096202	19.500	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	1	2	candidate	181061941	26.603	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	2	1	candidate	179036645	19.733	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	2	2	current	177193542	19.158	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	3	1	current	177771087	20.495	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	3	2	candidate	178931298	19.294	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	4	1	candidate	179049683	19.638	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	4	2	current	177168699	19.073	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	5	1	current	177427357	19.753	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	5	2	candidate	178916732	19.652	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	6	1	candidate	178973474	19.374	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	6	2	current	177929776	19.517	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	7	1	current	177450495	19.018	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	7	2	candidate	179051689	19.772	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	8	1	candidate	178972064	19.442	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	8	2	current	177967084	19.628	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	9	1	current	177477467	19.174	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	1	1	9	2	candidate	179470910	20.415	70065	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	6305fc285c225d0cfa7eec0395d9c3b6583c0bd438485108d2cf699110484143
black-hole	8	2	1	1	current	232911029	26.761	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	1	2	candidate	235606057	27.319	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	2	1	candidate	235845079	26.924	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	2	2	current	234561100	26.522	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	3	1	current	232987820	26.274	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	3	2	candidate	235412688	26.690	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	4	1	candidate	236472755	40.395	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	4	2	current	234022064	28.794	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	5	1	current	232913887	26.500	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	5	2	candidate	235797439	27.122	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	6	1	candidate	235550081	26.795	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	6	2	current	233529530	27.164	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	7	1	current	232953657	26.408	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	7	2	candidate	235505327	26.867	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	8	1	candidate	237204696	27.463	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	8	2	current	233037807	27.192	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	9	1	current	232954783	26.880	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	8	2	9	2	candidate	236605583	26.644	109491	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	c32d57db4703f6fe9931dcf9a94b92c558ba20f19fa309de16bcc72e922d67a7
black-hole	32	33	1	1	current	421595310	55.017	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	1	2	candidate	426620591	56.658	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	2	1	candidate	426488992	57.128	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	2	2	current	421545281	55.990	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	3	1	current	421623216	55.776	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	3	2	candidate	426398355	56.462	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	4	1	candidate	426333186	56.491	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	4	2	current	421485762	55.576	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	5	1	current	421732116	56.150	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	5	2	candidate	426317538	55.731	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	6	1	candidate	426349660	56.533	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	6	2	current	421415491	55.540	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	7	1	current	421538567	55.405	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	7	2	candidate	426277942	56.299	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	8	1	candidate	426405952	56.243	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	8	2	current	421475415	56.039	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	9	1	current	422022201	57.053	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
black-hole	32	33	9	2	candidate	426465900	56.602	322109	484	232	1	f2c21d984c81fe8d3edf8691bb6461b1f932e03bc7d6f3df494febabfddcc1de	b6d5035fd2ddd2ba88e7265ab855b7c67d6b13418e3a0cb4628dd82f737bb9fd
```

### Derived model summary

```tsv
model	setting	current_ins_median	candidate_ins_median	ins_delta_pct	current_ins_cv_pct	candidate_ins_cv_pct	ins_candidate_faster_pairs	current_runtime_median_ms	candidate_runtime_median_ms	runtime_delta_pct	current_runtime_cv_pct	candidate_runtime_cv_pct	runtime_candidate_faster_pairs	semantic_match
alpha	1/1	102949492	101709829	-1.204	0.467	1.474	8/9	6.920	6.919	-0.014	2.460	3.774	4/8	True
alpha	8/2	110035872	108685937	-1.227	0.132	0.037	9/9	7.153	7.058	-1.335	2.150	1.612	7/8	True
alpha	32/33	163375616	162236012	-0.698	0.077	0.072	9/9	11.415	11.414	-0.004	2.090	1.168	3/8	True
black-hole	1/1	177477467	179036645	+0.879	0.314	0.363	0/9	19.346	19.645	+1.548	2.370	1.659	4/8	True
black-hole	8/2	232987820	235797439	+1.206	0.242	0.247	0/9	26.701	26.895	+0.728	2.825	15.588	2/8	True
black-hole	32/33	421545281	426398355	+1.151	0.041	0.023	0/9	55.883	56.477	+1.062	0.871	0.649	2/8	True
```

### Raw 60 paired all-family iterator rows

```tsv
row	order	family	depends	ranges	current_instructions	candidate_instructions	delta_pct	current_ns	candidate_ns	current_checksum	candidate_checksum
1	current,candidate	narrow_r	0	1	16238846	16926896	+4.237	1015833	1087999	393216	393216
2	candidate,current	narrow_r	0	2	17338593	24808774	+43.084	1110375	2174709	983040	983040
3	current,candidate	narrow_r	0	3	19813710	22038729	+11.230	1327209	1435750	1474560	1474560
4	candidate,current	narrow_r	0	64	85073265	86119438	+1.230	5599500	5322124	15728640	15728640
5	current,candidate	narrow_r	0	512	79460581	79632240	+0.216	5083791	5243793	15728640	15728640
6	candidate,current	narrow_r	1	1	24889648	25384781	+1.989	1409458	1452333	393216	393216
7	current,candidate	narrow_r	1	2	32852273	29411554	-10.473	1862917	1688959	983040	983040
8	candidate,current	narrow_r	1	3	39513180	40937749	+3.605	2336918	2568584	1474560	1474560
9	current,candidate	narrow_r	1	64	200643073	201083755	+0.220	18592916	19003834	15728640	15728640
10	candidate,current	narrow_r	1	512	164875444	164736832	-0.084	15887584	15873125	15728640	15728640
11	current,candidate	inter_r	0	1	18008318	18008315	-0.000	1067834	1007000	393216	393216
12	candidate,current	inter_r	0	2	30392581	37612190	+23.755	2664040	3030542	983040	983040
13	current,candidate	inter_r	0	3	37501404	39262500	+4.696	2650208	2674792	1474560	1474560
14	candidate,current	inter_r	0	64	240649400	230227296	-4.331	14348459	20419834	15728640	15728640
15	current,candidate	inter_r	0	512	233841070	221460775	-5.294	13492167	13564126	15728640	15728640
16	candidate,current	inter_r	1	1	29215074	29903199	+2.355	1609708	1687999	393216	393216
17	current,candidate	inter_r	1	2	40716668	37582895	-7.697	2279292	2251124	983040	983040
18	candidate,current	inter_r	1	3	50585469	52448004	+3.682	2971500	3292209	1474560	1474560
19	current,candidate	inter_r	1	64	307806472	308478973	+0.218	24332668	26522126	15728640	15728640
20	candidate,current	inter_r	1	512	271213340	271112749	-0.037	21646000	21230583	15728640	15728640
21	current,candidate	minus_r	0	1	12217874	12699974	+3.946	893042	813293	393216	393216
22	candidate,current	minus_r	0	2	37177723	41921896	+12.761	2462209	3233793	983040	983040
23	current,candidate	minus_r	0	3	45691114	44313395	-3.015	3212292	3089791	1474560	1474560
24	candidate,current	minus_r	0	64	280803056	247098347	-12.003	18362876	16029958	15728640	15728640
25	current,candidate	minus_r	0	512	272020036	237392774	-12.730	18548374	15085375	15728640	15728640
26	candidate,current	minus_r	1	1	30099735	30886139	+2.613	1729833	1768335	393216	393216
27	current,candidate	minus_r	1	2	40917586	37582857	-8.150	2512374	2326750	983040	983040
28	candidate,current	minus_r	1	3	50303840	52067994	+3.507	3276792	3318792	1474560	1474560
29	current,candidate	minus_r	1	64	292331746	296242001	+1.338	23784292	21714126	15728640	15728640
30	candidate,current	minus_r	1	512	255364802	258672355	+1.295	20219166	20709167	15728640	15728640
31	current,candidate	narrow_v	0	1	17626187	17516795	-0.621	1241751	1205832	393216	393216
32	candidate,current	narrow_v	0	2	33265155	39877542	+19.878	2066500	3003292	983040	983040
33	current,candidate	narrow_v	0	3	42211922	43391948	+2.795	2662459	2920292	1474560	1474560
34	candidate,current	narrow_v	0	64	293993072	276594752	-5.918	16503958	15736126	15728640	15728640
35	current,candidate	narrow_v	0	512	287628639	268616602	-6.610	16507209	14993459	15728640	15728640
36	candidate,current	narrow_v	1	1	29804798	29706466	-0.330	1771999	1808416	393216	393216
37	current,candidate	narrow_v	1	2	41711667	37877701	-9.192	2460374	2276459	983040	983040
38	candidate,current	narrow_v	1	3	52863452	53529272	+1.260	3422833	3427125	1474560	1474560
39	current,candidate	narrow_v	1	64	335715879	336657407	+0.280	25755208	25789417	15728640	15728640
40	candidate,current	narrow_v	1	512	300452762	300156274	-0.099	24109875	23949375	15728640	15728640
41	current,candidate	inter_v	0	1	18401572	18106619	-1.603	1167959	1206791	393216	393216
42	candidate,current	inter_v	0	2	33216729	40032820	+20.520	2066584	2904042	983040	983040
43	current,candidate	inter_v	0	3	42058481	43593753	+3.650	2711625	2903958	1474560	1474560
44	candidate,current	inter_v	0	64	291036951	276700325	-4.926	17332833	15663542	15728640	15728640
45	current,candidate	inter_v	0	512	284242979	268908219	-5.395	16799333	15546709	15728640	15728640
46	candidate,current	inter_v	1	1	30001457	29907963	-0.312	1768542	1775833	393216	393216
47	current,candidate	inter_v	1	2	42026950	38074300	-9.405	2535749	2241208	983040	983040
48	candidate,current	inter_v	1	3	52692346	53756576	+2.020	3429791	3461001	1474560	1474560
49	current,candidate	inter_v	1	64	336213255	337752104	+0.458	26257541	26208333	15728640	15728640
50	candidate,current	inter_v	1	512	299410474	300116835	+0.236	23891167	23880042	15728640	15728640
51	current,candidate	minus_v	0	1	12208307	12601520	+3.221	844584	809458	393216	393216
52	candidate,current	minus_v	0	2	38614574	44657381	+15.649	2778333	3266292	983040	983040
53	current,candidate	minus_v	0	3	47129273	48089264	+2.037	3359417	3274791	1474560	1474560
54	candidate,current	minus_v	0	64	284503417	282058595	-0.859	17032375	18785209	15728640	15728640
55	current,candidate	minus_v	0	512	275147497	272271306	-1.045	16501208	18257459	15728640	15728640
56	candidate,current	minus_v	1	1	31180979	30787760	-1.261	1770001	1808291	393216	393216
57	current,candidate	minus_v	1	2	43123845	38954705	-9.668	2557583	2306916	983040	983040
58	candidate,current	minus_v	1	3	54929326	55104716	+0.319	3450292	3676667	1474560	1474560
59	current,candidate	minus_v	1	64	328002055	325481347	-0.769	24389042	24458542	15728640	15728640
60	candidate,current	minus_v	1	512	290838178	287515299	-1.143	22794917	21920917	15728640	15728640
```

### Executed report-extracted iterator validation

The analyzer and TSV were extracted from this report with the exact command
above, then executed without access to the deleted JSON capture. Output
SHA-256: `bf08b663b9414de289d1df7cadb2c4dcaffa340d97d3c01a15bee15437fc83bf`.

```text
input_sha256	775473d7ad28501711501aca3dd93bcf9f2b174ce9cbdc7418b51d54d98d200c
validated_pairs	60
orders	current,candidate=30	candidate,current=30
matrix	6 families x 2 depends x 5 sizes
checksums	all 60 current/candidate pairs match
two_range_family	depends	delta_pct	direction
narrow_r	0	+43.084	current
narrow_r	1	-10.473	candidate
inter_r	0	+23.755	current
inter_r	1	-7.697	candidate
minus_r	0	+12.761	current
minus_r	1	-8.150	candidate
narrow_v	0	+19.878	current
narrow_v	1	-9.192	candidate
inter_v	0	+20.520	current
inter_v	1	-9.405	candidate
minus_v	0	+15.649	current
minus_v	1	-9.668	candidate
depends	rows	median_delta_pct	min_delta_pct	max_delta_pct	candidate_faster
0	30	+0.723	-12.730	+43.084	14/30
1	30	+0.219	-10.473	+3.682	14/30
```

### Raw extended-operation pairs

```json
{"row":1,"variant":"current","result":{"op":"construct","ranges":1,"variables":8192,"batches":3,"units":196608,"ns":621916,"instructions":6528038,"checksum":6144}}
{"row":1,"variant":"candidate","result":{"op":"construct","ranges":1,"variables":8192,"batches":3,"units":196608,"ns":666793,"instructions":6349750,"checksum":6144}}
{"row":2,"variant":"candidate","result":{"op":"construct","ranges":2,"variables":8192,"batches":3,"units":196608,"ns":833042,"instructions":10336354,"checksum":15360}}
{"row":2,"variant":"current","result":{"op":"construct","ranges":2,"variables":8192,"batches":3,"units":196608,"ns":2343583,"instructions":19657695,"checksum":15360}}
{"row":3,"variant":"current","result":{"op":"construct","ranges":3,"variables":8192,"batches":3,"units":196608,"ns":2348584,"instructions":20602286,"checksum":24576}}
{"row":3,"variant":"candidate","result":{"op":"construct","ranges":3,"variables":8192,"batches":3,"units":196608,"ns":1175209,"instructions":14913202,"checksum":24576}}
{"row":4,"variant":"candidate","result":{"op":"construct","ranges":64,"variables":4096,"batches":3,"units":98304,"ns":1948001,"instructions":15389592,"checksum":586752}}
{"row":4,"variant":"current","result":{"op":"construct","ranges":64,"variables":4096,"batches":3,"units":98304,"ns":2687876,"instructions":15290487,"checksum":586752}}
{"row":5,"variant":"current","result":{"op":"construct","ranges":512,"variables":512,"batches":3,"units":12288,"ns":1546333,"instructions":7631898,"checksum":4715520}}
{"row":5,"variant":"candidate","result":{"op":"construct","ranges":512,"variables":512,"batches":3,"units":12288,"ns":2577166,"instructions":10581024,"checksum":4715520}}
{"row":6,"variant":"candidate","result":{"op":"query","ranges":1,"variables":8192,"batches":3,"units":1572864,"ns":7047000,"instructions":103169159,"checksum":504890109}}
{"row":6,"variant":"current","result":{"op":"query","ranges":1,"variables":8192,"batches":3,"units":1572864,"ns":8003584,"instructions":92237690,"checksum":504890109}}
{"row":7,"variant":"current","result":{"op":"query","ranges":2,"variables":8192,"batches":3,"units":1572864,"ns":13902083,"instructions":194678787,"checksum":1209534333}}
{"row":7,"variant":"candidate","result":{"op":"query","ranges":2,"variables":8192,"batches":3,"units":1572864,"ns":18663709,"instructions":205033733,"checksum":1209534333}}
{"row":8,"variant":"candidate","result":{"op":"query","ranges":3,"variables":8192,"batches":3,"units":1572864,"ns":16666791,"instructions":249271914,"checksum":2115505149}}
{"row":8,"variant":"current","result":{"op":"query","ranges":3,"variables":8192,"batches":3,"units":1572864,"ns":16374291,"instructions":223324974,"checksum":2115505149}}
{"row":9,"variant":"current","result":{"op":"query","ranges":64,"variables":4096,"batches":3,"units":786432,"ns":46279917,"instructions":566450274,"checksum":25569336957}}
{"row":9,"variant":"candidate","result":{"op":"query","ranges":64,"variables":4096,"batches":3,"units":786432,"ns":43760291,"instructions":578793830,"checksum":25569336957}}
{"row":10,"variant":"candidate","result":{"op":"query","ranges":512,"variables":512,"batches":3,"units":98304,"ns":36719167,"instructions":473344193,"checksum":25745325693}}
{"row":10,"variant":"current","result":{"op":"query","ranges":512,"variables":512,"batches":3,"units":98304,"ns":35441333,"instructions":471052528,"checksum":25745325693}}
{"row":11,"variant":"current","result":{"op":"iterate","ranges":1,"variables":8192,"batches":3,"units":1572864,"ns":2959916,"instructions":46588034,"checksum":199754493}}
{"row":11,"variant":"candidate","result":{"op":"iterate","ranges":1,"variables":8192,"batches":3,"units":1572864,"ns":2747625,"instructions":46470781,"checksum":199754493}}
{"row":12,"variant":"candidate","result":{"op":"iterate","ranges":2,"variables":8192,"batches":3,"units":3145728,"ns":5167167,"instructions":51945583,"checksum":1204815741}}
{"row":12,"variant":"current","result":{"op":"iterate","ranges":2,"variables":8192,"batches":3,"units":3145728,"ns":3860584,"instructions":56179374,"checksum":1204815741}}
{"row":13,"variant":"current","result":{"op":"iterate","ranges":3,"variables":8192,"batches":3,"units":4718592,"ns":5188082,"instructions":64251234,"checksum":3015183357}}
{"row":13,"variant":"candidate","result":{"op":"iterate","ranges":3,"variables":8192,"batches":3,"units":4718592,"ns":5758251,"instructions":61941648,"checksum":3015183357}}
{"row":14,"variant":"candidate","result":{"op":"iterate","ranges":64,"variables":4096,"batches":3,"units":50331648,"ns":11667583,"instructions":108674255,"checksum":818141011581}}
{"row":14,"variant":"current","result":{"op":"iterate","ranges":64,"variables":4096,"batches":3,"units":50331648,"ns":11731790,"instructions":108797463,"checksum":818141011581}}
{"row":15,"variant":"current","result":{"op":"iterate","ranges":512,"variables":512,"batches":3,"units":50331648,"ns":10546999,"instructions":75191594,"checksum":6590577573501}}
{"row":15,"variant":"candidate","result":{"op":"iterate","ranges":512,"variables":512,"batches":3,"units":50331648,"ns":10713416,"instructions":75502990,"checksum":6590577573501}}
{"row":16,"variant":"candidate","result":{"op":"clone","ranges":1,"variables":8192,"batches":3,"units":96,"ns":7731875,"instructions":55889420,"checksum":13053}}
{"row":16,"variant":"current","result":{"op":"clone","ranges":1,"variables":8192,"batches":3,"units":96,"ns":7620208,"instructions":54175613,"checksum":13053}}
{"row":17,"variant":"current","result":{"op":"clone","ranges":2,"variables":8192,"batches":3,"units":96,"ns":11415292,"instructions":78434005,"checksum":26493}}
{"row":17,"variant":"candidate","result":{"op":"clone","ranges":2,"variables":8192,"batches":3,"units":96,"ns":7742083,"instructions":59293899,"checksum":26493}}
{"row":18,"variant":"candidate","result":{"op":"clone","ranges":3,"variables":8192,"batches":3,"units":96,"ns":11323541,"instructions":80758796,"checksum":39933}}
{"row":18,"variant":"current","result":{"op":"clone","ranges":3,"variables":8192,"batches":3,"units":96,"ns":11033292,"instructions":84582568,"checksum":39933}}
{"row":19,"variant":"current","result":{"op":"clone","ranges":64,"variables":4096,"batches":3,"units":96,"ns":33253166,"instructions":241027041,"checksum":859773}}
{"row":19,"variant":"candidate","result":{"op":"clone","ranges":64,"variables":4096,"batches":3,"units":96,"ns":27055458,"instructions":214963331,"checksum":859773}}
{"row":20,"variant":"candidate","result":{"op":"clone","ranges":512,"variables":512,"batches":3,"units":96,"ns":18964125,"instructions":187798629,"checksum":6880893}}
{"row":20,"variant":"current","result":{"op":"clone","ranges":512,"variables":512,"batches":3,"units":96,"ns":21970791,"instructions":212771061,"checksum":6880893}}
{"row":21,"variant":"current","result":{"op":"clone_first","ranges":1,"variables":8192,"batches":3,"units":48,"ns":5109583,"instructions":27873238,"checksum":7005}}
{"row":21,"variant":"candidate","result":{"op":"clone_first","ranges":1,"variables":8192,"batches":3,"units":48,"ns":4016416,"instructions":28469486,"checksum":7005}}
{"row":22,"variant":"candidate","result":{"op":"clone_first","ranges":2,"variables":8192,"batches":3,"units":48,"ns":4002042,"instructions":30316566,"checksum":14301}}
{"row":22,"variant":"current","result":{"op":"clone_first","ranges":2,"variables":8192,"batches":3,"units":48,"ns":5358292,"instructions":40213670,"checksum":14301}}
{"row":23,"variant":"current","result":{"op":"clone_first","ranges":3,"variables":8192,"batches":3,"units":48,"ns":6212959,"instructions":43787218,"checksum":21597}}
{"row":23,"variant":"candidate","result":{"op":"clone_first","ranges":3,"variables":8192,"batches":3,"units":48,"ns":6124541,"instructions":41729515,"checksum":21597}}
{"row":24,"variant":"candidate","result":{"op":"clone_first","ranges":64,"variables":4096,"batches":3,"units":48,"ns":16399999,"instructions":108657630,"checksum":466653}}
{"row":24,"variant":"current","result":{"op":"clone_first","ranges":64,"variables":4096,"batches":3,"units":48,"ns":14678667,"instructions":121179755,"checksum":466653}}
{"row":25,"variant":"current","result":{"op":"clone_first","ranges":512,"variables":512,"batches":3,"units":48,"ns":13028041,"instructions":107393131,"checksum":3735261}}
{"row":25,"variant":"candidate","result":{"op":"clone_first","ranges":512,"variables":512,"batches":3,"units":48,"ns":10996458,"instructions":95368991,"checksum":3735261}}
{"row":26,"variant":"candidate","result":{"op":"split_collapse","ranges":1,"variables":8192,"batches":3,"units":24576,"ns":492041,"instructions":6970195,"checksum":123645}}
{"row":26,"variant":"current","result":{"op":"split_collapse","ranges":1,"variables":8192,"batches":3,"units":24576,"ns":500459,"instructions":6881392,"checksum":123645}}
{"row":27,"variant":"current","result":{"op":"front_delete","ranges":3,"variables":8192,"batches":3,"units":24576,"ns":768375,"instructions":7620897,"checksum":51462}}
{"row":27,"variant":"candidate","result":{"op":"front_delete","ranges":3,"variables":8192,"batches":3,"units":24576,"ns":607916,"instructions":7276543,"checksum":51462}}
{"row":28,"variant":"candidate","result":{"op":"drop_first","ranges":3,"variables":8192,"batches":3,"units":24576,"ns":537209,"instructions":6981566,"checksum":52605}}
{"row":28,"variant":"current","result":{"op":"drop_first","ranges":3,"variables":8192,"batches":3,"units":24576,"ns":699749,"instructions":8101459,"checksum":52605}}
```

### Raw hand-trace accounting

```text
TRACE bounds_two
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":0,"requested_bytes":0,"frees":0,"freed_bytes":0,"initialized_pairs":0,"capacity_pairs":0,"moved_bytes":0,"copied_bytes":0,"transitions":[1,0,0,0,0,0],"clones":[0,0,0],"first_updates":[0,0,0],"first_update_allocations":[0,0,0],"life_calls":[0,1,0,0],"outcomes":[1,0,0]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":1,"space_requested_sum":2048,"space_requested_max":2048}
bounds_two me=3 status=1 ranges=[0,1][3,4]
TRACE clone_two_split
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":1,"requested_bytes":24,"frees":0,"freed_bytes":0,"initialized_pairs":3,"capacity_pairs":3,"moved_bytes":0,"copied_bytes":24,"transitions":[0,0,0,1,0,0],"clones":[0,1,0],"first_updates":[0,1,0],"first_update_allocations":[0,1,0],"life_calls":[1,1,0,0],"outcomes":[1,0,0]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":2,"space_requested_sum":4096,"space_requested_max":2048}
clone me=3 status=1 ranges=[0,0][2,2][4,4]
source me=0 status=1 ranges=[0,0][2,4]
TRACE external_two_bounds
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":1,"requested_bytes":32,"frees":1,"freed_bytes":32,"initialized_pairs":4,"capacity_pairs":4,"moved_bytes":0,"copied_bytes":0,"transitions":[0,0,1,0,0,1],"clones":[0,0,0],"first_updates":[0,0,0],"first_update_allocations":[0,0,0],"life_calls":[0,0,1,0],"outcomes":[2,0,0]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":1,"space_requested_sum":2048,"space_requested_max":2048}
external-to-inline me=2 status=1 ranges=[0,0][2,2]
inline-to-bounds me=1 status=1 ranges=[0,0]
TRACE failure
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":0,"requested_bytes":0,"frees":0,"freed_bytes":0,"initialized_pairs":0,"capacity_pairs":0,"moved_bytes":0,"copied_bytes":0,"transitions":[0,0,0,0,0,0],"clones":[0,0,0],"first_updates":[0,0,0],"first_update_allocations":[0,0,0],"life_calls":[0,1,0,0],"outcomes":[0,0,1]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":1,"space_requested_sum":2048,"space_requested_max":2048}
failure me=-1 status=1 ranges=[7,7]
TRACE dependent_append
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":1,"requested_bytes":24,"frees":0,"freed_bytes":0,"initialized_pairs":2,"capacity_pairs":3,"moved_bytes":0,"copied_bytes":16,"transitions":[0,1,0,0,0,0],"clones":[0,0,0],"first_updates":[0,0,0],"first_update_allocations":[0,0,0],"life_calls":[0,1,0,0],"outcomes":[1,0,0]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":1,"space_requested_sum":2048,"space_requested_max":2048}
dependent_append me=3 status=1 ranges=[0,0][2,2][4,4]
TRACE rescue_overflow
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":4,"requested_bytes":232,"frees":3,"freed_bytes":136,"initialized_pairs":21,"capacity_pairs":29,"moved_bytes":0,"copied_bytes":136,"transitions":[0,0,0,0,0,0],"clones":[0,0,0],"first_updates":[0,0,0],"first_update_allocations":[0,0,0],"life_calls":[0,1,0,0],"outcomes":[1,0,0]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":1,"space_requested_sum":2048,"space_requested_max":2048}
rescue_overflow me=3 status=1 ranges=[0,1][3,4][6,9][20,21][23,24][26,29][40,41][43,44][46,49][60,61][63,64][66,69]
```

### Raw instrumented candidate model accounting

```text
ROW alpha 1/1
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":44333,"requested_bytes":1436096,"frees":11976,"freed_bytes":333592,"initialized_pairs":171539,"capacity_pairs":179512,"moved_bytes":32512,"copied_bytes":1476264,"transitions":[3930,0,8735,2819,1352,2690],"clones":[33221,19259,33580],"first_updates":[17747,13676,19809],"first_update_allocations":[0,2594,7793],"life_calls":[34828,28192,19615,3451],"outcomes":[72145,16714,951]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":3311,"space_requested_sum":24579072,"space_requested_max":8192}
ROW alpha 8/2
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":49963,"requested_bytes":1608336,"frees":17448,"freed_bytes":494744,"initialized_pairs":188030,"capacity_pairs":201042,"moved_bytes":55568,"copied_bytes":1672184,"transitions":[7438,0,10013,5957,1687,2992],"clones":[36473,18350,31237],"first_updates":[23031,16020,22645],"first_update_allocations":[0,5004,11767],"life_calls":[24364,31088,22872,7762],"outcomes":[97817,26174,970]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":3311,"space_requested_sum":24665088,"space_requested_max":8192}
ROW alpha 32/33
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":69921,"requested_bytes":2165856,"frees":35989,"freed_bytes":953760,"initialized_pairs":245972,"capacity_pairs":270732,"moved_bytes":130296,"copied_bytes":2192512,"transitions":[47843,0,16366,32423,4472,6873],"clones":[67011,6143,12854],"first_updates":[60127,4738,8166],"first_update_allocations":[0,998,4367],"life_calls":[12977,14159,9970,48928],"outcomes":[302965,57951,1017]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":3309,"space_requested_sum":25893888,"space_requested_max":9216}
ROW black-hole 1/1
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":33535,"requested_bytes":1681800,"frees":13960,"freed_bytes":581648,"initialized_pairs":183632,"capacity_pairs":210225,"moved_bytes":380528,"copied_bytes":1566304,"transitions":[1862,340,4136,2412,1072,3544],"clones":[20233,10195,21439],"first_updates":[16048,4579,14684],"first_update_allocations":[96,462,1709],"life_calls":[16556,10278,8662,16679],"outcomes":[43970,176141,55]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":252,"space_requested_sum":22179840,"space_requested_max":264192}
ROW black-hole 8/2
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":38894,"requested_bytes":1969584,"frees":20057,"freed_bytes":859048,"initialized_pairs":208260,"capacity_pairs":246198,"moved_bytes":588608,"copied_bytes":1821624,"transitions":[2888,494,5852,3564,1546,5243],"clones":[19818,10018,21568],"first_updates":[17325,5142,16146],"first_update_allocations":[104,342,2519],"life_calls":[12791,6776,9131,23014],"outcomes":[65770,264611,52]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":244,"space_requested_sum":24160256,"space_requested_max":264192}
ROW black-hole 32/33
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036 {"allocations":89001,"requested_bytes":4449560,"frees":70787,"freed_bytes":3263424,"initialized_pairs":423538,"capacity_pairs":556195,"moved_bytes":3085344,"copied_bytes":3961152,"transitions":[10144,4010,21729,16495,11286,16370],"clones":[18454,20150,25365],"first_updates":[18123,16654,21828],"first_update_allocations":[2668,5699,428],"life_calls":[7364,10839,8142,37932],"outcomes":[288167,715306,50]}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":0,"space_requested_sum":0,"space_requested_max":0}
COMPACT036_MM {"spaces":235,"space_requested_sum":39798784,"space_requested_max":264192}
```

### Raw fault results

```text
TEST ^Fault::IntVar::PairBuffer
Fault::IntVar::PairBuffer +
TEST ^Fault::Clone::AdvisorCopy
Fault::Clone::AdvisorCopy +
TEST ^Fault::Clone::PropagatorCopy
Fault::Clone::PropagatorCopy +
TEST ^Fault::Clone::BrancherCopy
Fault::Clone::BrancherCopy +
```

### Complete model collector

```sh
#!/bin/zsh
set -euo pipefail

compact036_raw=/private/tmp/compact036-evidence-raw/model-campaign
mkdir -p "$compact036_raw"
compact036_table="$compact036_raw/samples.tsv"
printf 'model\tcd\tad\tpair\tposition\tvariant\tinstructions\truntime_ms\tpropagations\tnodes\tfailures\tsolutions\tcontent_digest\tsemantic_digest\n' > "$compact036_table"

compact036_run() {
  local model=$1 cd=$2 ad=$3 pair=$4 position=$5 variant=$6
  local build=/private/tmp/compact036-${variant}-build
  local exe=$build/bin/$model
  local stem=$compact036_raw/${model}-${cd}-${ad}-p${pair}-${position}-${variant}
  local -a extra
  if [[ $model == black-hole ]]; then
    extra=(-propagation reified)
  else
    extra=()
  fi
  DYLD_LIBRARY_PATH=$build /usr/bin/time -lp "$exe" $extra \
    -threads 1 -seed 1 -solutions 1 -interrupt false \
    -c-d "$cd" -a-d "$ad" -time 30000 -mode solution \
    > "$stem.stdout" 2> "$stem.time"
  local instructions runtime propagations nodes failures solutions
  local content_digest semantic_digest
  instructions=$(awk '$2=="instructions" && $3=="retired" {print $1}' "$stem.time")
  runtime=$(awk '/runtime:/ {gsub(/[()]/,"",$3); print $3}' "$stem.stdout")
  propagations=$(awk '/propagations:/ {print $2}' "$stem.stdout")
  nodes=$(awk '/nodes:/ {print $2}' "$stem.stdout")
  failures=$(awk '/failures:/ {print $2}' "$stem.stdout")
  solutions=$(awk '/solutions:/ {print $2}' "$stem.stdout")
  content_digest=$(awk '/^Initial$/{exit} {print}' "$stem.stdout" | shasum -a 256 | awk '{print $1}')
  semantic_digest=$(sed '/runtime:/d' "$stem.stdout" | shasum -a 256 | awk '{print $1}')
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$model" "$cd" "$ad" "$pair" "$position" "$variant" \
    "$instructions" "$runtime" "$propagations" "$nodes" "$failures" \
    "$solutions" "$content_digest" "$semantic_digest" | tee -a "$compact036_table"
}

for model in alpha black-hole; do
  for setting in 1:1 8:2 32:33; do
    cd=${setting%%:*}
    ad=${setting##*:}
    for pair in {1..9}; do
      if (( pair % 2 == 1 )); then
        compact036_run "$model" "$cd" "$ad" "$pair" 1 current
        compact036_run "$model" "$cd" "$ad" "$pair" 2 candidate
      else
        compact036_run "$model" "$cd" "$ad" "$pair" 1 candidate
        compact036_run "$model" "$cd" "$ad" "$pair" 2 current
      fi
    done
  done
done
```

### Complete model analyzer

```python
#!/usr/bin/env python3
import csv
import statistics
from collections import defaultdict
from pathlib import Path

SOURCE = Path("/private/tmp/compact036-evidence-raw/model-campaign/samples.tsv")


def cv(values):
    return 100.0 * statistics.pstdev(values) / statistics.mean(values)


rows = list(csv.DictReader(SOURCE.open(), delimiter="\t"))
if len(rows) != 108:
    raise SystemExit(f"expected 108 samples, found {len(rows)}")

groups = defaultdict(list)
for row in rows:
    groups[(row["model"], int(row["cd"]), int(row["ad"]))].append(row)

print("model\tsetting\tcurrent_ins_median\tcandidate_ins_median\tins_delta_pct"
      "\tcurrent_ins_cv_pct\tcandidate_ins_cv_pct\tins_candidate_faster_pairs"
      "\tcurrent_runtime_median_ms\tcandidate_runtime_median_ms\truntime_delta_pct"
      "\tcurrent_runtime_cv_pct\tcandidate_runtime_cv_pct"
      "\truntime_candidate_faster_pairs\tsemantic_match")
for key in [("alpha",1,1),("alpha",8,2),("alpha",32,33),
            ("black-hole",1,1),("black-hole",8,2),("black-hole",32,33)]:
    group = groups[key]
    by_variant = defaultdict(list)
    by_pair = defaultdict(dict)
    for row in group:
        by_variant[row["variant"]].append(row)
        by_pair[int(row["pair"])][row["variant"]] = row
    current_i = [int(r["instructions"]) for r in by_variant["current"]]
    candidate_i = [int(r["instructions"]) for r in by_variant["candidate"]]
    current_t = [float(r["runtime_ms"]) for r in by_variant["current"]
                 if int(r["pair"]) != 1]
    candidate_t = [float(r["runtime_ms"]) for r in by_variant["candidate"]
                   if int(r["pair"]) != 1]
    imc, ima = statistics.median(current_i), statistics.median(candidate_i)
    tmc, tma = statistics.median(current_t), statistics.median(candidate_t)
    idir = sum(int(p["candidate"]["instructions"]) <
               int(p["current"]["instructions"]) for p in by_pair.values())
    tdir = sum(float(p["candidate"]["runtime_ms"]) <
               float(p["current"]["runtime_ms"])
               for n,p in by_pair.items() if n != 1)
    semantic = len({r["semantic_digest"] for r in group}) == 1 and \
      len({(r["propagations"],r["nodes"],r["failures"],r["solutions"])
           for r in group}) == 1
    print(f"{key[0]}\t{key[1]}/{key[2]}\t{imc:.0f}\t{ima:.0f}\t"
          f"{100*(ima/imc-1):+.3f}\t{cv(current_i):.3f}\t{cv(candidate_i):.3f}\t"
          f"{idir}/9\t{tmc:.3f}\t{tma:.3f}\t{100*(tma/tmc-1):+.3f}\t"
          f"{cv(current_t):.3f}\t{cv(candidate_t):.3f}\t{tdir}/8\t{semantic}")
```

### Complete iterator analyzer

```python
#!/usr/bin/env python3
import csv
import hashlib
import statistics
import sys
from pathlib import Path

SOURCE = Path(sys.argv[1]) if len(sys.argv) == 2 else Path(
    "/private/tmp/compact036-iterator-paired-60.tsv"
)
FAMILIES = ("narrow_r", "inter_r", "minus_r",
            "narrow_v", "inter_v", "minus_v")
SIZES = (1, 2, 3, 64, 512)
FIELDS = (
    "row", "order", "family", "depends", "ranges",
    "current_instructions", "candidate_instructions", "delta_pct",
    "current_ns", "candidate_ns", "current_checksum", "candidate_checksum",
)

payload = SOURCE.read_bytes()
rows = list(csv.DictReader(payload.decode().splitlines(), delimiter="\t"))
if len(rows) != 60:
    raise SystemExit(f"expected 60 paired rows, found {len(rows)}")
if tuple(rows[0]) != FIELDS:
    raise SystemExit(f"unexpected columns: {tuple(rows[0])}")

expected = []
row_number = 0
for family in FAMILIES:
    for depends in (0, 1):
        for ranges in SIZES:
            row_number += 1
            order = "current,candidate" if row_number % 2 else "candidate,current"
            expected.append((row_number, order, family, depends, ranges))

canonical = []
for record, want in zip(rows, expected):
    got = (int(record["row"]), record["order"], record["family"],
           int(record["depends"]), int(record["ranges"]))
    if got != want:
        raise SystemExit(f"matrix/order mismatch: got {got}, expected {want}")
    current_i = int(record["current_instructions"])
    candidate_i = int(record["candidate_instructions"])
    current_ns = int(record["current_ns"])
    candidate_ns = int(record["candidate_ns"])
    current_checksum = int(record["current_checksum"])
    candidate_checksum = int(record["candidate_checksum"])
    if min(current_i, candidate_i, current_ns, candidate_ns) <= 0:
        raise SystemExit(f"non-positive measurement in row {want[0]}")
    if current_checksum != candidate_checksum:
        raise SystemExit(f"checksum mismatch in row {want[0]}")
    delta = 100.0 * (candidate_i / current_i - 1.0)
    if abs(delta - float(record["delta_pct"])) > 0.00051:
        raise SystemExit(f"stored delta mismatch in row {want[0]}")
    canonical.append((want, current_i, candidate_i, delta,
                      current_ns, candidate_ns, current_checksum))

print(f"input_sha256\t{hashlib.sha256(payload).hexdigest()}")
print("validated_pairs\t60")
print("orders\tcurrent,candidate=30\tcandidate,current=30")
print("matrix\t6 families x 2 depends x 5 sizes")
print("checksums\tall 60 current/candidate pairs match")
print("two_range_family\tdepends\tdelta_pct\tdirection")
for want, current_i, candidate_i, delta, _, _, _ in canonical:
    _, _, family, depends, ranges = want
    if ranges == 2:
        direction = "candidate" if candidate_i < current_i else "current"
        print(f"{family}\t{depends}\t{delta:+.3f}\t{direction}")
print("depends\trows\tmedian_delta_pct\tmin_delta_pct\tmax_delta_pct"
      "\tcandidate_faster")
for depends in (0, 1):
    subset = [(delta, candidate_i < current_i)
              for want, current_i, candidate_i, delta, _, _, _ in canonical
              if want[3] == depends]
    deltas = [item[0] for item in subset]
    wins = sum(item[1] for item in subset)
    print(f"{depends}\t{len(subset)}\t{statistics.median(deltas):+.3f}\t"
          f"{min(deltas):+.3f}\t{max(deltas):+.3f}\t{wins}/{len(subset)}")
```

### Complete differential driver

```cpp
#include <gecode/int.hh>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

using namespace Gecode;

struct RawRanges {
  const int* p;
  int n;
  bool operator()(void) const { return n > 0; }
  void operator++(void) { p += 2; --n; }
  int min(void) const { return p[0]; }
  int max(void) const { return p[1]; }
  unsigned int width(void) const {
    return static_cast<unsigned int>(p[1]) -
      static_cast<unsigned int>(p[0]) + 1U;
  }
};

class One : public Space {
public:
  IntVar x;
  explicit One(const IntSet& d) : x(*this,d) {}
  One(One& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new One(*this); }
};

class DeltaObserver : public Propagator {
private:
  class A : public Advisor {
  public:
    A(Space& home, Propagator& p, Council<A>& c) : Advisor(home,p,c) {}
    A(Space& home, A& a) : Advisor(home,a) {}
  };
  Int::IntView x;
  Council<A> c;
  bool advised0;
  bool any0;
  int min0;
  int max0;

  DeltaObserver(Home home, Int::IntView x0)
    : Propagator(home), x(x0), c(home), advised0(false), any0(false),
      min0(0), max0(0) {
    A* a = new (home) A(home,*this,c);
    x.subscribe(home,*a);
  }
  DeltaObserver(Space& home, DeltaObserver& p)
    : Propagator(home,p), advised0(p.advised0), any0(p.any0),
      min0(p.min0), max0(p.max0) {
    x.update(home,p.x);
    c.update(home,p.c);
  }
public:
  static DeltaObserver* post(Home home, Int::IntView x) {
    return new (home) DeltaObserver(home,x);
  }
  bool advised(void) const { return advised0; }
  bool any(void) const { return any0; }
  int min(void) const { return min0; }
  int max(void) const { return max0; }
  Actor* copy(Space& home) override {
    return new (home) DeltaObserver(home,*this);
  }
  PropCost cost(const Space&, const ModEventDelta&) const override {
    return PropCost::unary(PropCost::LO);
  }
  void reschedule(Space&) override {}
  ExecStatus propagate(Space&, const ModEventDelta&) override {
    return ES_FIX;
  }
  ExecStatus advise(Space&, Advisor&, const Delta& d) override {
    advised0 = true;
    any0 = x.any(d);
    if (!any0) {
      min0 = x.min(d);
      max0 = x.max(d);
    }
    return ES_FIX;
  }
  size_t dispose(Space& home) override {
    for (Advisors<A> as(c); as(); ++as)
      x.cancel(home,as.advisor());
    c.dispose(home);
    (void) Propagator::dispose(home);
    return sizeof(*this);
  }
};

static void die(const char* what) {
  std::fprintf(stderr,"FAIL:%s\n",what);
  std::exit(1);
}

static std::string state(One& s) {
  std::ostringstream o;
  SpaceStatus ss = s.status();
  o << "status=" << static_cast<int>(ss);
  if (ss == SS_FAILED)
    return o.str();
  o << ";min=" << s.x.min() << ";max=" << s.x.max()
    << ";size=" << s.x.size() << ";med=" << s.x.med()
    << ";rmin=" << s.x.regret_min() << ";rmax=" << s.x.regret_max()
    << ";ranges=";
  for (IntVarRanges i(s.x); i(); ++i)
    o << '[' << i.min() << ',' << i.max() << ']';
  o << ";values=";
  for (IntVarValues i(s.x); i(); ++i)
    o << i.val() << ',';
  o << ";reverse=";
  Int::IntView v(s.x);
  for (Int::IntVarImpBwd i(v.varimp()); i(); ++i)
    o << '[' << i.min() << ',' << i.max() << ']';
  o << ";membership=";
  const int probes[] = {Int::Limits::min,-101,-10,-1,0,1,7,31,100,
                        Int::Limits::max};
  for (int q : probes)
    o << (s.x.in(q) ? '1' : '0');
  return o.str();
}

static void emit(const char* tag, ModEvent me, One& s) {
  std::printf("%s|me=%d|%s\n",tag,static_cast<int>(me),state(s).c_str());
}

static IntSet rangeset(const std::vector<int>& flat) {
  RawRanges r{flat.data(),static_cast<int>(flat.size()/2)};
  return IntSet(r);
}

static void scalar_cases(void) {
  {
    One s(IntSet(-3,3)); Int::IntView x(s.x);
    emit("bounds-noop",x.gq(s,-3),s);
    emit("bounds-trim",x.gq(s,-1),s);
    emit("bounds-split",x.nq(s,1),s);
    emit("inline-collapse",x.lq(s,0),s);
    emit("assign",x.eq(s,-1),s);
  }
  {
    const int a[][2]={{-100,-90},{-10,-5},{5,9},{100,110}};
    One s(IntSet(a,4)); Int::IntView x(s.x);
    DeltaObserver* d=DeltaObserver::post(s,x);
    ModEvent me=x.gq(s,-97);
    std::printf("delta-low|advised=%d|any=%d|min=%d|max=%d\n",
                d->advised(),d->any(),d->min(),d->max());
    emit("external-gq",me,s);
    emit("external-lq",x.lq(s,107),s);
    emit("external-delete",x.nq(s,7),s);
  }
  {
    const int a[][2]={{Int::Limits::min,Int::Limits::min+2},
                      {Int::Limits::max-2,Int::Limits::max}};
    One s(IntSet(a,2)); Int::IntView x(s.x);
    emit("limits-gq",x.gq(s,Int::Limits::max-1),s);
    emit("limits-lq",x.lq(s,Int::Limits::max-1),s);
  }
  {
    One s(IntSet(4,4)); Int::IntView x(s.x);
    emit("assigned-noop",x.eq(s,4),s);
  }
  {
    One s(IntSet(4,4)); Int::IntView x(s.x);
    emit("assigned-fail",x.nq(s,4),s);
  }
}

static void iterator_case(const char* family, bool depends) {
  const int source[][2]={{0,4},{10,14},{20,24},{30,34}};
  One s(IntSet(source,4));
  Int::IntView x(s.x);
  ModEvent me=Int::ME_INT_FAILED;
  if ((family[0]=='n' || family[0]=='i') && family[7]=='r') {
    Iter::Ranges::Array::Range r[]={{1,3},{11,13},{20,20},{25,29},{32,33}};
    Iter::Ranges::Array i(r,5);
    me=(family[0]=='n') ? x.narrow_r(s,i,depends) : x.inter_r(s,i,depends);
  } else if (family[0]=='m' && family[6]=='r') {
    Iter::Ranges::Array::Range r[]={{1,3},{11,13},{20,20},{25,29},{32,33}};
    Iter::Ranges::Array i(r,5);
    me=x.minus_r(s,i,depends);
  } else {
    int a[]={0,0,2,4,10,12,14,20,22,24,30,32,34,34};
    Iter::Values::Array i(a,14);
    if (family[0]=='n') me=x.narrow_v(s,i,depends);
    else if (family[0]=='i') me=x.inter_v(s,i,depends);
    else me=x.minus_v(s,i,depends);
  }
  std::string tag=std::string(family)+(depends?"-dep":"-ind");
  emit(tag.c_str(),me,s);
}

static void iterator_cases(void) {
  const char* f[]={"narrow_r","inter_r","minus_r",
                   "narrow_v","inter_v","minus_v"};
  for (const char* family : f) {
    iterator_case(family,false);
    iterator_case(family,true);
  }
  {
    const int a[][2]={{0,31},{40,40}};
    One s(IntSet(a,2)); Int::IntView x(s.x);
    Int::ViewRanges<Int::IntView> own(x);
    emit("alias-narrow-r",x.narrow_r(s,own,true),s);
  }
  {
    const int a[][2]={{0,31},{40,40}};
    One s(IntSet(a,2)); Int::IntView x(s.x);
    Int::ViewValues<Int::IntView> own(x);
    emit("alias-inter-v",x.inter_v(s,own,true),s);
  }
  {
    const int a[][2]={{0,31},{40,40}};
    One s(IntSet(a,2)); Int::IntView x(s.x);
    Int::ViewRanges<Int::IntView> own(x);
    emit("alias-minus-r-fail",x.minus_r(s,own,true),s);
  }
  {
    One s(IntSet(0,4)); Int::IntView x(s.x);
    DeltaObserver* d=DeltaObserver::post(s,x);
    Iter::Ranges::Array::Range r[]={{2,2}};
    Iter::Ranges::Array i(r,1);
    ModEvent me=x.minus_r(s,i,false);
    std::printf("delta-range|advised=%d|any=%d\n",d->advised(),d->any());
    emit("minus-r-delta",me,s);
  }
  {
    One s(IntSet(0,4)); Int::IntView x(s.x);
    DeltaObserver* d=DeltaObserver::post(s,x);
    int a[]={2}; Iter::Values::Array i(a,1);
    ModEvent me=x.minus_v(s,i,false);
    std::printf("delta-value|advised=%d|any=%d|min=%d|max=%d\n",
                d->advised(),d->any(),d->min(),d->max());
    emit("minus-v-delta",me,s);
  }
}

static void clone_and_wide(void) {
  {
    const int a[][2]={{-6,-6},{-2,-1},{1,1},{4,4}};
    One source(IntSet(a,4));
    One* clone=static_cast<One*>(source.clone());
    Int::IntView sx(source.x),cx(clone->x);
    emit("clone-source-before",Int::ME_INT_NONE,source);
    emit("clone-copy-update",cx.nq(*clone,1),*clone);
    emit("clone-source-after",sx.nq(source,-2),source);
    delete clone;
  }
  std::vector<int> flat;
  for (int i=0;i<512;i++) {
    flat.push_back(-200000+i*1000);
    flat.push_back(-200000+i*1000+(i%3));
  }
  One s(rangeset(flat)); Int::IntView x(s.x);
  emit("wide-initial",Int::ME_INT_NONE,s);
  Iter::Ranges::Array::Range remove[]={{-199999,-199999},{311000,311000}};
  Iter::Ranges::Array i(remove,2);
  emit("wide-minus",x.minus_r(s,i,false),s);
}

int main(void) {
  scalar_cases();
  iterator_cases();
  clone_and_wide();
  return 0;
}
```

### Complete all-family iterator benchmark

```cpp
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
```

### Complete extended-operations benchmark

```cpp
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
    raw.push_back(k*256);
    raw.push_back(k*256+(singleton?0:127));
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
```

### Complete hand-trace harness

```cpp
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
  if (std::strcmp(trace,"bounds_two")==0) {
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
```

### Candidate production patch, applied to clean HEAD

```diff
diff --git i/gecode/int/var-imp.hpp w/gecode/int/var-imp.hpp
index 57fc97afcd..92622c55f4 100644
--- i/gecode/int/var-imp.hpp
+++ w/gecode/int/var-imp.hpp
@@ -110,21 +110,39 @@ namespace Gecode { namespace Int {
      * bounds queries never dereference external storage.
      */
     RangePair dom;
-    /**
-     * \brief Complete canonical sparse ranges, null in bounds mode
-     *
-     * Storage belongs to this space and is never shared with a clone.
-     */
-    RangePair* _pairs;
-    /// Number of active ranges
+    /// Inline storage for the complete two-range domain
+    struct InlinePairs {
+      RangePair pair[2];
+    };
+    /// Space-owned storage for domains with more than two ranges
+    struct ExternalPairs {
+      RangePair* pair;
+      unsigned int capacity;
+    };
+    /// Storage selected by the common range count
+    union PairStorage {
+      InlinePairs inline_pairs;
+      ExternalPairs external;
+      PairStorage(void) {}
+      ~PairStorage(void) {}
+    } storage;
+    /// Number of active ranges: one is bounds, two is inline, more is external
     unsigned int _range_count;
-    /// Capacity of \a _pairs
-    unsigned int _capacity;
     /// Cardinality of the domain
     unsigned int _size;
 
     /// Return current range storage
     const RangePair* pairs(void) const;
+    /// Return writable current range storage
+    RangePair* pairs(void);
+    /// Return external capacity, or the inline capacity for two ranges
+    unsigned int capacity(void) const;
+    /// Begin the inline union member lifetime
+    void construct_inline(void);
+    /// Replace the inline union member by an external record
+    void construct_external(RangePair* p, unsigned int capacity);
+    /// Release external storage and restore the inline union member
+    void release_external(Space& home);
     /// Return capacity grown from \a current for at least \a required ranges
     GECODE_INT_EXPORT static unsigned int
     next_capacity(unsigned int current, unsigned int required);
diff --git i/gecode/int/var-imp/int.cpp w/gecode/int/var-imp/int.cpp
index fc0d81a992..23c324645a 100644
--- i/gecode/int/var-imp/int.cpp
+++ w/gecode/int/var-imp/int.cpp
@@ -49,35 +49,56 @@ namespace Gecode { namespace Int {
 
   void
   IntVarImp::ensure_capacity(Space& home, unsigned int n) {
-    if (n <= _capacity)
+    if (n <= capacity())
       return;
-    const unsigned int nc = next_capacity(_capacity,n);
-    if (_pairs == nullptr) {
+    const unsigned int oc = capacity();
+    const unsigned int nc = next_capacity(oc,n);
+    if (_range_count <= 2) {
+      const unsigned int initialized = _range_count;
+      const RangePair* old = pairs();
       RangePair* np = resize_buffer(home,nullptr,0,0,nc);
-      np[0] = dom;
-      _pairs = np;
+      for (unsigned int i=0; i<initialized; i++)
+        np[i] = old[i];
+      construct_external(np,nc);
+      // Internal writers complete [0,n) before exposing the object again.
+      _range_count = n;
     } else {
-      _pairs = resize_buffer(home,_pairs,_capacity,_range_count,nc);
+      storage.external.pair = resize_buffer(home,storage.external.pair,oc,
+                                            _range_count,nc);
+      storage.external.capacity = nc;
     }
-    _capacity = nc;
   }
 
   void
   IntVarImp::ensure_output_capacity(Space& home, unsigned int initialized,
                                     unsigned int n) {
-    assert(initialized <= _capacity);
-    if (n <= _capacity)
+    if (n <= 2)
       return;
-    const unsigned int nc = next_capacity(_capacity,n);
-    _pairs = resize_buffer(home,_pairs,_capacity,initialized,nc);
-    _capacity = nc;
+    const unsigned int oc = capacity();
+    assert((_range_count <= 2) || (initialized <= oc));
+    if (n <= oc)
+      return;
+    const unsigned int nc = next_capacity(oc,n);
+    if (_range_count <= 2) {
+      const RangePair* old = pairs();
+      RangePair* np = resize_buffer(home,nullptr,0,0,nc);
+      for (unsigned int i=0; i<initialized; i++)
+        np[i] = old[i];
+      construct_external(np,nc);
+      _range_count = n;
+    } else {
+      storage.external.pair =
+        resize_buffer(home,storage.external.pair,oc,initialized,nc);
+      storage.external.capacity = nc;
+    }
   }
 
   void
   IntVarImp::contract_capacity(Space& home, unsigned int old_count) {
-    assert((_pairs != nullptr) && (_range_count > 1));
-    if ((_capacity <= 1U) || (_range_count >= old_count) ||
-        (_range_count > (_capacity-1U)/4U))
+    assert(_range_count > 2);
+    const unsigned int oc = storage.external.capacity;
+    if ((_range_count >= old_count) ||
+        (_range_count > (oc-1U)/4U))
       return;
     const unsigned int nc =
       std::max(2U,_range_count + ((_range_count+1U) >> 1));
@@ -87,20 +108,20 @@ namespace Gecode { namespace Int {
     } catch (const MemoryExhausted&) {
       return;
     }
+    const RangePair* old = storage.external.pair;
     for (unsigned int i=0; i<_range_count; i++)
-      np[i] = _pairs[i];
-    home.free<RangePair>(_pairs,_capacity);
-    _pairs = np;
-    _capacity = nc;
+      np[i] = old[i];
+    home.free<RangePair>(storage.external.pair,oc);
+    storage.external.pair = np;
+    storage.external.capacity = nc;
   }
 
   void
   IntVarImp::normalize_single_pair(Space& home) {
-    assert((_pairs != nullptr) && (_range_count == 1));
-    const RangePair r = _pairs[0];
-    home.free<RangePair>(_pairs,_capacity);
-    _pairs = nullptr;
-    _capacity = 0;
+    assert(_range_count > 2);
+    const RangePair r = storage.external.pair[0];
+    release_external(home);
+    _range_count = 1;
     dom = r;
   }
 
@@ -146,20 +167,21 @@ namespace Gecode { namespace Int {
   IntVarImp::consistent(void) const {
     if ((_range_count == 0) || (_size == 0))
       return false;
-    if (_pairs == nullptr)
-      return (_range_count == 1) && (_capacity == 0) &&
-        (_size == dom.width());
-    if ((_range_count < 2) || (_capacity < _range_count) ||
-        (dom.min != _pairs[0].min) ||
-        (dom.max != _pairs[_range_count-1].max))
+    if (_range_count == 1)
+      return _size == dom.width();
+    const RangePair* p = pairs();
+    if (((_range_count > 2) &&
+         (storage.external.capacity < _range_count)) ||
+        (dom.min != p[0].min) ||
+        (dom.max != p[_range_count-1].max))
       return false;
     unsigned int s = 0;
     for (unsigned int i=0; i<_range_count; i++) {
-      if (_pairs[i].min > _pairs[i].max)
+      if (p[i].min > p[i].max)
         return false;
-      if ((i > 0) && int_var_touches(_pairs[i-1].max,_pairs[i].min))
+      if ((i > 0) && int_var_touches(p[i-1].max,p[i].min))
         return false;
-      s += _pairs[i].width();
+      s += p[i].width();
     }
     return s == _size;
   }
@@ -191,22 +213,31 @@ namespace Gecode { namespace Int {
     const unsigned int old_count = _range_count;
     if (n == 1) {
       const RangePair r = p[0];
-      if (_pairs != nullptr)
-        home.free<RangePair>(_pairs,_capacity);
-      _pairs = nullptr;
-      _capacity = 0;
+      if (_range_count > 2)
+        release_external(home);
       _range_count = 1;
       dom = r;
       _size = size;
+    } else if (n == 2) {
+      RangePair q[2] = {p[0],p[1]};
+      if (_range_count > 2)
+        release_external(home);
+      storage.inline_pairs.pair[0] = q[0];
+      storage.inline_pairs.pair[1] = q[1];
+      _range_count = 2;
+      dom.min = q[0].min;
+      dom.max = q[1].max;
+      _size = size;
     } else {
       ensure_capacity(home,n);
+      RangePair* out = storage.external.pair;
       for (unsigned int j=0; j<n; j++)
-        _pairs[j] = p[j];
+        out[j] = p[j];
       _range_count = n;
       dom.min = p[0].min;
       dom.max = p[n-1].max;
       _size = size;
-      if (n < old_count)
+      if ((n < old_count) && (old_count > 2))
         contract_capacity(home,old_count);
     }
     assert(consistent());
@@ -226,16 +257,27 @@ namespace Gecode { namespace Int {
     if (n == 1) {
       const RangePair r = p[0];
       home.free<RangePair>(p,capacity);
-      if (_pairs != nullptr)
-        home.free<RangePair>(_pairs,_capacity);
-      _pairs = nullptr;
-      _capacity = 0;
+      if (_range_count > 2)
+        release_external(home);
       dom = r;
+    } else if (n == 2) {
+      const RangePair q[2] = {p[0],p[1]};
+      home.free<RangePair>(p,capacity);
+      if (_range_count > 2)
+        release_external(home);
+      storage.inline_pairs.pair[0] = q[0];
+      storage.inline_pairs.pair[1] = q[1];
+      dom.min = q[0].min;
+      dom.max = q[1].max;
     } else {
-      if (_pairs != nullptr)
-        home.free<RangePair>(_pairs,_capacity);
-      _pairs = p;
-      _capacity = capacity;
+      if (_range_count > 2) {
+        home.free<RangePair>(storage.external.pair,
+                             storage.external.capacity);
+        storage.external.pair = p;
+        storage.external.capacity = capacity;
+      } else {
+        construct_external(p,capacity);
+      }
       dom.min = p[0].min;
       dom.max = p[n-1].max;
     }
@@ -252,15 +294,30 @@ namespace Gecode { namespace Int {
                            unsigned int old_size) {
     if (n == 0)
       return fail(home);
-    assert(_pairs != nullptr);
+    assert(_range_count > 1);
     const unsigned int old_count = _range_count;
+    RangePair* p = pairs();
+    RangePair q[2];
+    if (n <= 2)
+      for (unsigned int i=0; i<n; i++) q[i] = p[i];
     _range_count = n;
     _size = size;
-    dom.min = _pairs[0].min;
-    dom.max = _pairs[n-1].max;
-    if (n == 1)
-      normalize_single_pair(home);
-    else if (n < old_count)
+    if (n <= 2) {
+      if (old_count > 2) {
+        // Restore the old count while releasing the active external member.
+        _range_count = old_count;
+        release_external(home);
+      }
+      for (unsigned int i=0; i<n; i++)
+        storage.inline_pairs.pair[i] = q[i];
+      _range_count = n;
+      dom.min = q[0].min;
+      dom.max = q[n-1].max;
+    } else {
+      dom.min = p[0].min;
+      dom.max = p[n-1].max;
+    }
+    if ((n > 2) && (n < old_count))
       contract_capacity(home,old_count);
     assert(consistent());
     const ModEvent me = classify(old_min,old_max,old_size,
@@ -279,10 +336,8 @@ namespace Gecode { namespace Int {
     const ModEvent me = classify(old_min,old_max,_size,mn,mx,ns);
     if (me == ME_INT_NONE)
       return me;
-    if (_pairs != nullptr)
-      home.free<RangePair>(_pairs,_capacity);
-    _pairs = nullptr;
-    _capacity = 0;
+    if (_range_count > 2)
+      release_external(home);
     _range_count = 1;
     _size = ns;
     dom = RangePair(mn,mx);
@@ -323,46 +378,52 @@ namespace Gecode { namespace Int {
     if (range()) {
       dom.max = m;
       _size = dom.width();
-    } else if (m >= _pairs[_range_count-1].min) {
-      RangePair& tail = _pairs[_range_count-1];
+    } else {
+      RangePair* p = pairs();
+      if (m >= p[_range_count-1].min) {
+      RangePair& tail = p[_range_count-1];
       _size -= static_cast<unsigned int>(tail.max) -
         static_cast<unsigned int>(m);
       tail.max = m;
       dom.max = m;
-    } else if (m < _pairs[1].min) {
+      } else if (m < p[1].min) {
       // Only the first range survives; no discarded widths need counting.
-      dom.max = std::min(m,_pairs[0].max);
-      home.free<RangePair>(_pairs,_capacity);
-      _pairs = nullptr;
-      _capacity = 0;
+      const RangePair r(p[0].min,std::min(m,p[0].max));
+      if (_range_count > 2)
+        release_external(home);
       _range_count = 1;
+      dom = r;
       _size = dom.width();
-    } else if ((_range_count > 2) && (m < _pairs[2].min)) {
+      } else if ((_range_count > 2) && (m < p[2].min)) {
       // Only the first two ranges survive; count those rather than the tail.
       const unsigned int old_count = _range_count;
-      _pairs[1].max = std::min(m,_pairs[1].max);
-      dom.max = _pairs[1].max;
+      RangePair q[2] = {p[0],p[1]};
+      q[1].max = std::min(m,q[1].max);
+      release_external(home);
+      storage.inline_pairs.pair[0] = q[0];
+      storage.inline_pairs.pair[1] = q[1];
       _range_count = 2;
-      _size = _pairs[0].width() + _pairs[1].width();
-      if (_range_count <= (_capacity-1U)/4U)
-        contract_capacity(home,old_count);
-    } else {
+      dom.max = q[1].max;
+      _size = q[0].width() + q[1].width();
+      (void) old_count;
+      } else {
       const unsigned int old_count = _range_count;
       unsigned int last = old_count-1;
       unsigned int removed = 0;
       // Locate the surviving range while counting the discarded values.
-      while (_pairs[last].min > m)
-        removed += _pairs[last--].width();
-      const int new_max = std::min(m,_pairs[last].max);
-      removed += static_cast<unsigned int>(_pairs[last].max) -
+      while (p[last].min > m)
+        removed += p[last--].width();
+      const int new_max = std::min(m,p[last].max);
+      removed += static_cast<unsigned int>(p[last].max) -
         static_cast<unsigned int>(new_max);
-      _pairs[last].max = new_max;
+      p[last].max = new_max;
       dom.max = new_max;
       _range_count = last+1;
       _size -= removed;
-      if ((_range_count < old_count) &&
-          (_range_count <= (_capacity-1U)/4U))
+      if ((_range_count > 2) && (_range_count < old_count) &&
+          (_range_count <= (storage.external.capacity-1U)/4U))
         contract_capacity(home,old_count);
+      }
     }
     const ModEvent me = assigned() ? ME_INT_VAL : ME_INT_BND;
     assert(consistent());
@@ -377,54 +438,60 @@ namespace Gecode { namespace Int {
     if (range()) {
       dom.min = m;
       _size = dom.width();
-    } else if (m <= _pairs[0].max) {
-      RangePair& head = _pairs[0];
+    } else {
+      RangePair* p = pairs();
+      if (m <= p[0].max) {
+      RangePair& head = p[0];
       _size -= static_cast<unsigned int>(m) -
         static_cast<unsigned int>(head.min);
       head.min = m;
       dom.min = m;
-    } else if (m > _pairs[_range_count-2].max) {
+      } else if (m > p[_range_count-2].max) {
       // Only the last range survives; neither a sum nor a suffix move is needed.
-      dom.min = std::max(m,_pairs[_range_count-1].min);
-      home.free<RangePair>(_pairs,_capacity);
-      _pairs = nullptr;
-      _capacity = 0;
+      const RangePair r(std::max(m,p[_range_count-1].min),
+                        p[_range_count-1].max);
+      if (_range_count > 2)
+        release_external(home);
       _range_count = 1;
+      dom = r;
       _size = dom.width();
-    } else if ((_range_count > 2) &&
-               (m > _pairs[_range_count-3].max)) {
+      } else if ((_range_count > 2) &&
+                 (m > p[_range_count-3].max)) {
       // Only the last two ranges survive; count and move that fixed suffix.
       const unsigned int old_count = _range_count;
       RangePair tail[2] = {
-        _pairs[_range_count-2], _pairs[_range_count-1]
+        p[_range_count-2], p[_range_count-1]
       };
       tail[0].min = std::max(m,tail[0].min);
-      _pairs[0] = tail[0];
-      _pairs[1] = tail[1];
+      release_external(home);
+      storage.inline_pairs.pair[0] = tail[0];
+      storage.inline_pairs.pair[1] = tail[1];
       dom.min = tail[0].min;
+      dom.max = tail[1].max;
       _range_count = 2;
       _size = tail[0].width() + tail[1].width();
-      if (_range_count <= (_capacity-1U)/4U)
-        contract_capacity(home,old_count);
-    } else {
+      (void) old_count;
+      } else {
       const unsigned int old_count = _range_count;
       unsigned int first = 0;
       unsigned int removed = 0;
       // Locate the surviving range while counting the discarded values.
-      while (_pairs[first].max < m)
-        removed += _pairs[first++].width();
-      const int new_min = std::max(m,_pairs[first].min);
+      while (p[first].max < m)
+        removed += p[first++].width();
+      const int new_min = std::max(m,p[first].min);
       removed += static_cast<unsigned int>(new_min) -
-        static_cast<unsigned int>(_pairs[first].min);
-      _pairs[first].min = new_min;
+        static_cast<unsigned int>(p[first].min);
+      p[first].min = new_min;
       dom.min = new_min;
       _range_count -= first;
       _size -= removed;
       if (first > 0) {
-        std::memmove(_pairs,_pairs+first,_range_count*sizeof(RangePair));
-        if (_range_count <= (_capacity-1U)/4U)
+        std::memmove(p,p+first,_range_count*sizeof(RangePair));
+        if ((_range_count > 2) &&
+            (_range_count <= (storage.external.capacity-1U)/4U))
           contract_capacity(home,old_count);
       }
+      }
     }
     const ModEvent me = assigned() ? ME_INT_VAL : ME_INT_BND;
     assert(consistent());
@@ -435,12 +502,13 @@ namespace Gecode { namespace Int {
   ModEvent
   IntVarImp::eq_full(Space& home, int m) {
     // The outer bounds were checked by eq; endpoints are always members.
-    if (_pairs != nullptr) {
+    if (_range_count > 1) {
+      const RangePair* p = pairs();
       if ((m != dom.min) && (m != dom.max) && (find_point(m) < 0))
         return fail(home);
-      home.free<RangePair>(_pairs,_capacity);
-      _pairs = nullptr;
-      _capacity = 0;
+      (void) p;
+      if (_range_count > 2)
+        release_external(home);
       _range_count = 1;
     }
     dom = RangePair(m,m);
@@ -465,11 +533,9 @@ namespace Gecode { namespace Int {
         _size--;
         me = assigned() ? ME_INT_VAL : ME_INT_BND;
       } else {
-        // A bounds split always creates exactly two ranges.
-        _pairs = resize_buffer(home,nullptr,0,0,2);
-        _capacity = 2;
-        _pairs[0] = RangePair(dom.min,m-1);
-        _pairs[1] = RangePair(m+1,dom.max);
+        // A bounds split initializes the inline two-pair member.
+        storage.inline_pairs.pair[0] = RangePair(dom.min,m-1);
+        storage.inline_pairs.pair[1] = RangePair(m+1,dom.max);
         _range_count = 2;
         _size--;
         me = ME_INT_DOM;
@@ -480,8 +546,9 @@ namespace Gecode { namespace Int {
     }
 
     // nq has already checked the outer bounds; endpoint ranges need no search.
-    const int idx = (m <= _pairs[0].max) ? 0
-      : (m >= _pairs[_range_count-1].min)
+    RangePair* p = pairs();
+    const int idx = (m <= p[0].max) ? 0
+      : (m >= p[_range_count-1].min)
       ? static_cast<int>(_range_count)-1
       : (_range_count == 2) ? -1 : find_point(m);
     if (idx < 0)
@@ -489,68 +556,80 @@ namespace Gecode { namespace Int {
     ModEvent me = ((m == dom.min) || (m == dom.max))
       ? ME_INT_BND : ME_INT_DOM;
     const unsigned int old_count = _range_count;
-    const RangePair cur = _pairs[idx];
+    const RangePair cur = p[idx];
     if ((cur.min == m) && (cur.max == m)) {
       if (_range_count == 2) {
         // The other range becomes the inline domain directly.
-        dom = _pairs[1-static_cast<unsigned int>(idx)];
-        home.free<RangePair>(_pairs,_capacity);
-        _pairs = nullptr;
-        _capacity = 0;
+        dom = p[1-static_cast<unsigned int>(idx)];
         _range_count = 1;
       } else {
         const unsigned int following =
           _range_count - static_cast<unsigned int>(idx) - 1;
         if (following > 0)
-          std::memmove(_pairs+idx,_pairs+idx+1,
+          std::memmove(p+idx,p+idx+1,
                        following*sizeof(RangePair));
-        _range_count--;
+        const unsigned int nc = _range_count-1;
         if (idx == 0)
-          dom.min = _pairs[0].min;
+          dom.min = p[0].min;
         if (following == 0)
-          dom.max = _pairs[_range_count-1].max;
+          dom.max = p[nc-1].max;
+        if (nc == 2) {
+          RangePair q[2] = {p[0],p[1]};
+          release_external(home);
+          storage.inline_pairs.pair[0] = q[0];
+          storage.inline_pairs.pair[1] = q[1];
+        }
+        _range_count = nc;
       }
     } else if (cur.min == m) {
-      _pairs[idx].min++;
+      p[idx].min++;
       if (idx == 0)
         dom.min++;
     } else if (cur.max == m) {
-      _pairs[idx].max--;
+      p[idx].max--;
       if (static_cast<unsigned int>(idx)+1 == _range_count)
         dom.max--;
     } else {
       const unsigned int following =
         _range_count - static_cast<unsigned int>(idx) - 1;
-      if (_range_count == _capacity) {
+      if ((_range_count == 2) ||
+          (_range_count == storage.external.capacity)) {
         // Copy directly around the inserted pair while growing. Growing the
         // old buffer first would copy the suffix and then move it once more.
-        const unsigned int nc = next_capacity(_capacity,_range_count+1);
+        const unsigned int oc = capacity();
+        const unsigned int nc = next_capacity(oc,_range_count+1);
 #ifdef GECODE_HAS_FAULT_INJECTION
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         RangePair* np = home.alloc<RangePair>(nc);
         if (idx > 0)
-          std::memcpy(np,_pairs,static_cast<unsigned int>(idx)*sizeof(RangePair));
+          std::memcpy(np,p,static_cast<unsigned int>(idx)*sizeof(RangePair));
         np[idx] = RangePair(cur.min,m-1);
         np[idx+1] = RangePair(m+1,cur.max);
         if (following > 0)
-          std::memcpy(np+idx+2,_pairs+idx+1,
+          std::memcpy(np+idx+2,p+idx+1,
                       following*sizeof(RangePair));
-        home.free<RangePair>(_pairs,_capacity);
-        _pairs = np;
-        _capacity = nc;
+        if (_range_count > 2) {
+          home.free<RangePair>(storage.external.pair,
+                               storage.external.capacity);
+          storage.external.pair = np;
+          storage.external.capacity = nc;
+        } else {
+          construct_external(np,nc);
+        }
+        p = np;
       } else {
         if (following > 0)
-          std::memmove(_pairs+idx+2,_pairs+idx+1,
+          std::memmove(p+idx+2,p+idx+1,
                        following*sizeof(RangePair));
-        _pairs[idx].max = m-1;
-        _pairs[idx+1] = RangePair(m+1,cur.max);
+        p[idx].max = m-1;
+        p[idx+1] = RangePair(m+1,cur.max);
       }
       _range_count++;
     }
     _size--;
-    if ((_range_count > 1) && (_range_count < old_count) &&
-        (_range_count <= (_capacity-1U)/4U))
+    if ((_range_count > 2) && (_range_count < old_count) &&
+        (_range_count <= (storage.external.capacity-1U)/4U))
       contract_capacity(home,old_count);
     if (_size == 1)
       me = ME_INT_VAL;
@@ -561,13 +640,20 @@ namespace Gecode { namespace Int {
 
   forceinline
   IntVarImp::IntVarImp(Space& home, IntVarImp& x)
-    : IntVarImpBase(home,x), dom(x.dom), _pairs(nullptr),
-      _range_count(x._range_count), _capacity(0), _size(x._size) {
-    if (x._pairs != nullptr) {
-      _capacity = _range_count;
-      _pairs = resize_buffer(home,nullptr,0,0,_capacity);
+    : IntVarImpBase(home,x), dom(x.dom), storage(),
+      _range_count(x._range_count), _size(x._size) {
+    if (_range_count <= 2) {
+      construct_inline();
+      if (_range_count == 2) {
+        storage.inline_pairs.pair[0] = x.storage.inline_pairs.pair[0];
+        storage.inline_pairs.pair[1] = x.storage.inline_pairs.pair[1];
+      }
+    } else {
+      const unsigned int c = _range_count;
+      RangePair* p = resize_buffer(home,nullptr,0,0,c);
       for (unsigned int i=0; i<_range_count; i++)
-        _pairs[i] = x._pairs[i];
+        p[i] = x.storage.external.pair[i];
+      new (&storage.external) ExternalPairs{p,c};
     }
     assert(consistent());
   }
diff --git i/gecode/int/var-imp/int.hpp w/gecode/int/var-imp/int.hpp
index 2c04f42371..d1a7d84f37 100644
--- i/gecode/int/var-imp/int.hpp
+++ w/gecode/int/var-imp/int.hpp
@@ -92,9 +92,45 @@ namespace Gecode { namespace Int {
    *
    */
 
+  forceinline void
+  IntVarImp::construct_inline(void) {
+    new (&storage.inline_pairs) InlinePairs;
+  }
+
+  forceinline void
+  IntVarImp::construct_external(RangePair* p, unsigned int c) {
+    storage.inline_pairs.~InlinePairs();
+    new (&storage.external) ExternalPairs{p,c};
+  }
+
+  forceinline void
+  IntVarImp::release_external(Space& home) {
+    assert(_range_count > 2);
+    home.free<RangePair>(storage.external.pair,storage.external.capacity);
+    storage.external.~ExternalPairs();
+    construct_inline();
+  }
+
   forceinline const IntVarImp::RangePair*
   IntVarImp::pairs(void) const {
-    return (_pairs == nullptr) ? &dom : _pairs;
+    if (_range_count == 1)
+      return &dom;
+    return (_range_count == 2) ? storage.inline_pairs.pair
+      : storage.external.pair;
+  }
+
+  forceinline IntVarImp::RangePair*
+  IntVarImp::pairs(void) {
+    if (_range_count == 1)
+      return &dom;
+    return (_range_count == 2) ? storage.inline_pairs.pair
+      : storage.external.pair;
+  }
+
+  forceinline unsigned int
+  IntVarImp::capacity(void) const {
+    return (_range_count > 2) ? storage.external.capacity
+      : ((_range_count == 2) ? 2U : 0U);
   }
 
   forceinline const IntVarImp::RangePair*
@@ -115,22 +151,34 @@ namespace Gecode { namespace Int {
 
   forceinline
   IntVarImp::IntVarImp(Space& home, int min, int max)
-    : IntVarImpBase(home), dom(min,max), _pairs(nullptr),
-      _range_count(1), _capacity(0), _size(int_var_width(min,max)) {
+    : IntVarImpBase(home), dom(min,max), storage(),
+      _range_count(1), _size(int_var_width(min,max)) {
+    construct_inline();
     assert(consistent());
   }
 
   forceinline
   IntVarImp::IntVarImp(Space& home, const IntSet& d)
     : IntVarImpBase(home), dom(d.min(),d.max()),
-      _pairs(nullptr), _range_count(1), _capacity(0), _size(d.size()) {
+      storage(), _range_count(1), _size(d.size()) {
+    construct_inline();
     assert(d.ranges() > 0);
     if (d.ranges() > 1) {
-      _range_count = static_cast<unsigned int>(d.ranges());
-      ensure_capacity(home,_range_count);
-      for (unsigned int i=0; i<_range_count; i++) {
-        _pairs[i].min = d.min(static_cast<int>(i));
-        _pairs[i].max = d.max(static_cast<int>(i));
+      const unsigned int n = static_cast<unsigned int>(d.ranges());
+      RangePair* p;
+      if (n == 2) {
+        _range_count = 2;
+        p = storage.inline_pairs.pair;
+      } else {
+        const unsigned int c = next_capacity(0,n);
+        RangePair* np = resize_buffer(home,nullptr,0,0,c);
+        construct_external(np,c);
+        _range_count = n;
+        p = np;
+      }
+      for (unsigned int i=0; i<n; i++) {
+        p[i].min = d.min(static_cast<int>(i));
+        p[i].max = d.max(static_cast<int>(i));
       }
     }
     assert(consistent());
@@ -160,7 +208,7 @@ namespace Gecode { namespace Int {
 
   forceinline bool
   IntVarImp::range(void) const {
-    return _pairs == nullptr;
+    return _range_count == 1;
   }
 
   forceinline bool
@@ -180,23 +228,25 @@ namespace Gecode { namespace Int {
 
   forceinline unsigned int
   IntVarImp::regret_min(void) const {
-    if (_pairs == nullptr)
+    if (_range_count == 1)
       return (_size == 1) ? 0U : 1U;
-    if (_pairs[0].min != _pairs[0].max)
+    const RangePair* p = pairs();
+    if (p[0].min != p[0].max)
       return 1U;
-    return static_cast<unsigned int>(_pairs[1].min) -
-      static_cast<unsigned int>(_pairs[0].min);
+    return static_cast<unsigned int>(p[1].min) -
+      static_cast<unsigned int>(p[0].min);
   }
 
   forceinline unsigned int
   IntVarImp::regret_max(void) const {
-    if (_pairs == nullptr)
+    if (_range_count == 1)
       return (_size == 1) ? 0U : 1U;
-    const RangePair& r = _pairs[_range_count-1];
+    const RangePair* p = pairs();
+    const RangePair& r = p[_range_count-1];
     if (r.min != r.max)
       return 1U;
     return static_cast<unsigned int>(r.max) -
-      static_cast<unsigned int>(_pairs[_range_count-2].max);
+      static_cast<unsigned int>(p[_range_count-2].max);
   }
 
 
@@ -522,8 +572,8 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     RangePair local[16];
-    RangePair* out = (_pairs == nullptr) ? local : _pairs;
-    unsigned int capacity = (_pairs == nullptr) ? 16U : _capacity;
+    RangePair* out = (_range_count == 1) ? local : pairs();
+    unsigned int capacity = (_range_count == 1) ? 16U : this->capacity();
     unsigned int n = 0;
     unsigned int s = 0;
     while (i()) {
@@ -542,22 +592,17 @@ namespace Gecode { namespace Int {
         ensure_output_capacity(home,(out == local) ? 0U : n,n+1);
         if (out == local)
           for (unsigned int j=0; j<n; j++)
-            _pairs[j] = local[j];
-        out = _pairs;
-        capacity = _capacity;
+            storage.external.pair[j] = local[j];
+        out = storage.external.pair;
+        capacity = storage.external.capacity;
       }
       out[n++] = p;
       s += p.width();
     }
     if (n == 0)
       return fail(home);
-    if (out == local) {
-      if (n == 1)
-        return set_interval(home,local[0].min,local[0].max);
-      ensure_output_capacity(home,0,n);
-      for (unsigned int j=0; j<n; j++)
-        _pairs[j] = local[j];
-    }
+    if (out == local)
+      return commit_result(home,local,n,s,old_min,old_max);
     return finish_direct(home,n,s,old_min,old_max,old_size);
   }
 
@@ -574,7 +619,7 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     const unsigned int old_count = _range_count;
-    if (_pairs == nullptr) {
+    if (_range_count == 1) {
       while (i() && (i.max() < old_min))
         ++i;
       if (!i() || (i.min() > old_max))
@@ -598,8 +643,8 @@ namespace Gecode { namespace Int {
           } else {
             ensure_output_capacity(home,0,17);
             for (unsigned int j=0; j<ln; j++)
-              _pairs[j] = local[j];
-            _pairs[ln++] = p;
+              storage.external.pair[j] = local[j];
+            storage.external.pair[ln++] = p;
             ls += p.width();
             ++i;
             while (i() && (i.min() <= old_max)) {
@@ -607,7 +652,7 @@ namespace Gecode { namespace Int {
                             std::min(old_max,i.max()));
               if (p.min <= p.max) {
                 ensure_output_capacity(home,ln,ln+1);
-                _pairs[ln++] = p;
+                storage.external.pair[ln++] = p;
                 ls += p.width();
               }
               ++i;
@@ -626,6 +671,8 @@ namespace Gecode { namespace Int {
     unsigned int frontier_n = 0;
     RangePair* result = nullptr;
     unsigned int result_capacity = 0;
+    RangePair* work = pairs();
+    const unsigned int work_capacity = capacity();
     bool detached = false;
     RangePair single;
     bool have_single = false;
@@ -653,7 +700,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
-        for (unsigned int j=0; j<n; j++) result[j] = _pairs[j];
+        for (unsigned int j=0; j<n; j++) result[j] = work[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
         result = resize_buffer(home,result,result_capacity,n,nc);
@@ -664,7 +711,7 @@ namespace Gecode { namespace Int {
     auto write = [&](const RangePair& p) {
       if (!detached && (n == read) && (read < old_count)) {
         if (frontier_n < 2)
-          frontier[frontier_n++] = _pairs[read++];
+          frontier[frontier_n++] = work[read++];
         else
           grow_result(n+1);
       }
@@ -672,11 +719,11 @@ namespace Gecode { namespace Int {
         grow_result(n+1);
         result[n++] = p;
       } else {
-        if (n == _capacity) {
+        if (n == work_capacity) {
           grow_result(n+1);
           result[n++] = p;
         } else {
-          _pairs[n++] = p;
+          work[n++] = p;
         }
       }
     };
@@ -702,7 +749,7 @@ namespace Gecode { namespace Int {
           frontier[0] = frontier[1];
         frontier_n--;
       } else {
-        source = _pairs[read++];
+        source = work[read++];
       }
       while (i() && (i.max() < source.min))
         ++i;
@@ -715,10 +762,10 @@ namespace Gecode { namespace Int {
           kept += p.width();
           if (aligned && (emitted++ == 0)) {
             assert(n+1 == read);
-            if (_pairs[n].min != p.min)
-              _pairs[n].min = p.min;
-            if (_pairs[n].max != p.max)
-              _pairs[n].max = p.max;
+            if (work[n].min != p.min)
+              work[n].min = p.min;
+            if (work[n].max != p.max)
+              work[n].max = p.max;
             n++;
           } else {
             aligned = false;
@@ -742,7 +789,7 @@ namespace Gecode { namespace Int {
     }
     if (n == 1) {
       const RangePair p = have_single ? single
-        : (detached ? result[0] : _pairs[0]);
+        : (detached ? result[0] : work[0]);
       if (detached)
         home.free<RangePair>(result,result_capacity);
       return set_interval(home,p.min,p.max);
@@ -773,8 +820,16 @@ namespace Gecode { namespace Int {
     const int old_max = max();
     const unsigned int old_size = size();
     const unsigned int old_count = _range_count;
-    if (_pairs == nullptr)
-      ensure_capacity(home,2);
+    RangePair* work;
+    unsigned int work_capacity;
+    if (_range_count == 1) {
+      storage.inline_pairs.pair[0] = dom;
+      work = storage.inline_pairs.pair;
+      work_capacity = 2;
+    } else {
+      work = pairs();
+      work_capacity = capacity();
+    }
     unsigned int read = 0;
     unsigned int n = 0;
     unsigned int removed = 0;
@@ -799,7 +854,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
-        for (unsigned int j=0; j<n; j++) result[j] = _pairs[j];
+        for (unsigned int j=0; j<n; j++) result[j] = work[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
         result = resize_buffer(home,result,result_capacity,n,nc);
@@ -810,18 +865,18 @@ namespace Gecode { namespace Int {
     auto write = [&](const RangePair& p) {
       if (!detached && (n == read) && (read < old_count)) {
         if (frontier_n < 2)
-          frontier[frontier_n++] = _pairs[read++];
+          frontier[frontier_n++] = work[read++];
         else
           grow_result(n+1);
       }
       if (detached) {
         grow_result(n+1);
         result[n++] = p;
-      } else if (n == _capacity) {
+      } else if (n == work_capacity) {
         grow_result(n+1);
         result[n++] = p;
       } else {
-        _pairs[n++] = p;
+        work[n++] = p;
       }
     };
 
@@ -829,10 +884,10 @@ namespace Gecode { namespace Int {
     auto emit = [&](const RangePair& p) {
       if (aligned && (emitted++ == 0)) {
         assert(n+1 == read);
-        if (_pairs[n].min != p.min)
-          _pairs[n].min = p.min;
-        if (_pairs[n].max != p.max)
-          _pairs[n].max = p.max;
+        if (work[n].min != p.min)
+          work[n].min = p.min;
+        if (work[n].max != p.max)
+          work[n].max = p.max;
         n++;
       } else {
         aligned = false;
@@ -848,7 +903,7 @@ namespace Gecode { namespace Int {
           frontier[0] = frontier[1];
         frontier_n--;
       } else {
-        source = _pairs[read++];
+        source = work[read++];
       }
       int lo = source.min;
       bool remove_tail = false;
@@ -879,21 +934,31 @@ namespace Gecode { namespace Int {
           frontier_n = 0;
           const unsigned int untouched = old_count-read;
           if (untouched > 0) {
-            std::memcpy(result+n,_pairs+read,
+            std::memcpy(result+n,work+read,
                         untouched*sizeof(RangePair));
             n += untouched;
             read = old_count;
           }
         } else {
           const unsigned int untouched = old_count-read;
-          ensure_output_capacity(home,std::max(old_count,n),
-                                 n+frontier_n+untouched);
-          if ((untouched > 0) && (n+frontier_n != read))
-            std::memmove(_pairs+n+frontier_n,_pairs+read,
-                         untouched*sizeof(RangePair));
-          for (unsigned int j=0; j<frontier_n; j++)
-            _pairs[n+j] = frontier[j];
-          n += frontier_n+untouched;
+          const unsigned int required = n+frontier_n+untouched;
+          if (required > work_capacity) {
+            grow_result(required);
+            for (unsigned int j=0; j<frontier_n; j++)
+              result[n++] = frontier[j];
+            if (untouched > 0) {
+              std::memcpy(result+n,work+read,
+                          untouched*sizeof(RangePair));
+              n += untouched;
+            }
+          } else {
+            if ((untouched > 0) && (n+frontier_n != read))
+              std::memmove(work+n+frontier_n,work+read,
+                           untouched*sizeof(RangePair));
+            for (unsigned int j=0; j<frontier_n; j++)
+              work[n+j] = frontier[j];
+            n += frontier_n+untouched;
+          }
           frontier_n = 0;
           read = old_count;
         }
@@ -906,6 +971,13 @@ namespace Gecode { namespace Int {
     if (detached)
       return adopt_result(home,result,n,result_capacity,old_size-removed,
                           old_min,old_max,old_size);
+    if (n == 1)
+      return set_interval(home,work[0].min,work[0].max);
+    if (old_count == 1) {
+      _range_count = 2;
+      dom.min = work[0].min;
+      dom.max = work[1].max;
+    }
     return finish_direct(home,n,old_size-removed,
                          old_min,old_max,old_size);
   }
```

### Candidate instrumentation and poisoning patch, applied after candidate patch

```diff
diff --git a/gecode/int/var-imp/int.cpp b/gecode/int/var-imp/int.cpp
index 23c3246..84059a4 100644
--- a/gecode/int/var-imp/int.cpp
+++ b/gecode/int/var-imp/int.cpp
@@ -36,9 +36,135 @@
  */
 
 #include <gecode/int.hh>
+#include <cstdio>
+#include <unordered_map>
+
+namespace {
+  struct Compact036Counters {
+    struct Life {
+      unsigned int calls=0;
+      int clone_mode=-1;
+      bool first_seen=false;
+    };
+    struct Active {
+      unsigned int depth=0;
+      unsigned int old_ranges=0;
+      bool allocated=false;
+    };
+    unsigned long long allocations=0, requested_bytes=0;
+    unsigned long long frees=0, freed_bytes=0;
+    unsigned long long initialized_pairs=0, capacity_pairs=0;
+    unsigned long long moved_bytes=0, copied_bytes=0;
+    unsigned long long transitions[6]{};
+    unsigned long long clones[3]{};
+    unsigned long long first_updates[3]{}, first_update_allocations[3]{};
+    unsigned long long life_calls[4]{};
+    unsigned long long success=0, noop=0, failed=0;
+    std::unordered_map<const void*,Life> lives;
+    std::unordered_map<const void*,Active> active;
+
+    static unsigned int mode(unsigned int n) {
+      return n==1 ? 0U : n==2 ? 1U : 2U;
+    }
+    void finish_life(const Life& l) {
+      const unsigned int b=l.calls==0 ? 0U : l.calls==1 ? 1U :
+        l.calls<=3 ? 2U : 3U;
+      life_calls[b]++;
+    }
+    ~Compact036Counters(void) {
+      for (const auto& e : lives) finish_life(e.second);
+      std::fprintf(stderr,
+        "COMPACT036 {\"allocations\":%llu,\"requested_bytes\":%llu,"
+        "\"frees\":%llu,\"freed_bytes\":%llu,"
+        "\"initialized_pairs\":%llu,\"capacity_pairs\":%llu,"
+        "\"moved_bytes\":%llu,\"copied_bytes\":%llu,"
+        "\"transitions\":[%llu,%llu,%llu,%llu,%llu,%llu],"
+        "\"clones\":[%llu,%llu,%llu],"
+        "\"first_updates\":[%llu,%llu,%llu],"
+        "\"first_update_allocations\":[%llu,%llu,%llu],"
+        "\"life_calls\":[%llu,%llu,%llu,%llu],"
+        "\"outcomes\":[%llu,%llu,%llu]}\n",
+        allocations,requested_bytes,frees,freed_bytes,
+        initialized_pairs,capacity_pairs,moved_bytes,copied_bytes,
+        transitions[0],transitions[1],transitions[2],transitions[3],
+        transitions[4],transitions[5],clones[0],clones[1],clones[2],
+        first_updates[0],first_updates[1],first_updates[2],
+        first_update_allocations[0],first_update_allocations[1],
+        first_update_allocations[2],life_calls[0],life_calls[1],
+        life_calls[2],life_calls[3],success,noop,failed);
+    }
+  } compact036;
+}
 
 namespace Gecode { namespace Int {
 
+  void compact036_alloc(unsigned int capacity, unsigned int initialized) {
+    compact036.allocations++;
+    compact036.requested_bytes += static_cast<unsigned long long>(capacity)*8U;
+    compact036.initialized_pairs += initialized;
+    compact036.capacity_pairs += capacity;
+    for (auto& e : compact036.active)
+      if (e.second.depth>0) e.second.allocated=true;
+  }
+  void compact036_free(unsigned int capacity) {
+    compact036.frees++;
+    compact036.freed_bytes += static_cast<unsigned long long>(capacity)*8U;
+  }
+  void compact036_initialized(unsigned int pairs) {
+    compact036.initialized_pairs += pairs;
+  }
+  void compact036_move(unsigned long long bytes) {
+    compact036.moved_bytes += bytes;
+  }
+  void compact036_copy(unsigned long long bytes) {
+    compact036.copied_bytes += bytes;
+  }
+  void compact036_created(const void* p, unsigned int ranges, bool clone) {
+    auto old=compact036.lives.find(p);
+    if (old!=compact036.lives.end()) {
+      compact036.finish_life(old->second);
+      compact036.lives.erase(old);
+    }
+    Compact036Counters::Life l;
+    if (clone) {
+      l.clone_mode=static_cast<int>(Compact036Counters::mode(ranges));
+      compact036.clones[l.clone_mode]++;
+    }
+    compact036.lives.emplace(p,l);
+  }
+  void compact036_begin(const void* p, unsigned int ranges) {
+    auto& a=compact036.active[p];
+    if (a.depth++==0) {
+      a.old_ranges=ranges;
+      a.allocated=false;
+    }
+  }
+  void compact036_end(const void* p, unsigned int ranges, ModEvent me) {
+    auto a=compact036.active.find(p);
+    assert((a!=compact036.active.end()) && (a->second.depth>0));
+    if (--a->second.depth != 0) return;
+    const unsigned int om=Compact036Counters::mode(a->second.old_ranges);
+    const unsigned int nm=Compact036Counters::mode(ranges);
+    if (om!=nm) {
+      static const unsigned int index[3][3]={{0,0,1},{2,0,3},{4,5,0}};
+      compact036.transitions[index[om][nm]]++;
+    }
+    if (me==ME_INT_FAILED) compact036.failed++;
+    else if (me==ME_INT_NONE) compact036.noop++;
+    else compact036.success++;
+    auto l=compact036.lives.find(p);
+    if (l!=compact036.lives.end()) {
+      l->second.calls++;
+      if ((l->second.clone_mode>=0) && !l->second.first_seen) {
+        const unsigned int m=static_cast<unsigned int>(l->second.clone_mode);
+        compact036.first_updates[m]++;
+        if (a->second.allocated) compact036.first_update_allocations[m]++;
+        l->second.first_seen=true;
+      }
+    }
+    compact036.active.erase(a);
+  }
+
   unsigned int
   IntVarImp::next_capacity(unsigned int current, unsigned int required) {
     if (current == 0)
@@ -111,6 +237,7 @@ namespace Gecode { namespace Int {
     const RangePair* old = storage.external.pair;
     for (unsigned int i=0; i<_range_count; i++)
       np[i] = old[i];
+    compact036_free(oc);
     home.free<RangePair>(storage.external.pair,oc);
     storage.external.pair = np;
     storage.external.capacity = nc;
@@ -256,12 +383,14 @@ namespace Gecode { namespace Int {
     assert(me != ME_INT_NONE);
     if (n == 1) {
       const RangePair r = p[0];
+      compact036_free(capacity);
       home.free<RangePair>(p,capacity);
       if (_range_count > 2)
         release_external(home);
       dom = r;
     } else if (n == 2) {
       const RangePair q[2] = {p[0],p[1]};
+      compact036_free(capacity);
       home.free<RangePair>(p,capacity);
       if (_range_count > 2)
         release_external(home);
@@ -271,6 +400,7 @@ namespace Gecode { namespace Int {
       dom.max = q[1].max;
     } else {
       if (_range_count > 2) {
+        compact036_free(storage.external.capacity);
         home.free<RangePair>(storage.external.pair,
                              storage.external.capacity);
         storage.external.pair = p;
@@ -486,6 +616,8 @@ namespace Gecode { namespace Int {
       _range_count -= first;
       _size -= removed;
       if (first > 0) {
+        compact036_move(static_cast<unsigned long long>(_range_count)*
+                        sizeof(RangePair));
         std::memmove(p,p+first,_range_count*sizeof(RangePair));
         if ((_range_count > 2) &&
             (_range_count <= (storage.external.capacity-1U)/4U))
@@ -565,9 +697,12 @@ namespace Gecode { namespace Int {
       } else {
         const unsigned int following =
           _range_count - static_cast<unsigned int>(idx) - 1;
-        if (following > 0)
+        if (following > 0) {
+          compact036_move(static_cast<unsigned long long>(following)*
+                          sizeof(RangePair));
           std::memmove(p+idx,p+idx+1,
                        following*sizeof(RangePair));
+        }
         const unsigned int nc = _range_count-1;
         if (idx == 0)
           dom.min = p[0].min;
@@ -602,14 +737,27 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         RangePair* np = home.alloc<RangePair>(nc);
-        if (idx > 0)
+        compact036_alloc(nc,0);
+        for (unsigned int i=0; i<nc; i++)
+          np[i] = RangePair(0,-1);
+        if (idx > 0) {
+          compact036_copy(static_cast<unsigned long long>(idx)*
+                          sizeof(RangePair));
           std::memcpy(np,p,static_cast<unsigned int>(idx)*sizeof(RangePair));
+        }
         np[idx] = RangePair(cur.min,m-1);
         np[idx+1] = RangePair(m+1,cur.max);
-        if (following > 0)
+        if (following > 0) {
+          compact036_copy(static_cast<unsigned long long>(following)*
+                          sizeof(RangePair));
           std::memcpy(np+idx+2,p+idx+1,
                       following*sizeof(RangePair));
+        }
+        compact036_initialized(_range_count+1);
+        compact036_copy(static_cast<unsigned long long>(_range_count)*
+                        sizeof(RangePair));
         if (_range_count > 2) {
+          compact036_free(storage.external.capacity);
           home.free<RangePair>(storage.external.pair,
                                storage.external.capacity);
           storage.external.pair = np;
@@ -619,9 +767,12 @@ namespace Gecode { namespace Int {
         }
         p = np;
       } else {
-        if (following > 0)
+        if (following > 0) {
+          compact036_move(static_cast<unsigned long long>(following)*
+                          sizeof(RangePair));
           std::memmove(p+idx+2,p+idx+1,
                        following*sizeof(RangePair));
+        }
         p[idx].max = m-1;
         p[idx+1] = RangePair(m+1,cur.max);
       }
@@ -653,8 +804,12 @@ namespace Gecode { namespace Int {
       RangePair* p = resize_buffer(home,nullptr,0,0,c);
       for (unsigned int i=0; i<_range_count; i++)
         p[i] = x.storage.external.pair[i];
+      compact036_initialized(_range_count);
+      compact036_copy(static_cast<unsigned long long>(_range_count)*
+                      sizeof(RangePair));
       new (&storage.external) ExternalPairs{p,c};
     }
+    compact036_created(this,_range_count,true);
     assert(consistent());
   }
 
diff --git a/gecode/int/var-imp/int.hpp b/gecode/int/var-imp/int.hpp
index d1a7d84..da0c413 100644
--- a/gecode/int/var-imp/int.hpp
+++ b/gecode/int/var-imp/int.hpp
@@ -74,10 +74,17 @@ namespace Gecode { namespace Int {
     Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
     RangePair* np = home.alloc<RangePair>(new_capacity);
+    compact036_alloc(new_capacity,initialized);
+    for (unsigned int i=initialized; i<new_capacity; i++)
+      np[i] = RangePair(0,-1);
+    compact036_copy(static_cast<unsigned long long>(initialized)*
+                    sizeof(RangePair));
     for (unsigned int i=0; i<initialized; i++)
       np[i] = p[i];
-    if (p != nullptr)
+    if (p != nullptr) {
+      compact036_free(capacity);
       home.free<RangePair>(p,capacity);
+    }
     return np;
   }
 
@@ -106,6 +113,7 @@ namespace Gecode { namespace Int {
   forceinline void
   IntVarImp::release_external(Space& home) {
     assert(_range_count > 2);
+    compact036_free(storage.external.capacity);
     home.free<RangePair>(storage.external.pair,storage.external.capacity);
     storage.external.~ExternalPairs();
     construct_inline();
@@ -154,6 +162,7 @@ namespace Gecode { namespace Int {
     : IntVarImpBase(home), dom(min,max), storage(),
       _range_count(1), _size(int_var_width(min,max)) {
     construct_inline();
+    compact036_created(this,_range_count,false);
     assert(consistent());
   }
 
@@ -180,7 +189,10 @@ namespace Gecode { namespace Int {
         p[i].min = d.min(static_cast<int>(i));
         p[i].max = d.max(static_cast<int>(i));
       }
+      if (n > 2)
+        compact036_initialized(n);
     }
+    compact036_created(this,_range_count,false);
     assert(consistent());
   }
 
@@ -299,13 +311,17 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::gq(Space& home, int n) {
-    if (n <= min()) return ME_INT_NONE;
-    if (n > max())  return fail(home);
-    ModEvent me = gq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) |
-                  (me == ME_INT_VAL) |
-                  (me == ME_INT_BND));
-    return me;
+    Compact036Guard guard(this,&_range_count);
+    auto run=[&]() -> ModEvent {
+      if (n <= min()) return ME_INT_NONE;
+      if (n > max())  return fail(home);
+      ModEvent me = gq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) |
+                    (me == ME_INT_VAL) |
+                    (me == ME_INT_BND));
+      return me;
+    };
+    ModEvent me=run(); guard.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::gq(Space& home, long long int n) {
@@ -320,13 +336,17 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::lq(Space& home, int n) {
-    if (n >= max()) return ME_INT_NONE;
-    if (n < min())  return fail(home);
-    ModEvent me = lq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) |
-                  (me == ME_INT_VAL) |
-                  (me == ME_INT_BND));
-    return me;
+    Compact036Guard guard(this,&_range_count);
+    auto run=[&]() -> ModEvent {
+      if (n >= max()) return ME_INT_NONE;
+      if (n < min())  return fail(home);
+      ModEvent me = lq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) |
+                    (me == ME_INT_VAL) |
+                    (me == ME_INT_BND));
+      return me;
+    };
+    ModEvent me=run(); guard.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::lq(Space& home, long long int n) {
@@ -341,13 +361,15 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::eq(Space& home, int n) {
-    if ((n < min()) || (n > max()))
-      return fail(home);
-    if ((_size == 1) && (dom.min == n))
-      return ME_INT_NONE;
-    ModEvent me = eq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
-    return me;
+    Compact036Guard guard(this,&_range_count);
+    auto run=[&]() -> ModEvent {
+      if ((n < min()) || (n > max())) return fail(home);
+      if ((_size == 1) && (dom.min == n)) return ME_INT_NONE;
+      ModEvent me = eq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
+      return me;
+    };
+    ModEvent me=run(); guard.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::eq(Space& home, long long int m) {
@@ -363,9 +385,10 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::nq(Space& home, int n) {
-    if ((n < min()) || (n > max()))
-      return ME_INT_NONE;
-    return nq_full(home,n);
+    Compact036Guard guard(this,&_range_count);
+    ModEvent me=((n < min()) || (n > max())) ?
+      ME_INT_NONE : nq_full(home,n);
+    guard.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::nq(Space& home, long long int d) {
@@ -500,6 +523,10 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(capacity);
+        compact036_alloc(capacity,n);
+        for (unsigned int j=n; j<capacity; j++)
+          result[j] = RangePair(0,-1);
+        compact036_copy(static_cast<unsigned long long>(n)*sizeof(RangePair));
         for (unsigned int j=0; j<n; j++)
           result[j] = old[j];
       };
@@ -515,6 +542,10 @@ namespace Gecode { namespace Int {
           Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
           result = home.alloc<RangePair>(capacity);
+          compact036_alloc(capacity,n);
+          for (unsigned int j=n; j<capacity; j++)
+            result[j] = RangePair(0,-1);
+          compact036_copy(static_cast<unsigned long long>(n)*sizeof(RangePair));
           for (unsigned int j=0; j<n; j++)
             result[j] = local[j];
         } else if (n == capacity) {
@@ -544,8 +575,10 @@ namespace Gecode { namespace Int {
         s += p.width();
       }
       if (n == 0) {
-        if (result != nullptr)
+        if (result != nullptr) {
+          compact036_free(capacity);
           home.free<RangePair>(result,capacity);
+        }
         return fail(home);
       }
       if (!detached && (n == _range_count))
@@ -558,8 +591,10 @@ namespace Gecode { namespace Int {
       const ModEvent me = classify(old_min,old_max,old_size,
                                    out[0].min,out[n-1].max,s);
       if (me == ME_INT_NONE) {
-        if (result != nullptr)
+        if (result != nullptr) {
+          compact036_free(capacity);
           home.free<RangePair>(result,capacity);
+        }
         return me;
       }
       if (result != nullptr)
@@ -700,6 +735,10 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
+        compact036_alloc(result_capacity,n);
+        for (unsigned int j=n; j<result_capacity; j++)
+          result[j] = RangePair(0,-1);
+        compact036_copy(static_cast<unsigned long long>(n)*sizeof(RangePair));
         for (unsigned int j=0; j<n; j++) result[j] = work[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
@@ -790,8 +829,10 @@ namespace Gecode { namespace Int {
     if (n == 1) {
       const RangePair p = have_single ? single
         : (detached ? result[0] : work[0]);
-      if (detached)
+      if (detached) {
+        compact036_free(result_capacity);
         home.free<RangePair>(result,result_capacity);
+      }
       return set_interval(home,p.min,p.max);
     }
     if (detached)
@@ -854,6 +895,10 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
+        compact036_alloc(result_capacity,n);
+        for (unsigned int j=n; j<result_capacity; j++)
+          result[j] = RangePair(0,-1);
+        compact036_copy(static_cast<unsigned long long>(n)*sizeof(RangePair));
         for (unsigned int j=0; j<n; j++) result[j] = work[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
@@ -934,6 +979,8 @@ namespace Gecode { namespace Int {
           frontier_n = 0;
           const unsigned int untouched = old_count-read;
           if (untouched > 0) {
+            compact036_copy(static_cast<unsigned long long>(untouched)*
+                            sizeof(RangePair));
             std::memcpy(result+n,work+read,
                         untouched*sizeof(RangePair));
             n += untouched;
@@ -947,14 +994,19 @@ namespace Gecode { namespace Int {
             for (unsigned int j=0; j<frontier_n; j++)
               result[n++] = frontier[j];
             if (untouched > 0) {
+              compact036_copy(static_cast<unsigned long long>(untouched)*
+                              sizeof(RangePair));
               std::memcpy(result+n,work+read,
                           untouched*sizeof(RangePair));
               n += untouched;
             }
           } else {
-            if ((untouched > 0) && (n+frontier_n != read))
+            if ((untouched > 0) && (n+frontier_n != read)) {
+              compact036_move(static_cast<unsigned long long>(untouched)*
+                              sizeof(RangePair));
               std::memmove(work+n+frontier_n,work+read,
                            untouched*sizeof(RangePair));
+            }
             for (unsigned int j=0; j<frontier_n; j++)
               work[n+j] = frontier[j];
             n += frontier_n+untouched;
@@ -992,18 +1044,24 @@ namespace Gecode { namespace Int {
   template<class I>
   forceinline ModEvent
   IntVarImp::narrow_r(Space& home, I& i, bool depends) {
-    return narrow_ranges(home,i,depends);
+    Compact036Guard guard(this,&_range_count);
+    ModEvent me=narrow_ranges(home,i,depends);
+    guard.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::inter_r(Space& home, I& i, bool depends) {
-    return inter_ranges(home,i,depends);
+    Compact036Guard guard(this,&_range_count);
+    ModEvent me=inter_ranges(home,i,depends);
+    guard.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::minus_r(Space& home, I& i, bool depends) {
+    Compact036Guard guard(this,&_range_count);
+    auto run=[&]() -> ModEvent {
     if (depends)
       return minus_ranges(home,i,true);
     if (!i())
@@ -1047,25 +1105,33 @@ namespace Gecode { namespace Int {
       }
     } prefixed(first_min,first_max,i);
     return minus_ranges(home,prefixed,false);
+    };
+    ModEvent me=run(); guard.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::narrow_v(Space& home, I& i, bool depends) {
+    Compact036Guard guard(this,&_range_count);
     Iter::Values::ToRanges<I> r(i);
-    return inter_ranges(home,r,depends);
+    ModEvent me=inter_ranges(home,r,depends);
+    guard.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::inter_v(Space& home, I& i, bool depends) {
+    Compact036Guard guard(this,&_range_count);
     Iter::Values::ToRanges<I> r(i);
-    return inter_ranges(home,r,depends);
+    ModEvent me=inter_ranges(home,r,depends);
+    guard.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::minus_v(Space& home, I& i, bool depends) {
+    Compact036Guard guard(this,&_range_count);
+    auto run=[&]() -> ModEvent {
     if (depends) {
       Iter::Values::ToRanges<I> r(i);
       return minus_ranges(home,r,true);
@@ -1105,6 +1171,8 @@ namespace Gecode { namespace Int {
       }
     } prefixed(v,i);
     return minus_values(home,prefixed);
+    };
+    ModEvent me=run(); guard.finish(me); return me;
   }
 
   /*
diff --git a/gecode/int/var-imp.hpp b/gecode/int/var-imp.hpp
index 92622c5..439f1c1 100644
--- a/gecode/int/var-imp.hpp
+++ b/gecode/int/var-imp.hpp
@@ -39,6 +39,38 @@
 
 namespace Gecode { namespace Int {
 
+  // Disposable compact-036 diagnostics; never part of production.
+  GECODE_INT_EXPORT void compact036_alloc(unsigned int capacity,
+                                           unsigned int initialized);
+  GECODE_INT_EXPORT void compact036_free(unsigned int capacity);
+  GECODE_INT_EXPORT void compact036_initialized(unsigned int pairs);
+  GECODE_INT_EXPORT void compact036_move(unsigned long long bytes);
+  GECODE_INT_EXPORT void compact036_copy(unsigned long long bytes);
+  GECODE_INT_EXPORT void compact036_created(const void* identity,
+                                             unsigned int ranges,
+                                             bool clone);
+  GECODE_INT_EXPORT void compact036_begin(const void* identity,
+                                           unsigned int ranges);
+  GECODE_INT_EXPORT void compact036_end(const void* identity,
+                                         unsigned int ranges,
+                                         ModEvent result);
+  class Compact036Guard {
+  private:
+    const void* identity;
+    const unsigned int* ranges;
+    bool finished;
+  public:
+    Compact036Guard(const void* i, const unsigned int* r)
+      : identity(i), ranges(r), finished(false) {
+      compact036_begin(identity,*ranges);
+    }
+    void finish(ModEvent me) {
+      compact036_end(identity,*ranges,me);
+      finished=true;
+    }
+    ~Compact036Guard(void) { assert(finished); }
+  };
+
   class IntVarImp;
   class BoolVarImp;
 
diff --git a/gecode/kernel/memory/manager.hpp b/gecode/kernel/memory/manager.hpp
index 8b13813..73d4421 100644
--- a/gecode/kernel/memory/manager.hpp
+++ b/gecode/kernel/memory/manager.hpp
@@ -39,9 +39,24 @@
  */
 
 #include <memory>
+#include <cstdio>
 
 namespace Gecode { namespace Kernel {
 
+  // Disposable compact-036 Space high-water accounting.
+  inline unsigned long long compact036_mm_spaces=0;
+  inline unsigned long long compact036_mm_space_requested_sum=0;
+  inline unsigned long long compact036_mm_space_requested_max=0;
+  struct Compact036MMReport {
+    ~Compact036MMReport(void) {
+      std::fprintf(stderr,
+        "COMPACT036_MM {\"spaces\":%llu,\"space_requested_sum\":%llu,"
+        "\"space_requested_max\":%llu}\n",compact036_mm_spaces,
+        compact036_mm_space_requested_sum,compact036_mm_space_requested_max);
+    }
+  };
+  inline Compact036MMReport compact036_mm_report;
+
   /// Memory chunk with size information
   class MemoryChunk {
   public:
@@ -363,6 +378,10 @@ namespace Gecode { namespace Kernel {
 
   forceinline void
   MemoryManager::release(SharedMemory& sm) {
+    compact036_mm_spaces++;
+    compact036_mm_space_requested_sum+=requested;
+    compact036_mm_space_requested_max=
+      std::max<unsigned long long>(compact036_mm_space_requested_max,requested);
     // Release all allocated heap chunks
     HeapChunk* hc = cur_hc;
     do {
```

### Candidate-specific fault patch, applied after candidate patch

```diff
diff --git i/test/fault.cpp w/test/fault.cpp
index 92a78485e4..349dc7c01c 100644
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
@@ -472,13 +471,61 @@ namespace Test { namespace Fault {
 
   bool int_var_pair_buffer_failures_are_recoverable(void) {
     FaultScope scope;
-    IntVarPairSpace source;
-    if ((source.status() == SS_FAILED) || !source.x.in(1))
+    const int two_ranges[][2] = {{0,0},{2,4}};
+    const int three_ranges[][2] = {{0,0},{2,4},{6,6}};
+
+    // A two-range constructor and clone must leave the pair-buffer failpoint
+    // armed.  The immediately following external constructor must consume it.
+    bool still_armed = false;
+    Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
+    try {
+      IntVarPairSpace two(IntSet(two_ranges,2));
+      IntVarPairSpace* c=static_cast<IntVarPairSpace*>(two.clone());
+      delete c;
+      IntVarPairSpace must_fail(IntSet(three_ranges,3));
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
+    // A 2-to-3 split allocates before changing the inline source.
+    IntVarPairSpace source(IntSet(two_ranges,2));
+    Int::IntView source_view(source.x);
+    Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
+    try {
+      (void) source_view.nq(source,3);
+      Support::FailPoint::reset();
+      return false;
+    } catch (const MemoryExhausted&) {
+      Support::FailPoint::reset();
+    } catch (...) {
+      Support::FailPoint::reset();
+      return false;
+    }
+    if ((source.status()==SS_FAILED) || !source.x.in(3) ||
+        (source.x.size()!=4) || (source.x.min()!=0) ||
+        (source.x.max()!=4))
+      return false;
+    if (source_view.nq(source,3)!=Int::ME_INT_DOM)
+      return false;
+    const int expected[][2]={{0,0},{2,2},{4,4}};
+    int k=0;
+    for (IntVarRanges i(source.x);i();++i,++k)
+      if ((k>=3)||(i.min()!=expected[k][0])||(i.max()!=expected[k][1]))
+        return false;
+    if (k!=3)
       return false;
 
+    // An external clone also allocates before forwarding or mutating source.
     Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
     try {
-      Space* failed = source.clone();
+      Space* failed=source.clone();
       delete failed;
       Support::FailPoint::reset();
       return false;
@@ -488,31 +535,17 @@ namespace Test { namespace Fault {
       Support::FailPoint::reset();
       return false;
     }
-    if (!source.x.in(1))
+    if (!source.x.in(2) || !source.x.in(4) || (source.x.size()!=3))
       return false;
 
-    IntVarPairSpace* clone =
-      static_cast<IntVarPairSpace*>(source.clone());
-    Support::FailPoint::fail_after(Phase::IntVarPairBuffer,0);
-    try {
-      rel(*clone,clone->x,IRT_NQ,1);
-      Support::FailPoint::reset();
-      delete clone;
-      return false;
-    } catch (const MemoryExhausted&) {
-      Support::FailPoint::reset();
-    } catch (...) {
-      Support::FailPoint::reset();
-      delete clone;
-      return false;
-    }
-    if (!clone->x.in(1)) {
+    IntVarPairSpace* clone=static_cast<IntVarPairSpace*>(source.clone());
+    Int::IntView clone_view(clone->x);
+    if (clone_view.nq(*clone,2)==Int::ME_INT_FAILED) {
       delete clone;
       return false;
     }
-    rel(*clone,clone->x,IRT_NQ,1);
     const bool ok = (clone->status() != SS_FAILED) &&
-      !clone->x.in(1) && source.x.in(1);
+      !clone->x.in(2) && source.x.in(2) && source.x.in(4);
     delete clone;
     return ok;
   }
```

### Current-control compact-033 instrumentation patch, applied to clean HEAD

```diff
diff --git i/gecode/int/var-imp.hpp w/gecode/int/var-imp.hpp
index 57fc97afcd..c5a8bbbc6e 100644
--- i/gecode/int/var-imp.hpp
+++ w/gecode/int/var-imp.hpp
@@ -39,6 +39,38 @@
 
 namespace Gecode { namespace Int {
 
+  // Disposable compact-028 instrumentation; never part of production.
+  GECODE_INT_EXPORT void compact028_call(unsigned int family, bool depends,
+                                         unsigned int ranges);
+  GECODE_INT_EXPORT void compact028_move(unsigned long long bytes);
+  GECODE_INT_EXPORT void compact028_copy(unsigned long long bytes);
+  GECODE_INT_EXPORT void compact028_alloc(unsigned int reason,
+                                          unsigned long long bytes);
+  GECODE_INT_EXPORT void compact028_clone(const void* identity);
+  GECODE_INT_EXPORT void compact033_created(const void*,unsigned int,unsigned int,int,int);
+  GECODE_INT_EXPORT void compact033_clone(const void*,unsigned int,unsigned int,int,int);
+  GECODE_INT_EXPORT void compact033_allocated(const void*,unsigned int,unsigned int,const void*,const void*);
+  GECODE_INT_EXPORT void compact033_begin(const void*);
+  class Compact028Guard {
+  private:
+    unsigned int family, old_count, old_size, old_capacity;
+    int old_min, old_max;
+    const unsigned int *count, *size, *capacity;
+    const int *min, *max;
+    const void* identity;
+    bool reported;
+    ModEvent result;
+  public:
+    Compact028Guard(unsigned int f,const void* i,Space& h,const unsigned int* c,
+                    const unsigned int* s,const unsigned int* cp,
+                    const int* mn,const int* mx)
+      : family(f),old_count(*c),old_size(*s),old_capacity(*cp),old_min(*mn),old_max(*mx),
+        count(c),size(s),capacity(cp),min(mn),max(mx),identity(i),
+        reported(false),result(ME_INT_NONE) { compact033_begin(i); }
+    void finish(ModEvent me) { reported=true; result=me; }
+    GECODE_INT_EXPORT ~Compact028Guard(void);
+  };
+
   class IntVarImp;
   class BoolVarImp;
 
diff --git i/gecode/int/var-imp/int.cpp w/gecode/int/var-imp/int.cpp
index fc0d81a992..5370ac329c 100644
--- i/gecode/int/var-imp/int.cpp
+++ w/gecode/int/var-imp/int.cpp
@@ -36,8 +36,95 @@
  */
 
 #include <gecode/int.hh>
+#include <cstdio>
+#include <unordered_set>
+#include <unordered_map>
+#include <vector>
+
+namespace {
+  struct Compact028Counters {
+    unsigned long long calls[10][2][3]{};
+    unsigned long long moved=0, copied=0, allocations[5]{}, allocation_bytes[5]{};
+    unsigned long long outcomes[10][5]{}, discarded[10]{}, surviving[10]{}, first_clone_growth[10]{};
+    std::unordered_set<const void*> exact_clones;
+    struct Life { unsigned int calls=0, changes=0; bool clone=false; };
+    std::unordered_map<const void*,Life> lives;
+    unsigned long long success=0, failed=0, noop=0;
+    unsigned long long status[10][3]{};
+    unsigned long long old_shapes[3]{}, new_shapes[3]{}, span64[2]{}, positions[3]{};
+    unsigned long long two_to_three=0, two_to_three_alloc=0, clone_growth=0, clone_growth_alloc=0;
+    unsigned long long requested_bytes=0, freed_bytes=0, address_reuse_bytes=0;
+    unsigned long long life_calls[4]{}, life_changes[4]{}, destroyed_or_reused=0;
+    struct Active { const void* identity; bool allocated; };
+    std::vector<Active> active;
+    ~Compact028Counters(void) {
+      std::fprintf(stderr,"COMPACT028 {\"calls\":[");
+      bool first=true;
+      for (unsigned int f=0; f<10; f++) for (unsigned int d=0; d<2; d++)
+        for (unsigned int s=0; s<3; s++) if (calls[f][d][s]) {
+          std::fprintf(stderr,"%s{\"family\":%u,\"depends\":%u,\"shape\":%u,\"count\":%llu}",first?"":",",f,d,s,calls[f][d][s]); first=false;
+        }
+      std::fprintf(stderr,"],\"moved_bytes\":%llu,\"copied_bytes\":%llu,\"allocations\":[",moved,copied);
+      for (unsigned int r=0;r<5;r++) std::fprintf(stderr,"%s{\"reason\":%u,\"count\":%llu,\"bytes\":%llu}",r?",":"",r,allocations[r],allocation_bytes[r]);
+      std::fprintf(stderr,"],\"outcomes\":["); first=true;
+      for(unsigned int f=0;f<10;f++) for(unsigned int o=0;o<5;o++) if(outcomes[f][o]) { std::fprintf(stderr,"%s{\"family\":%u,\"outcome\":%u,\"count\":%llu}",first?"":",",f,o,outcomes[f][o]); first=false; }
+      std::fprintf(stderr,"],\"discarded_ranges\":["); for(unsigned int f=0;f<10;f++) std::fprintf(stderr,"%s%llu",f?",":"",discarded[f]);
+      std::fprintf(stderr,"],\"surviving_ranges\":["); for(unsigned int f=0;f<10;f++) std::fprintf(stderr,"%s%llu",f?",":"",surviving[f]);
+      for (auto& e:lives) { unsigned int b=e.second.calls==0?0:e.second.calls==1?1:e.second.calls<=3?2:3; life_calls[b]++; unsigned int c=e.second.changes==0?0:e.second.changes==1?1:e.second.changes<=3?2:3; life_changes[c]++; }
+      std::fprintf(stderr,"],\"first_clone_growth\":["); for(unsigned int f=0;f<10;f++) std::fprintf(stderr,"%s%llu",f?",":"",first_clone_growth[f]);
+      std::fprintf(stderr,"],\"c033\":{\"success\":%llu,\"failed\":%llu,\"noop\":%llu,\"status\":[",success,failed,noop);
+      for(unsigned int f=0;f<10;f++) std::fprintf(stderr,"%s[%llu,%llu,%llu]",f?",":"",status[f][0],status[f][1],status[f][2]);
+      std::fprintf(stderr,"],\"old_shapes\":[%llu,%llu,%llu],\"new_shapes\":[%llu,%llu,%llu],\"span64\":[%llu,%llu],\"positions\":[%llu,%llu,%llu],\"two_to_three\":%llu,\"two_to_three_alloc\":%llu,\"clone_growth\":%llu,\"clone_growth_alloc\":%llu,\"requested_bytes\":%llu,\"freed_bytes\":%llu,\"address_reuse_bytes\":%llu,\"life_calls\":[%llu,%llu,%llu,%llu],\"life_changes\":[%llu,%llu,%llu,%llu],\"destroyed_or_reused\":%llu}}\n",old_shapes[0],old_shapes[1],old_shapes[2],new_shapes[0],new_shapes[1],new_shapes[2],span64[0],span64[1],positions[0],positions[1],positions[2],two_to_three,two_to_three_alloc,clone_growth,clone_growth_alloc,requested_bytes,freed_bytes,address_reuse_bytes,life_calls[0],life_calls[1],life_calls[2],life_calls[3],life_changes[0],life_changes[1],life_changes[2],life_changes[3],destroyed_or_reused);
+    }
+  } compact028;
+}
 
 namespace Gecode { namespace Int {
+  void compact028_call(unsigned int f,bool d,unsigned int r) { compact028.calls[f][d][r==1?0:r==2?1:2]++; }
+  void compact028_move(unsigned long long b) { compact028.moved += b; }
+  void compact028_copy(unsigned long long b) { compact028.copied += b; }
+  void compact028_alloc(unsigned int r,unsigned long long b) { compact028.allocations[r]++; compact028.allocation_bytes[r]+=b; }
+  void compact028_clone(const void* p) { compact028.exact_clones.insert(p); }
+  void compact033_created(const void* p,unsigned int,unsigned int,int,int) {
+    auto old=compact028.lives.find(p);
+    if (old!=compact028.lives.end()) {
+      unsigned int b=old->second.calls==0?0:old->second.calls==1?1:old->second.calls<=3?2:3; compact028.life_calls[b]++;
+      unsigned int c=old->second.changes==0?0:old->second.changes==1?1:old->second.changes<=3?2:3; compact028.life_changes[c]++;
+      compact028.lives.erase(old); compact028.destroyed_or_reused++;
+    }
+    compact028.exact_clones.erase(p); compact028.lives.emplace(p,Compact028Counters::Life{});
+    compact028.active.clear();
+  }
+  void compact033_clone(const void* p,unsigned int r,unsigned int c,int mn,int mx) {
+    compact033_created(p,r,c,mn,mx); compact028.lives[p].clone=true; compact028.exact_clones.insert(p);
+  }
+  void compact033_allocated(const void* p,unsigned int oc,unsigned int nc,const void* op,const void* np) {
+    compact028.requested_bytes += static_cast<unsigned long long>(nc)*8U;
+    if (op) compact028.freed_bytes += static_cast<unsigned long long>(oc)*8U;
+    if (op && op==np) compact028.address_reuse_bytes += static_cast<unsigned long long>(nc)*8U;
+    for (auto& a:compact028.active) a.allocated=true;
+  }
+  void compact033_begin(const void* p) { compact028.active.push_back({p,false}); }
+  Compact028Guard::~Compact028Guard(void) {
+    const unsigned int nc=*count, ns=*size;
+    assert(reported);
+    const bool is_failed=result==ME_INT_FAILED;
+    const bool is_noop=result==ME_INT_NONE;
+    const unsigned int outcome=is_noop?0:(nc==1&&old_count>1)?2:(nc>old_count)?3:(nc<old_count)?4:1;
+    if(is_failed){compact028.failed++;compact028.status[family][2]++;}else if(is_noop){compact028.noop++;compact028.status[family][1]++;}else{compact028.success++;compact028.status[family][0]++;}
+    compact028.old_shapes[old_count==1?0:old_count==2?1:2]++; compact028.new_shapes[nc==1?0:nc==2?1:2]++;
+    compact028.span64[(static_cast<long long>(old_max)-old_min)<=63?0:1]++;
+    if(family==3 && !is_failed && !is_noop) { if (*min!=old_min) compact028.positions[0]++; else if (*max!=old_max) compact028.positions[2]++; else compact028.positions[1]++; }
+    const bool allocated=!compact028.active.empty() && compact028.active.back().allocated;
+    if (!compact028.active.empty()) compact028.active.pop_back();
+    if(old_count==2 && nc==3){compact028.two_to_three++;if(allocated)compact028.two_to_three_alloc++;}
+    if((nc>old_count) && compact028.exact_clones.erase(identity)){compact028.clone_growth++;if(allocated)compact028.clone_growth_alloc++;}
+    auto it=compact028.lives.find(identity);if(it!=compact028.lives.end()){it->second.calls++;if(!is_failed&&!is_noop)it->second.changes++;}
+    compact028.outcomes[family][outcome]++;
+    if(old_count>nc) compact028.discarded[family]+=old_count-nc;
+    compact028.surviving[family]+=nc;
+    if((nc>old_count) && compact028.exact_clones.erase(count)) compact028.first_clone_growth[family]++;
+  }
 
   unsigned int
   IntVarImp::next_capacity(unsigned int current, unsigned int required) {
@@ -52,6 +139,7 @@ namespace Gecode { namespace Int {
     if (n <= _capacity)
       return;
     const unsigned int nc = next_capacity(_capacity,n);
+    compact028_alloc(0,static_cast<unsigned long long>(nc)*sizeof(RangePair));
     if (_pairs == nullptr) {
       RangePair* np = resize_buffer(home,nullptr,0,0,nc);
       np[0] = dom;
@@ -69,6 +157,7 @@ namespace Gecode { namespace Int {
     if (n <= _capacity)
       return;
     const unsigned int nc = next_capacity(_capacity,n);
+    compact028_alloc(1,static_cast<unsigned long long>(nc)*sizeof(RangePair));
     _pairs = resize_buffer(home,_pairs,_capacity,initialized,nc);
     _capacity = nc;
   }
@@ -81,6 +170,7 @@ namespace Gecode { namespace Int {
       return;
     const unsigned int nc =
       std::max(2U,_range_count + ((_range_count+1U) >> 1));
+    compact028_alloc(2,static_cast<unsigned long long>(nc)*sizeof(RangePair));
     RangePair* np;
     try {
       np = resize_buffer(home,nullptr,0,0,nc);
@@ -421,6 +511,7 @@ namespace Gecode { namespace Int {
       _range_count -= first;
       _size -= removed;
       if (first > 0) {
+        compact028_move(static_cast<unsigned long long>(_range_count)*sizeof(RangePair));
         std::memmove(_pairs,_pairs+first,_range_count*sizeof(RangePair));
         if (_range_count <= (_capacity-1U)/4U)
           contract_capacity(home,old_count);
@@ -466,6 +557,7 @@ namespace Gecode { namespace Int {
         me = assigned() ? ME_INT_VAL : ME_INT_BND;
       } else {
         // A bounds split always creates exactly two ranges.
+        compact028_alloc(3,2*sizeof(RangePair));
         _pairs = resize_buffer(home,nullptr,0,0,2);
         _capacity = 2;
         _pairs[0] = RangePair(dom.min,m-1);
@@ -501,9 +593,11 @@ namespace Gecode { namespace Int {
       } else {
         const unsigned int following =
           _range_count - static_cast<unsigned int>(idx) - 1;
-        if (following > 0)
+        if (following > 0) {
+          compact028_move(static_cast<unsigned long long>(following)*sizeof(RangePair));
           std::memmove(_pairs+idx,_pairs+idx+1,
                        following*sizeof(RangePair));
+        }
         _range_count--;
         if (idx == 0)
           dom.min = _pairs[0].min;
@@ -529,6 +623,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         RangePair* np = home.alloc<RangePair>(nc);
+        compact033_allocated(nullptr,_capacity,nc,_pairs,np);
         if (idx > 0)
           std::memcpy(np,_pairs,static_cast<unsigned int>(idx)*sizeof(RangePair));
         np[idx] = RangePair(cur.min,m-1);
@@ -540,9 +635,11 @@ namespace Gecode { namespace Int {
         _pairs = np;
         _capacity = nc;
       } else {
-        if (following > 0)
+        if (following > 0) {
+          compact028_move(static_cast<unsigned long long>(following)*sizeof(RangePair));
           std::memmove(_pairs+idx+2,_pairs+idx+1,
                        following*sizeof(RangePair));
+        }
         _pairs[idx].max = m-1;
         _pairs[idx+1] = RangePair(m+1,cur.max);
       }
@@ -565,10 +662,14 @@ namespace Gecode { namespace Int {
       _range_count(x._range_count), _capacity(0), _size(x._size) {
     if (x._pairs != nullptr) {
       _capacity = _range_count;
+      compact028_alloc(4,static_cast<unsigned long long>(_capacity)*sizeof(RangePair));
+      compact028_copy(static_cast<unsigned long long>(_capacity)*sizeof(RangePair));
       _pairs = resize_buffer(home,nullptr,0,0,_capacity);
       for (unsigned int i=0; i<_range_count; i++)
         _pairs[i] = x._pairs[i];
+      compact028_clone(&_range_count);
     }
+    compact033_clone(this,_range_count,_capacity,dom.min,dom.max);
     assert(consistent());
   }
 
diff --git i/gecode/int/var-imp/int.hpp w/gecode/int/var-imp/int.hpp
index 2c04f42371..1a1003ed86 100644
--- i/gecode/int/var-imp/int.hpp
+++ w/gecode/int/var-imp/int.hpp
@@ -74,6 +74,8 @@ namespace Gecode { namespace Int {
     Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
     RangePair* np = home.alloc<RangePair>(new_capacity);
+    compact033_allocated(nullptr,capacity,new_capacity,p,np);
+    compact028_copy(static_cast<unsigned long long>(initialized)*sizeof(RangePair));
     for (unsigned int i=0; i<initialized; i++)
       np[i] = p[i];
     if (p != nullptr)
@@ -117,6 +119,7 @@ namespace Gecode { namespace Int {
   IntVarImp::IntVarImp(Space& home, int min, int max)
     : IntVarImpBase(home), dom(min,max), _pairs(nullptr),
       _range_count(1), _capacity(0), _size(int_var_width(min,max)) {
+    compact033_created(this,_range_count,_capacity,dom.min,dom.max);
     assert(consistent());
   }
 
@@ -133,6 +136,7 @@ namespace Gecode { namespace Int {
         _pairs[i].max = d.max(static_cast<int>(i));
       }
     }
+    compact033_created(this,_range_count,_capacity,dom.min,dom.max);
     assert(consistent());
   }
 
@@ -249,13 +253,16 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::gq(Space& home, int n) {
-    if (n <= min()) return ME_INT_NONE;
-    if (n > max())  return fail(home);
-    ModEvent me = gq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) |
-                  (me == ME_INT_VAL) |
-                  (me == ME_INT_BND));
-    return me;
+    Compact028Guard trace(0,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(0,false,_range_count);
+    auto run=[&]()->ModEvent {
+      if (n <= min()) return ME_INT_NONE;
+      if (n > max()) return fail(home);
+      ModEvent me=gq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
+      return me;
+    };
+    ModEvent me=run(); trace.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::gq(Space& home, long long int n) {
@@ -270,13 +277,16 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::lq(Space& home, int n) {
-    if (n >= max()) return ME_INT_NONE;
-    if (n < min())  return fail(home);
-    ModEvent me = lq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) |
-                  (me == ME_INT_VAL) |
-                  (me == ME_INT_BND));
-    return me;
+    Compact028Guard trace(1,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(1,false,_range_count);
+    auto run=[&]()->ModEvent {
+      if (n >= max()) return ME_INT_NONE;
+      if (n < min()) return fail(home);
+      ModEvent me=lq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
+      return me;
+    };
+    ModEvent me=run(); trace.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::lq(Space& home, long long int n) {
@@ -291,13 +301,16 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::eq(Space& home, int n) {
-    if ((n < min()) || (n > max()))
-      return fail(home);
-    if ((_size == 1) && (dom.min == n))
-      return ME_INT_NONE;
-    ModEvent me = eq_full(home,n);
-    GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
-    return me;
+    Compact028Guard trace(2,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(2,false,_range_count);
+    auto run=[&]()->ModEvent {
+      if ((n < min()) || (n > max())) return fail(home);
+      if ((_size == 1) && (dom.min == n)) return ME_INT_NONE;
+      ModEvent me=eq_full(home,n);
+      GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
+      return me;
+    };
+    ModEvent me=run(); trace.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::eq(Space& home, long long int m) {
@@ -313,9 +326,10 @@ namespace Gecode { namespace Int {
 
   forceinline ModEvent
   IntVarImp::nq(Space& home, int n) {
-    if ((n < min()) || (n > max()))
-      return ME_INT_NONE;
-    return nq_full(home,n);
+    Compact028Guard trace(3,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(3,false,_range_count);
+    ModEvent me=((n < min()) || (n > max())) ? ME_INT_NONE : nq_full(home,n);
+    trace.finish(me); return me;
   }
   forceinline ModEvent
   IntVarImp::nq(Space& home, long long int d) {
@@ -450,6 +464,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(capacity);
+        compact033_allocated(nullptr,0,capacity,nullptr,result);
         for (unsigned int j=0; j<n; j++)
           result[j] = old[j];
       };
@@ -465,6 +480,7 @@ namespace Gecode { namespace Int {
           Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
           result = home.alloc<RangePair>(capacity);
+          compact033_allocated(nullptr,0,capacity,nullptr,result);
           for (unsigned int j=0; j<n; j++)
             result[j] = local[j];
         } else if (n == capacity) {
@@ -653,6 +669,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
+        compact033_allocated(nullptr,0,result_capacity,nullptr,result);
         for (unsigned int j=0; j<n; j++) result[j] = _pairs[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
@@ -799,6 +816,7 @@ namespace Gecode { namespace Int {
         Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
 #endif
         result = home.alloc<RangePair>(result_capacity);
+        compact033_allocated(nullptr,0,result_capacity,nullptr,result);
         for (unsigned int j=0; j<n; j++) result[j] = _pairs[j];
       } else if (required > result_capacity) {
         const unsigned int nc = next_capacity(result_capacity,required);
@@ -879,6 +897,7 @@ namespace Gecode { namespace Int {
           frontier_n = 0;
           const unsigned int untouched = old_count-read;
           if (untouched > 0) {
+            compact028_copy(static_cast<unsigned long long>(untouched)*sizeof(RangePair));
             std::memcpy(result+n,_pairs+read,
                         untouched*sizeof(RangePair));
             n += untouched;
@@ -888,9 +907,11 @@ namespace Gecode { namespace Int {
           const unsigned int untouched = old_count-read;
           ensure_output_capacity(home,std::max(old_count,n),
                                  n+frontier_n+untouched);
-          if ((untouched > 0) && (n+frontier_n != read))
+          if ((untouched > 0) && (n+frontier_n != read)) {
+            compact028_move(static_cast<unsigned long long>(untouched)*sizeof(RangePair));
             std::memmove(_pairs+n+frontier_n,_pairs+read,
                          untouched*sizeof(RangePair));
+          }
           for (unsigned int j=0; j<frontier_n; j++)
             _pairs[n+j] = frontier[j];
           n += frontier_n+untouched;
@@ -920,18 +941,25 @@ namespace Gecode { namespace Int {
   template<class I>
   forceinline ModEvent
   IntVarImp::narrow_r(Space& home, I& i, bool depends) {
-    return narrow_ranges(home,i,depends);
+    Compact028Guard trace(4,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(4,depends,_range_count);
+    ModEvent me=narrow_ranges(home,i,depends); trace.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::inter_r(Space& home, I& i, bool depends) {
-    return inter_ranges(home,i,depends);
+    Compact028Guard trace(5,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(5,depends,_range_count);
+    ModEvent me=inter_ranges(home,i,depends); trace.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::minus_r(Space& home, I& i, bool depends) {
+    Compact028Guard trace(6,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(6,depends,_range_count);
+    auto run = [&]() -> ModEvent {
     if (depends)
       return minus_ranges(home,i,true);
     if (!i())
@@ -975,25 +1003,34 @@ namespace Gecode { namespace Int {
       }
     } prefixed(first_min,first_max,i);
     return minus_ranges(home,prefixed,false);
+    };
+    ModEvent me=run(); trace.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::narrow_v(Space& home, I& i, bool depends) {
+    Compact028Guard trace(7,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(7,depends,_range_count);
     Iter::Values::ToRanges<I> r(i);
-    return inter_ranges(home,r,depends);
+    ModEvent me=inter_ranges(home,r,depends); trace.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::inter_v(Space& home, I& i, bool depends) {
+    Compact028Guard trace(8,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(8,depends,_range_count);
     Iter::Values::ToRanges<I> r(i);
-    return inter_ranges(home,r,depends);
+    ModEvent me=inter_ranges(home,r,depends); trace.finish(me); return me;
   }
 
   template<class I>
   forceinline ModEvent
   IntVarImp::minus_v(Space& home, I& i, bool depends) {
+    Compact028Guard trace(9,this,home,&_range_count,&_size,&_capacity,&dom.min,&dom.max);
+    compact028_call(9,depends,_range_count);
+    auto run = [&]() -> ModEvent {
     if (depends) {
       Iter::Values::ToRanges<I> r(i);
       return minus_ranges(home,r,true);
@@ -1033,6 +1070,8 @@ namespace Gecode { namespace Int {
       }
     } prefixed(v,i);
     return minus_values(home,prefixed);
+    };
+    ModEvent me=run(); trace.finish(me); return me;
   }
 
   /*
diff --git i/gecode/kernel/memory/manager.hpp w/gecode/kernel/memory/manager.hpp
index 8b138130b0..1ee61e341c 100644
--- i/gecode/kernel/memory/manager.hpp
+++ w/gecode/kernel/memory/manager.hpp
@@ -39,9 +39,19 @@
  */
 
 #include <memory>
+#include <cstdio>
 
 namespace Gecode { namespace Kernel {
 
+  inline unsigned long long compact033_mm_bump_bytes=0, compact033_mm_bump_calls=0;
+  inline unsigned long long compact033_mm_fl_calls=0, compact033_mm_fl_refills=0;
+  inline unsigned long long compact033_mm_slack_refill_bytes=0, compact033_mm_bump_refill_bytes=0;
+  inline unsigned long long compact033_mm_spaces=0, compact033_mm_space_requested_sum=0, compact033_mm_space_requested_max=0;
+  struct Compact033MMReport { ~Compact033MMReport(void) {
+    std::fprintf(stderr,"COMPACT033_MM {\"bump_calls\":%llu,\"bump_bytes\":%llu,\"fl_calls\":%llu,\"fl_refills\":%llu,\"slack_refill_bytes\":%llu,\"bump_refill_bytes\":%llu,\"spaces\":%llu,\"space_requested_sum\":%llu,\"space_requested_max\":%llu}\n",compact033_mm_bump_calls,compact033_mm_bump_bytes,compact033_mm_fl_calls,compact033_mm_fl_refills,compact033_mm_slack_refill_bytes,compact033_mm_bump_refill_bytes,compact033_mm_spaces,compact033_mm_space_requested_sum,compact033_mm_space_requested_max);
+  }};
+  inline Compact033MMReport compact033_mm_report;
+
   /// Memory chunk with size information
   class MemoryChunk {
   public:
@@ -288,6 +298,7 @@ namespace Gecode { namespace Kernel {
     assert(sz > 0);
     // Perform alignment
     MemoryConfig::align(sz);
+    compact033_mm_bump_calls++; compact033_mm_bump_bytes+=sz;
     // Check whether sufficient memory left
     if (sz > lsz)
       alloc_refill(sm,sz);
@@ -363,6 +374,8 @@ namespace Gecode { namespace Kernel {
 
   forceinline void
   MemoryManager::release(SharedMemory& sm) {
+    compact033_mm_spaces++; compact033_mm_space_requested_sum+=requested;
+    compact033_mm_space_requested_max=std::max<unsigned long long>(compact033_mm_space_requested_max,requested);
     // Release all allocated heap chunks
     HeapChunk* hc = cur_hc;
     do {
@@ -418,6 +431,7 @@ namespace Gecode { namespace Kernel {
   template<size_t s>
   forceinline void*
   MemoryManager::fl_alloc(SharedMemory& sm) {
+    compact033_mm_fl_calls++;
     size_t i = sz2i(s);
     FreeList* f = fl[i];
     if (f == nullptr) {
@@ -445,6 +459,7 @@ namespace Gecode { namespace Kernel {
   template<size_t sz>
   void
   MemoryManager::fl_refill(SharedMemory& sm) {
+    compact033_mm_fl_refills++;
     // Try to acquire memory from slack
     if (slack != nullptr) {
       MemoryChunk* m = slack;
@@ -452,6 +467,7 @@ namespace Gecode { namespace Kernel {
       do {
         char*  block = ptr_cast<char*>(m);
         size_t s     = m->size;
+        compact033_mm_slack_refill_bytes += s;
         assert(s >= sz);
         m = m->next;
         fl[sz2i(sz)] = ptr_cast<FreeList*>(block);
@@ -463,6 +479,7 @@ namespace Gecode { namespace Kernel {
         ptr_cast<FreeList*>(block)->next(nullptr);
       } while (m != nullptr);
     } else {
+      compact033_mm_bump_refill_bytes += MemoryConfig::fl_refill*sz;
       char* block = static_cast<char*>(alloc(sm,MemoryConfig::fl_refill*sz));
       fl[sz2i(sz)] = ptr_cast<FreeList*>(block);
       int i = MemoryConfig::fl_refill-2;
```

## Limits and final disposition

The measurements are local AppleClang arm64 process measurements, not a claim
about every compiler or architecture. Wall time is noisier than retired
instructions, and the retained 40.395 ms sample makes that visible. The model
matrix is deliberately limited to the two pinned workloads and three
restoration settings. The diagnostic instrumentation perturbs execution and is
used only for accounting; all timing rows come from uninstrumented Release
binaries. The all-family iterator harness actively reduces each source range to
one value and therefore measures a particular, reconstructible commit path.

Within those limits, the decision is stable. The candidate is correct, compact,
and beneficial for several two-range operations, but it causes repeatable
targeted regressions and worsens the remaining reified black-hole/XOR gap.
Removing the allocation alone is not enough to justify retaining the added
mode. Reject the candidate and leave production unchanged.
