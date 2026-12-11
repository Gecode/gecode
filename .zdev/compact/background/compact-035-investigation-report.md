# compact-035: cardinality and fixed work in small tells

## Decision

Keep cached cardinality. Do not introduce holes accounting or a bounds-only hybrid. Do not integrate a tell shortcut from this task.

The one tested independent shortcut—returning through `set_interval` when `narrow_ranges(false)` consumes exactly one valid range—reduced its isolated terminal-one-range instruction count by 8.5–14.7%, but had zero hits in all six measured complete Alpha and reified-black-hole searches. Its nine-instruction code growth and extra branch therefore buy nothing in the measured workload. This is a checked no-change recommendation.

## Identity and boundaries

The source was snapshot `Wfa37eeea2f62ba54`, HEAD `bb8e258e1d12d5ea2f1f308bd09b842232881062`, AppleClang 21.0.0, arm64 macOS, Ninja Release with `-O3 -DNDEBUG`. Production source identities were:

- `gecode/int/var-imp.hpp`: `7d9fce9beecbafb151dfeebf9d390d54f6649b3664a9162c2a6c7de9e642c4e9`
- `gecode/int/var-imp/int.hpp`: `dc602011d6e6e30e4098234bc1c8bc4b48cc96396cef3f250c098cf60102873f`
- `gecode/int/var-imp/int.cpp`: `b47b0cf63ed8ff1dd90a7822b6c875020917024ed3d71f7450a5200bbf2a9d1d`

All instrumentation and variants were disposable copies. No production, test, `.zdev`, index, or commit state changed.

## Cardinality comparison

Both fields preserve the compiler-checked 64-byte, 8-byte-aligned `IntVarImp`. Cached size makes `size()` a load. Holes makes it `dom.width()-holes`, requiring both bounds and arithmetic for every size query. Complete-surface inspection covered constructors, cloning, `val`, `assigned`, `size`, `med`, regret, consistency, classification, result commit/adoption, scalar `lq/gq/eq/nq`, and every range/value `narrow/inter/minus` writer.

No complete-surface scan disappears with holes. Scalar paths already update cardinality from the exact removed width. Intersection/narrow writers already accumulate emitted widths while producing output; subtraction accumulates removed widths while consuming input. `classify` still needs old and new cardinality. Holes therefore exchanges existing arithmetic for query arithmetic rather than eliminating a traversal.

The retained compact-002 matched field probe measured about 27% improvement for repeated cardinality queries with cached size and a 15–17% difference on trim updates in the opposite direction. Neither passed its 3% dominance rule; cached size was the specified fallback. The new complete-model accessor mix was:

| workload | min | max | range | assigned | size |
| --- | ---: | ---: | ---: | ---: | ---: |
| Alpha 1/1 | 824,653 | 826,526 | 63,966 | 122,581 | 0 |
| Alpha 8/2 | 1,025,107 | 1,029,659 | 87,622 | 159,320 | 0 |
| Alpha 32/33 | 2,554,188 | 2,555,684 | 287,517 | 393,368 | 0 |
| reified black-hole 1/1 | 286,828 | 269,837 | 39,053 | 97,041 | 131,778 |
| reified black-hole 8/2 | 440,042 | 415,208 | 61,816 | 140,630 | 189,245 |
| reified black-hole 32/33 | 1,507,640 | 1,310,855 | 286,637 | 390,585 | 287,220 |

Alpha supplies the update-heavy side; black-hole supplies substantial size-query demand and, per compact-033, is 71–80% no-op. This mixed workload does not overturn compact-002's fallback. A bounds-only hybrid is unwarranted: bounds mode already computes construction/update size from `dom.width()`, allocates nothing, and retains the base footprint. Giving the same word different meanings by mode would add branches and invariants without removing sparse writer work.

### Query/count instrumentation reconstruction

Starting from the three source hashes above, declare `GECODE_INT_EXPORT void compact035_query(unsigned int kind);` inside `namespace Gecode::Int` in `var-imp.hpp`. In `int.hpp`, insert `compact035_query(0..4)` immediately before the returns in `min`, `max`, `range`, `assigned`, and `size`. In the independent branch of `narrow_ranges`, immediately after constructing `p`, incrementing the iterator, and skipping an invalid `p`, insert:

```cpp
if ((n == 0) && !i())
  compact035_query(5);
```

In `int.cpp`, add `<cstdio>` and `<cstdlib>` and this namespace-local counter/atexit implementation:

```cpp
namespace {
  unsigned long long compact035_counts[6] = {};
  void compact035_print(void) {
    std::fprintf(stderr,
      "COMPACT035_QUERY min=%llu max=%llu range=%llu assigned=%llu size=%llu narrow_one=%llu\n",
      compact035_counts[0], compact035_counts[1], compact035_counts[2],
      compact035_counts[3], compact035_counts[4], compact035_counts[5]);
  }
  struct Register { Register(void) { std::atexit(compact035_print); } } reg;
}
void compact035_query(unsigned int kind) { compact035_counts[kind]++; }
```

Configure and build as described below, then run the exact six commands, substituting `MODEL=alpha` or `black-hole`, `(CD,AD)=(1,1),(8,2),(32,33)`, and adding only `-propagation reified` for black-hole:

```sh
DYLD_LIBRARY_PATH=COUNT_BUILD COUNT_BUILD/bin/MODEL \
  -threads 1 -seed 1 -solutions 1 -interrupt false \
  -c-d CD -a-d AD -time 30000 -mode solution [BLACK_HOLE_EXTRA]
```

The actual six stderr records were exactly:

```text
count2-alpha-1,1.err: COMPACT035_QUERY min=824653 max=826526 range=63966 assigned=122581 size=0 narrow_one=0
count2-alpha-8,2.err: COMPACT035_QUERY min=1025107 max=1029659 range=87622 assigned=159320 size=0 narrow_one=0
count2-alpha-32,33.err: COMPACT035_QUERY min=2554188 max=2555684 range=287517 assigned=393368 size=0 narrow_one=0
count2-black-hole-1,1.err: COMPACT035_QUERY min=286828 max=269837 range=39053 assigned=97041 size=131778 narrow_one=0
count2-black-hole-8,2.err: COMPACT035_QUERY min=440042 max=415208 range=61816 assigned=140630 size=189245 narrow_one=0
count2-black-hole-32,33.err: COMPACT035_QUERY min=1507640 max=1310855 range=286637 assigned=390585 size=287220 narrow_one=0
```

These are the only terminal-hit results used. No positional or timed-out workload is part of this report.

## Rejected terminal-one-range shortcut

The disposable source change in the independent `narrow_ranges` loop was:

```diff
 RangePair p(i.min(),i.max());
 ++i;
 if (p.min > p.max)
   continue;
+if ((n == 0) && !i())
+  return set_interval(home,p.min,p.max);
```

It eliminates width accumulation, the remaining generic loop exit, local-buffer/result-capacity decisions, and `finish_direct` for exactly one valid emitted range. It preserves consumption because `++i` precedes the terminal check. `set_interval` derives cardinality from the endpoints and uses the same `classify` and notification path: unchanged input remains `ME_INT_NONE`, singleton becomes `ME_INT_VAL`, endpoint change is `ME_INT_BND`, and an interior one-range replacement has the same bounds/cardinality classification. Invalid first ranges remain on the existing skip/fail path.

It cannot affect dependent aliasing: it exists only after the `depends` branch. Shared equality passes `shared(x0,x1)` and stays dependent when aliased. Offset/minus wrappers preserve iterator order and pass false only for independent input. Element's false-dependent range producers and the relation false-dependent producer are ordered canonical inputs. No subset assumption is needed for replacement semantics, although the measured trusted producers already emit subsets. `narrow_v` still routes through `inter_ranges`, preserving intentional old-domain intersection. The shortcut neither accesses unread domain pairs nor allocates, so it does not change narrow_v, shared-view, rescue, fault, or ownership behavior.

### Microcontrols and emitted code

The matched probe constructed 1-, 2-, 64-, and 512-range domains and applied terminal-one, two-range, unchanged, and endpoint-trim independent range tells for 15 batches. Every current/shortcut checksum matched.

| old ranges / result | current instructions | shortcut instructions | change |
| --- | ---: | ---: | ---: |
| 1 / one unchanged | 63,518,259 | 54,172,067 | -14.71% |
| 1 / one endpoint trim | 90,535,981 | 81,195,471 | -10.32% |
| 2 / terminal one | 96,920,781 | 88,092,032 | -9.11% |
| 64 / terminal one | 24,067,706 | 21,964,031 | -8.74% |
| 512 / terminal one | 3,086,591 | 2,825,471 | -8.46% |
| 2 / two unchanged | 83,654,701 | 84,147,359 | +0.59% |
| 64 / two | 34,299,686 | 34,422,521 | +0.36% |
| 64 / unchanged | 234,329,475 | 234,478,349 | +0.06% |
| 64 / trim | 235,967,480 | 236,068,327 | +0.04% |
| 512 / unchanged | 222,057,903 | 222,078,161 | +0.01% |
| 512 / trim | 222,267,387 | 222,283,074 | +0.01% |

Wall time moved in the same direction for terminal-one controls but is supporting evidence only. `nm` and `otool -tvV` delimit the instantiated `narrow_ranges<R>` at `0x100001780..0x100002188` current and `0x100001780..0x1000021ac` shortcut: the optimized body grows 36 bytes, nine arm64 instructions. Probe SHA-256 identities were current `6ef49e010b942a53b8f52f36f2a0c0d7d241db3483b64c763ab61a9ec7b6e6e6` and shortcut `b1e7e2c66efa8948c4d231ed7bb526903cb333b29330155499bd844587d554a0`.

Zero complete-workload hits outweigh the isolated gain, so the shortcut is rejected.

## Complete-model and retained XOR controls

Current and shortcut Release binaries were run for Alpha and reified black-hole at 1/1, 8/2, and 32/33. Alpha matched `(solutions,nodes,failures)=(1,6617,3306)` and propagations 50,639/61,002/135,206. Reified black-hole matched `(1,484,232)`; compact-033's instrumented workload records propagations 70,065/109,491/322,109. The terminal counter was zero in every run, so no model speedup was expected or observed. Single-process wall readings were diagnostic, not an acceptance campaign.

The unchanged pinned XOR controls remain: at 64 ranges compact uses 0.342x XOR clone instructions and 0.207x XOR iteration instructions; first split uses about 4.27x XOR instructions. At 512 ranges compact drop-first uses 9.93x XOR instructions. The one-range lower-endpoint control remains +3.85% wall and +9.43% instructions. Neither cached cardinality nor the rejected shortcut closes these scalar movement, split, or bounds gaps. Compact-015 remains the full acceptance gate.

## Focused validation

Current Release executable SHA-256: `alpha` `0dc78d928fcbec92983b8cd6f85cf0fc283988df84d65e6e9d411f629467b4bb`; `black-hole` `63225bfc9bb7996e8a8411a326cf34b93898c4719977c720ca59d16b6cea16c3`; `gecode-test` `ec42141a5e026a30a41235bee469b8e0c70472c920ed6c6a5385c425ffcbb7de`.

Shortcut Release executable SHA-256: `alpha` `b81fe8ebc2e43b10f5bd4e26019627027162aa5582f2f4645fbcd29896b7703e`; `black-hole` `97ceaf08f59339f7c823a0634f2b01ed7ca5bd257960008122934673da9e0af1`; `gecode-test` `2c345fa18c69f96abe2dce30bd81dc3c3205adb671f3cd904f7e046e0c67e38a`.

For both current and shortcut builds, the exact commands below exited zero:

```sh
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 -stop true -test '^Int::Basic'
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 -stop true -test '^Int::Dom'
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 -stop true -test '^Int::Element::Int::Int'
DYLD_LIBRARY_PATH=BUILD BUILD/bin/gecode-test -iter 1 -threads 1 -stop true -test '^Int::Linear::Int'
```

Each side passed respectively 7 Basic tests (scalar, iterator ordering/delta, sparse queries, and advisor observer), 10 Dom tests, 73 integer Element tests including shared variants, and 548 integer Linear tests including the domain-linear consumer.

Fault builds used Debug with `-DGECODE_ENABLE_FAULT_INJECTION=ON`. Current `gecode-fault-test` SHA-256 was `f75c8a21b4a9cea48245c6c319d1ffa039d915f7b815842946f4da9497bdef67`; shortcut was `f23418cdc903036a4382b3910edddc0a0515e8aeedfde8d557893f7b82f586b1`. Both exited zero and passed two tests with:

```sh
DYLD_LIBRARY_PATH=FAULT_BUILD FAULT_BUILD/bin/gecode-fault-test \
  -iter 1 -threads 1 -stop true \
  -test '^Fault::IntVar::PairBuffer' -test '^Fault::Clone::AdvisorCopy'
```

This covers pair-buffer allocation/source recovery and advisor copy behavior. The rejected shortcut introduces no allocation site and reaches `set_interval` only after complete independent-input consumption.

## Reproduction

For each source copy:

```sh
cmake -S SRC -B BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG' \
  -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON \
  -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
cmake --build BUILD --target alpha black-hole gecode-test -j 8
```

The disposable probe was compiled with the corresponding headers/libraries using `clang++ -O3 -DNDEBUG -std=c++17` and `-lgecodeminimodel -lgecodeint -lgecodesearch -lgecodekernel -lgecodesupport`, then run as `narrow-{current,shortcut} SHAPE RANGES 15` for `SHAPE=one,two,unchanged,trim` and `RANGES=1,2,64,512` where applicable. Its source constructed canonical `[4k,4k+1]` domain ranges; terminal-one supplied the first range, two supplied the first and last, unchanged supplied the domain, and trim incremented the first minimum. It accumulated returned events and final public size/min/max in the checksum and read retired instructions through `proc_pid_rusage(RUSAGE_INFO_V4)` around tells only.

No temporary source, output, executable, timeout, harness, or patch is required to understand or integrate this decision. Integration, if revisited after workload changes, can reconstruct the seven-line counter and two-line shortcut directly from this report.
