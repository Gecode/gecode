# compact-034 disposable comparison report

## Identity and method

The repository baseline was `c2cf2b8f2369839a34000e6dc2f1526fbd01f3ae`
(`feature/compact`, immutable zdev snapshot `Wc3d61915a7b10fca`).  The checkout
remained unchanged.  Four source copies under `/private/tmp` used the retained
compact-033 instrumentation independently: `compact034-raw-src` (current
policy), `compact034-fl-src` (only capacities 2 and 3 use the existing Space
free lists), `compact034-spare-src` (exact live clone plus one uninitialised
spare pair), and `compact034-noshrink-src` (retain working capacity until
clone).  No interaction variant was tested because neither allocator nor clone
headroom qualified independently.

The free-list guard is `sizeof(RangePair)==8`,
`alignof(RangePair)<=GECODE_MEMORY_ALIGNMENT`, and capacity exactly 2 or 3,
therefore only the configured 16- and 24-byte classes on this arm64 build.
Allocation and matching disposal were changed together in resize, grow,
contraction, scratch-result, adopt, bounds-collapse, scalar split, and clone
paths.  Larger buffers retained raw `Space::alloc/free`.  The clone variant set
capacity to `live+1`, allocated that capacity, but copied and initialized only
the `live` prefix.

## Search histories

All numbers below are deterministic single-threaded searches.  Semantic tuples
were unchanged: Alpha `(solutions,propagations,nodes,failures) =
(1,50639,6617,3306)` at 1/1 and `(1,135206,6617,3306)` at 32/33; reified
black-hole was `(1,70065,484,232)` and `(1,322109,484,232)` respectively.

### Free-list allocation

| Model | c-d/a-d | pair alloc 2 / reused | pair alloc 3 / reused | refills | refill bytes slack+bump | all bump bytes raw -> FL | sum high-water raw -> FL | max high-water raw -> FL |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 23,189 / 9,435 | 16,464 / 4,048 | 7,739 | 98,544+1,047,872 | 18,294,040 -> 18,575,752 | 25,134,080 -> 25,222,144 | 8,192 -> 9,216 |
| Alpha | 32/33 | 53,986 / 44,948 | 36,495 / 25,344 | 13,051 | 537,176+1,430,912 | 19,976,696 -> 19,667,952 | 26,292,224 -> 26,330,112 | 10,240 -> 9,216 |
| black-hole | 1/1 | 12,108 / 1,530 | 7,550 / 3,422 | 2,120 | 59,056+284,480 | 17,608,304 -> 17,517,856 | 22,564,864 -> 22,202,368 | 264,192 -> 264,192 |
| black-hole | 32/33 | 30,345 / 23,753 | 22,900 / 21,057 | 3,461 | 543,248+480,256 | 33,482,952 -> 32,928,088 | 40,273,920 -> 39,651,328 | 264,192 -> 264,192 |

The address registry proves steady reuse, rather than equating a reachable free
list with reuse.  Reuse fractions ranged from 12.6% to 83.6% by class/history.
Conversely, cold acquisition reserves eight cells: the first missed 16-byte
allocation bumps 128 bytes and the first missed 24-byte allocation bumps 192
bytes unless reusable slack can supply the class.  Total `fl_calls` exactly
equalled the two pair-class allocation counts in these selected models, so
there was no simultaneous non-pair consumer in these runs; the refill table
still records competition for shared slack.  The allocator cannot reserve
these cells for `IntVarImp`, so any other same-class free-list user competes for
the same eight-cell batches.

Seven direct `/usr/bin/time -lp` runs at 32/33 gave median instruction changes
of **+11.35% Alpha** (423,693,776 -> 471,769,759) and **+3.79% black-hole**
(797,075,006 -> 827,289,722).  The complete seven-run samples were:

| Model | raw | free-list | spare | no-shrink |
|---|---|---|---|---|
| Alpha | 425486753, 423402390, 423184843, 423954324, 423942622, 423602602, 423693776 | 473053389, 471518506, 471769759, 471316507, 472292934, 472011888, 470490992 | 424602426, 425149899, 422960275, 423211681, 423443709, 422739223, 424901346 | 424808241, 422907828, 426509605, 423467759, 423508571, 422574526, 422499075 |
| black-hole | 797873409, 797075006, 796989077, 796743118, 797107530, 796863635, 797476958 | 829891464, 826795564, 826546955, 826830281, 829510489, 826951698, 827289722 | 796535090, 795356948, 796027077, 795860659, 796443249, 798318340, 796112728 | 797199172, 795279164, 794856039, 794958168, 795259578, 795565224, 794722577 |

Each timed process directly `exec`ed one model so `/usr/bin/time` counted the
model, while model output and diagnostics were suppressed.  A separate
twenty-process wall control timed a shell loop (not its hardware counters):
raw/free-list/spare/no-shrink were 0.91/1.05/0.91/0.91 seconds for Alpha and
2.01/2.11/2.02/2.00 seconds for black-hole.  Instrumentation is identical between
these variants, but these are policy diagnostics, not the frozen final gate.
The free-list branches and registry add work; the decisive point is that the
saved bump traffic did not turn into a runtime win and cold refills sometimes
raised Alpha high-water.

### One spare pair per sparse clone

| Model | c-d/a-d | clone allocations | added clone capacity bytes | first-clone-growth allocations raw -> spare | avoided | all requested bytes raw -> spare | sum high-water raw -> spare |
|---|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 1/1 | 52,839 | 422,712 | 14,526 -> 3,928 | 10,598 (72.9%) | 1,806,688 -> 1,810,632 | 25,134,080 -> 25,282,560 |
| Alpha | 32/33 | 18,997 | 151,976 | 52,070 -> 46,632 | 5,438 (10.4%) | 3,003,280 -> 2,931,408 | 26,292,224 -> 26,336,256 |
| black-hole | 1/1 | 31,634 | 253,072 | 5,794 -> 3,180 | 2,614 (45.1%) | 1,870,872 -> 1,934,384 | 22,564,864 -> 22,419,456 |
| black-hole | 32/33 | 45,515 | 364,120 | 19,280 -> 14,728 | 4,552 (23.6%) | 4,835,392 -> 4,998,520 | 40,273,920 -> 40,486,912 |

Headroom avoids one allocation only when the first post-clone increase is one
pair and no other capacity-consuming transition intervenes.  It is effective
in copy-heavy Alpha but much less so at recomputation-heavy 32/33, while its
eight bytes are paid for every sparse clone.  It did not reduce clone/read
instructions: for 2/3/64 ranges, five-batch clone instructions were raw
2.084/2.099/1.385 billion versus spare 2.097/2.115/1.385 billion.  Iteration
instructions were unchanged within 0.02% because only live elements are read
(86.55M, 99.65M, and 175.69M for 2/3/64 ranges).  Search instruction medians
were approximately -0.15% Alpha and -0.1% black-hole, below the 3% decision
rule, while high-water moved in both directions by less than 0.7%.

The structural gate remains unchanged.  A two-live-pair clone with one spare
owns 24 bytes versus 32 bytes for two logical 16-byte XOR nodes, exactly a 25%
reduction; larger live counts have more margin.  Thus the candidate does not
waive the gate, but it consumes most of the margin for the smallest sparse
clone without a measurable model win.

### Strictly-below-25% contraction versus clone-only compaction

Current contraction fired only 4/13 times in Alpha 1/1 and 32/33, and 222/1,709
times in black-hole.  Removing it saved respectively 96, 312, 7,288, and
81,648 requested bytes.  Alpha high-water was identical; black-hole sum
high-water changed 22,564,864 -> 22,564,864 at 1/1 and 40,273,920 ->
40,044,544 at 32/33.  Median 32/33 instructions were effectively neutral
(roughly -0.1% Alpha and -0.3% black-hole).

`Space::free` does make a contracted-away old buffer available to later
`fl_alloc`, but raw pair allocation cannot reuse it, and releasing it cannot
lower the Space high-water already reached.  The current contraction instead
allocates/copies a smaller buffer and may supply future unrelated free-list
work.  Clone-only retention is slightly cheaper in the selected histories, but
can leave a low-live domain owning arbitrarily more capacity than the replaced
XOR nodes until destruction.  That violates the structural gate for individual
domains; the tiny time/traffic saving does not justify redefining or averaging
away that gate.

## Controls and validation

- All four variants built `alpha`, `black-hole`, and `gecode-test`; each passed
  all ten `gecode-test -iter 1 -threads 1 -stop true -test '^Int::Dom'` cases.
- The free-list variant passed the actual maintained `gecode-fault-test`
  binary, including `Fault::IntVar::PairBuffer` clone and update recovery.
  The spare variant's maintained binary failed exactly that test, as expected:
  the test assumes that the first post-clone split allocates and therefore must
  throw under an armed pair-buffer fail point.  With one spare pair, that split
  is deliberately allocation-free, so the old expectation no longer describes
  the variant.
- The disposable `compact034-spare-fault.cpp` replacement control passed.  It
  armed the fail point across the headroom-covered 2-to-3 split, proved no
  allocation check was consumed and verified the resulting domain; it then
  armed the next 3-to-4 split, observed `MemoryExhausted`, verified the original
  three-range clone remained intact, reset the fail point, retried successfully,
  and confirmed source/clone independence.  Output was
  `headroom_split=allocation_free growth_failure=recovered ranges=4`.
- Clone/read controls above cover 2, 3, and 64 ranges.  Checksums matched across
  all variants.
- The allocation-free one-range bounds path is untouched by every variant.
  The retained pinned XOR/current compact bounds control at the same source
  generation remains applicable: compact wall +3.85% and instructions +9.43%
  (the later full pinned control recorded +3.85% wall and +9.43% instructions
  for current `head`; no candidate changes this code path).
- The pinned restoration control remains the September 10 32/33 reified
  black-hole comparison: current compact was +3.65% runtime and +3.01%
  instructions versus XOR, with identical semantic SHA-256
  `c343cf7e89ca5d06bd7aad6e1b6d36a3b7627b3b1154827d609d5d5db24ccc31`.
  This report compares policy deltas to that current compact control; it does
  not claim the instrumented variants are a new frozen final gate.

## Recommendation

Retain all three current production policies: raw bump allocation for pair
buffers, exact-live clone capacity, and strictly-below-25% live contraction.
The free list demonstrably reuses cells and lowers traffic/high-water in some
black-hole histories, but costs 3.8-11.3% instructions and introduces cold
eight-cell reservations.  Clone headroom avoids many allocations only in the
copy-heavy history, pays eight bytes on every sparse clone, and produces no
3% model or clone/read win.  Clone-only contraction is marginally cheaper but
fails the existing per-domain structural-memory bound.  This is the simplest
decision: no interaction variant and no production change.

## Reproduction

Apply `compact034-instrumentation.patch` to the recorded HEAD in a disposable
copy, then apply exactly one policy patch.  The policy patches retain absolute
disposable-tree prefixes and therefore require `-p4`; this was rechecked from
three clean copies of HEAD:

```sh
git apply /private/tmp/compact034-instrumentation.patch
# Choose one:
git apply -p4 /private/tmp/compact034-fl-h1.patch \
  /private/tmp/compact034-fl-h2.patch /private/tmp/compact034-fl-cpp.patch
git apply -p4 /private/tmp/compact034-spare.patch
git apply -p4 /private/tmp/compact034-noshrink.patch
git diff --check
```

Configure with:

```sh
cmake -S SRC -B BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG' -DGECODE_ENABLE_QT=OFF \
  -DGECODE_ENABLE_GIST=OFF -DGECODE_ENABLE_MPFR=ON \
  -DGECODE_ENABLE_EXAMPLES=ON -DGECODE_BUILD_SHARED=ON \
  -DGECODE_BUILD_STATIC=OFF
cmake --build BUILD --target alpha black-hole gecode-test -j 8
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 \
  -stop true -test '^Int::Dom'
DYLD_LIBRARY_PATH=BUILD BUILD/bin/alpha -threads 1 -seed 1 -solutions 1 \
  -interrupt false -c-d 32 -a-d 33 -time 30000 -mode solution
DYLD_LIBRARY_PATH=BUILD BUILD/bin/black-hole -propagation reified \
  -threads 1 -seed 1 -solutions 1 -interrupt false \
  -c-d 32 -a-d 33 -time 30000 -mode solution
clang++ -O3 -DNDEBUG -std=c++17 -I SRC compact-028-operations.cpp \
  -L BUILD -Wl,-rpath,BUILD -lgecodeminimodel -lgecodeint \
  -lgecodesearch -lgecodekernel -lgecodesupport -o compact034-operations
DYLD_LIBRARY_PATH=BUILD ./compact034-operations clone 64 5
DYLD_LIBRARY_PATH=BUILD ./compact034-operations iterate 64 5
```

For fault checks add `-DGECODE_ENABLE_FAULT_INJECTION=ON`, build the
`gecode-fault-test` target, and run `BUILD/bin/gecode-fault-test`.  Compile the
spare-specific disposable control with the same fault build and run it as shown
below:

```sh
cmake --build BUILD --target gecode-fault-test -j 8
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-fault-test
clang++ -O0 -g -std=c++17 -I BUILD -I SRC \
  /private/tmp/compact034-spare-fault.cpp -L BUILD -Wl,-rpath,BUILD \
  -lgecodeminimodel -lgecodeint -lgecodesearch -lgecodekernel \
  -lgecodesupport -o /private/tmp/compact034-spare-fault
DYLD_LIBRARY_PATH=BUILD /private/tmp/compact034-spare-fault
```

The seven-run instruction command was the following outer loop, with MODEL and
BUILD substituted for each variant; the `exec` is required so counters cover
the model rather than a wrapper shell:

```sh
for i in 0 1 2 3 4 5 6; do
  /usr/bin/time -lp /bin/sh -c \
    "exec 'BUILD/bin/MODEL' -threads 1 -seed 1 -solutions 1 \
     -interrupt false -c-d 32 -a-d 33 -time 30000 -mode solution \
     MODEL_EXTRA >/dev/null 2>/dev/null"
done
```

For the twenty-process elapsed control, one `/usr/bin/time -lp /bin/sh -c`
wrapped `i=0; while [ $i -lt 20 ]; do ...; i=$((i+1)); done`; only its `real`
field was used because child hardware counters are not accumulated by the
shell. `MODEL_EXTRA` is empty for Alpha and `-propagation reified` for
black-hole.
