# compact-033 measurement report

## Scope and identity

This bounded, measurement-only investigation used repository HEAD
`5b644abc45e8e218790e4b09a64afe66c76083ef` on arm64 macOS 26.6.2 with
AppleClang 21.0.0. It copied the source to `/private/tmp/compact033-src` and
extended the retained compact-028 instrumentation there. The repository stayed
clean; no production source, tests, `.zdev` state, or commits changed.

Final SHA-256 identities:

| Artifact | SHA-256 |
| --- | --- |
| `alpha` | `ca3e27691b3981a5c7044ea8a89d82f5e6fe8cf58f8fb5222ee8d9bf95f2ec56` |
| `black-hole` | `023fa81c371205eb944bc093ac736ecbd8e3434ad9725b1839f7e83be1a2a2f0` |
| `gecode-test` | `ed3c40f4ac9b7c3ef78a0808e5770f8e034358a7894892e46f89291e3a27ca2b` |
| `libgecodeint.6.4.0.dylib` | `d96a31882500fbdf44a9081f68f9c5f8bbd360781cb2be7bae37bbf13d0f9d96` |
| `libgecodekernel.6.4.0.dylib` | `f2920dc24ed299edf87e79e59edf1ee7015bf84e850720f4f5c02d7d39e4a502` |
| `CMakeCache.txt` | `d662115f265be1f0ba14f79cc4f69a26df959cdd26bb075dfdd9cce0fb23e9a1` |

## Calls, outcomes, and shapes

Counts are call-weighted. Shape is the old domain range count.

| Model | c-d/a-d | Calls | Changed | No-op | Failed | 1 range | 2 ranges | >2 ranges |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 89,810 | 80.331% | 18.610% | 1.059% | 42.35% | 26.57% | 31.08% |
| Alpha | 8/2 | 124,961 | 78.278% | 20.946% | 0.776% | 42.44% | 26.07% | 31.49% |
| Alpha | 32/33 | 361,933 | 83.707% | 16.012% | 0.281% | 50.28% | 27.02% | 22.70% |
| Reified black-hole | 1/1 | 220,230 | 19.995% | 79.980% | 0.025% | 48.94% | 10.03% | 41.03% |
| Reified black-hole | 8/2 | 330,481 | 19.916% | 80.068% | 0.016% | 49.39% | 9.72% | 40.88% |
| Reified black-hole | 32/33 | 1,003,753 | 28.732% | 71.263% | 0.005% | 47.58% | 10.83% | 41.59% |

Every counted old domain had `max-min <= 63`, so every counted call was
span-eligible for a one-word bitmap. This is eligibility, not a measurement of
conversion or iteration cost.

Successful changed scalar `nq` histories were classified by mutation position:

| Model | c-d/a-d | Front | Internal | Tail |
| --- | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 5,206 | 19,110 | 1,550 |
| Alpha | 8/2 | 6,543 | 33,892 | 2,121 |
| Alpha | 32/33 | 22,126 | 147,154 | 4,488 |
| Reified black-hole | 1/1 | 5,327 | 14,511 | 1,885 |
| Reified black-hole | 8/2 | 7,944 | 22,836 | 2,623 |
| Reified black-hole | 32/33 | 39,521 | 156,642 | 9,286 |

Internal mutation dominates. These counts intentionally exclude iterator
writers and unsuccessful/no-op scalar calls.

Scalar outcomes also come from the wrapper's returned `ModEvent`, including
failure after in-bounds lookup (`eq` of a hole and `nq` of a singleton):

| Model | c-d/a-d | gq changed/no-op/failed | lq changed/no-op/failed | eq changed/no-op/failed | nq changed/no-op/failed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 19,527/0/161 | 18,573/0/94 | 8,179/0/696 | 25,866/16,714/0 |
| Alpha | 8/2 | 22,675/0/188 | 22,391/0/101 | 10,195/0/681 | 42,556/26,174/0 |
| Alpha | 32/33 | 61,195/0/216 | 52,554/0/162 | 15,448/0/639 | 173,768/57,951/0 |
| Reified black-hole | 1/1 | 3,318/2,418/9 | 2,205/3,564/9 | 2,515/4,197/15 | 21,723/128,100/21 |
| Reified black-hole | 8/2 | 4,917/3,261/10 | 3,063/4,763/5 | 3,744/5,131/17 | 33,403/196,071/19 |
| Reified black-hole | 32/33 | 16,102/8,332/8 | 11,536/11,157/6 | 18,808/9,636/12 | 205,449/593,566/22 |

Iterator outcomes are taken from each wrapper's returned `ModEvent`; they are
not inferred from `Space::failed()`. Only iterator families exercised by
reified black-hole are shown (`narrow_r`, `inter_r`, `inter_v`, `minus_v`):

| c-d/a-d | narrow_r changed/no-op/failed | inter_r changed/no-op/failed | inter_v changed/no-op/failed | minus_v changed/no-op/failed |
| ---: | ---: | ---: | ---: | ---: |
| 1/1 | 13,674/20,413/1 | 50/1,932/0 | 0/486/0 | 549/15,031/0 |
| 8/2 | 20,157/31,293/1 | 50/2,412/0 | 0/748/0 | 484/20,932/0 |
| 32/33 | 35,253/58,707/2 | 50/5,506/0 | 0/2,523/0 | 1,199/25,879/0 |

## Lifetimes and allocation-forcing transitions

Variable generations are finalized when a constructor reuses an address; this
removes compact-028's stale clone-address matches. Remaining generations are
finalized at process exit. Lifetime buckets count tells, not elapsed time.

| Model | c-d/a-d | 2->3 total | 2->3 allocated | Clone growth total | Clone growth allocated | 0 calls | 1 call | 2-3 calls | >3 calls |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 2,819 | 2,797 (99.2%) | 14,548 | 14,526 (99.8%) | 34,828 | 28,192 | 19,615 | 3,451 |
| Alpha | 8/2 | 5,957 | 5,841 (98.1%) | 24,940 | 24,866 (99.7%) | 24,364 | 31,088 | 22,872 | 7,762 |
| Alpha | 32/33 | 32,423 | 31,312 (96.6%) | 52,070 | 52,070 (100%) | 12,977 | 14,159 | 9,970 | 48,928 |
| Reified black-hole | 1/1 | 1,486 | 1,235 (83.1%) | 6,644 | 5,794 (87.2%) | 16,556 | 10,277 | 8,655 | 16,687 |
| Reified black-hole | 8/2 | 2,434 | 1,968 (80.9%) | 9,420 | 7,888 (83.7%) | 12,791 | 6,776 | 9,128 | 23,017 |
| Reified black-hole | 32/33 | 12,750 | 9,965 (78.2%) | 20,987 | 19,280 (91.9%) | 7,364 | 10,839 | 8,142 | 37,932 |

Copy-heavy populations are short-lived; recomputation-heavy runs shift weight
to generations with more than three tells. Exact-live clone growth almost
always allocates in Alpha and commonly allocates in black-hole.

## Requested capacity, bump traffic, reuse, and high-water

Pair bytes are requested domain-buffer bytes. All bump bytes include all
`MemoryManager::alloc` traffic. The sum and maximum high-water columns use the
heap chunks requested over each destroyed `Space`; they are not RSS.

| Model | c-d/a-d | Pair requested bytes | All bump bytes | Spaces | Sum Space high-water | Max Space high-water |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 1,806,688 | 18,294,040 | 3,311 | 25,134,080 | 8,192 |
| Alpha | 8/2 | 2,018,832 | 18,537,136 | 3,311 | 25,101,312 | 9,216 |
| Alpha | 32/33 | 3,003,280 | 19,976,696 | 3,309 | 26,292,224 | 10,240 |
| Reified black-hole | 1/1 | 1,870,872 | 17,608,304 | 252 | 22,564,864 | 264,192 |
| Reified black-hole | 8/2 | 2,167,128 | 19,227,872 | 244 | 24,811,520 | 264,192 |
| Reified black-hole | 32/33 | 4,835,392 | 33,482,952 | 235 | 40,273,920 | 264,192 |

Current runs recorded zero `fl_alloc` calls, free-list refills, slack-refill
bytes, and bump-refill bytes. Direct pair-buffer address reuse was also zero.
This agrees with the source path: `Space::alloc` calls `ralloc`, which calls
`MemoryManager::alloc` and bump-allocates; `Space::free` feeds
`MemoryManager::reuse`, whose blocks can only be consumed by `fl_alloc`.
Therefore current pair storage must not be credited with reuse of returned
buffers. Replacement-return bytes were sampled but are incomplete for other
free sites and are not presented as total frees.

Instrumented RSS is deliberately omitted. The comparable retained compact-028
controls report 4,833,280 bytes RSS for compact reified black-hole 32/33 and
3,162,112 bytes for the bounds control. RSS is not used as requested capacity,
bump traffic, reuse, refill, or Space high-water evidence.

## Hand-computable traces

1. Exact clone of `[0,9],[20,29]`, then `nq(24)`: three ranges, size 19,
   one 2->3 transition, one allocation, and one first-clone growth/allocation.
2. `[0,9],[20,29],[40,49],[60,69]`, then `gq(40)`, then `nq(44)`:
   pruning leaves two live ranges with retained capacity; the split creates
   three ranges without allocation.
3. `lq(-1)` on `[0,9],[20,29]`: `ME_FAILED`, counted once as failure and not
   as a no-op.
4. Twenty create/destroy cycles plus the preceding Spaces produced 21 reused
   variable addresses. Constructor generation reset prevented false clone
   attribution.
5. An empty dependent `narrow_r` returned `ME_INT_FAILED` and was classified
   from that returned event. A three-range dependent result exercised the
   append allocation, and an eight-range intersection exercised rescue
   overflow/detachment allocation.
6. `eq(15)` on `[0,9],[20,29]` returned `ME_INT_FAILED` after the in-bounds
   hole lookup. `nq(7)` on assigned `[7,7]` also returned `ME_INT_FAILED`.

Aggregate hand arithmetic was success/no-op/failure `5/0/4`, old shapes
`1/6/2` for one/two/>two ranges, new shapes `1/4/4`, three 2->3 transitions
with two allocations, one clone growth with one allocation, and 8 moved plus
56 copied bytes. The dependent append produced three ranges of size 6; rescue
detachment produced eight ranges of size 16.

The focused semantic control
`gecode-test -iter 1 -threads 1 -stop true -test '^Int::Dom'` passed all ten
listed Int::Dom tests. Retained large/bounds controls remain: at 64 ranges a
first split used about 4.27 times XOR instructions; at 512 ranges drop-first
used 9.93 times; compact clone/iteration at 64 ranges used 0.342/0.207 times;
and the one-range lower-endpoint control was +3.85% wall and +9.43%
instructions.

## Search semantics

| Model | c-d/a-d | Solutions | Propagations | Nodes | Failures | Restarts |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 1 | 50,639 | 6,617 | 3,306 | 0 |
| Alpha | 8/2 | 1 | 61,002 | 6,617 | 3,306 | 0 |
| Alpha | 32/33 | 1 | 135,206 | 6,617 | 3,306 | 0 |
| Reified black-hole | 1/1 | 1 | 70,065 | 484 | 232 | 0 |
| Reified black-hole | 8/2 | 1 | 109,491 | 484 | 232 | 0 |
| Reified black-hole | 32/33 | 1 | 322,109 | 484 | 232 | 0 |

These tuples match the retained controls.

## Reproduction

```sh
test "$(git rev-parse HEAD)" = 5b644abc45e8e218790e4b09a64afe66c76083ef
cp -R "$PWD" /private/tmp/compact033-src
git -C /private/tmp/compact033-src apply /private/tmp/compact033-instrumentation.patch

cmake -S /private/tmp/compact033-src -B /private/tmp/compact033-build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release '-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG' \
  -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_EXAMPLES=ON \
  -DGECODE_BUILD_SHARED=ON -DGECODE_BUILD_STATIC=OFF
cmake --build /private/tmp/compact033-build --target alpha black-hole gecode-test -j 8

DYLD_LIBRARY_PATH=/private/tmp/compact033-build \
  /private/tmp/compact033-build/bin/alpha \
  -threads 1 -seed 1 -solutions 1 -interrupt false \
  -c-d CD -a-d AD -time 30000 -mode solution

DYLD_LIBRARY_PATH=/private/tmp/compact033-build \
  /private/tmp/compact033-build/bin/black-hole \
  -threads 1 -seed 1 -solutions 1 -interrupt false \
  -c-d CD -a-d AD -time 30000 -mode solution -propagation reified
```

Run each command with `(CD,AD)` equal to `(1,1)`, `(8,2)`, and `(32,33)`.
The standalone patch `/private/tmp/compact033-instrumentation.patch` has
SHA-256 `9a9dfec2c87eeaf031ee13ba1935340713006de1e1af54dd1b7394fff5113cbd`
and applies cleanly to the recorded HEAD. It incorporates and extends the
retained compact-028 method. Instrumented source hashes are: `var-imp.hpp`
`35af02336a895cc7d0b163e6b8bee45c777a31fe80195bdc29b728fd2f30092d`,
`int.hpp` `13137e8f7d89fe83fd41f0fabe1ec1004a27475336b7671ad0a06a15a32bdf64`,
`int.cpp` `677bb85c711611cae47c68eea3763841b552923fb5093c57905a1e83df1029ad`,
and `memory/manager.hpp`
`bfd332734f04a195ddc38228ed32a394fa146623db7b7d79949bfdffd9897f01`.
The retained `.zdev/compact/background/compact-028-operations.cpp` supplies the
fixed-work control method.

The hand probe was compiled and run with:

```sh
clang++ -O0 -g -std=c++17 -I/private/tmp/compact033-src \
  /private/tmp/compact033-hand.cpp -L/private/tmp/compact033-build \
  -Wl,-rpath,/private/tmp/compact033-build -lgecodeminimodel -lgecodeint \
  -lgecodesearch -lgecodekernel -lgecodesupport -o /private/tmp/compact033-hand
DYLD_LIBRARY_PATH=/private/tmp/compact033-build /private/tmp/compact033-hand
DYLD_LIBRARY_PATH=/private/tmp/compact033-build \
  /private/tmp/compact033-build/bin/gecode-test -iter 1 -threads 1 \
  -stop true -test '^Int::Dom'
```

Its complete source is:

```cpp
#include <gecode/int.hh>
#include <cstdio>
using namespace Gecode;
struct S: Space { IntVar x; S(const IntSet& d):x(*this,d){} S(S& s):Space(s){x.update(*this,s.x);} Space* copy() override{return new S(*this);} };
struct R { const int* p; int n; bool operator()()const{return n;} void operator++(){p+=2;--n;} int min()const{return p[0];} int max()const{return p[1];} unsigned int width()const{return p[1]-p[0]+1;} };
static IntSet set(const int* p,int n){R r{p,n};return IntSet(r);}
static unsigned ranges(IntVar x){unsigned n=0;for(IntVarRanges q(x);q();++q)n++;return n;}
int main(){
  const int two[]={0,9,20,29};
  S* a=new S(set(two,2)); S* c=static_cast<S*>(a->clone()); Int::IntView cv(c->x); auto m1=cv.nq(*c,24); std::printf("clone_split %d %u %u\n",m1,ranges(c->x),c->x.size()); delete c; delete a;
  const int four[]={0,9,20,29,40,49,60,69};
  S* p=new S(set(four,4)); Int::IntView pv(p->x); auto m2=pv.gq(*p,40); auto m3=pv.nq(*p,44); std::printf("prune_split %d %d %u %u\n",m2,m3,ranges(p->x),p->x.size()); delete p;
  S* f=new S(set(two,2)); Int::IntView fv(f->x); std::printf("scalar_failure %d\n",fv.lq(*f,-1)); delete f;
  S* eh=new S(set(two,2)); Int::IntView ehv(eh->x); std::printf("eq_hole_failure %d\n",ehv.eq(*eh,15)); delete eh;
  const int one[]={7,7}; S* as=new S(set(one,1)); Int::IntView asv(as->x); std::printf("nq_assigned_failure %d\n",asv.nq(*as,7)); delete as;
  S* ef=new S(set(two,2)); Int::IntView efv(ef->x); R empty{nullptr,0}; std::printf("iterator_failure %d\n",efv.narrow_r(*ef,empty,true)); delete ef;
  const int three[]={0,1,4,5,20,21}; S* ap=new S(set(two,2)); Int::IntView av(ap->x); R ai{three,3}; auto m4=av.narrow_r(*ap,ai,true); std::printf("append %d %u %u\n",m4,ranges(ap->x),ap->x.size()); delete ap;
  const int split8[]={0,1,4,5,20,21,24,25,40,41,44,45,60,61,64,65}; S* rs=new S(set(four,4)); Int::IntView rv(rs->x); R ri{split8,8}; auto m5=rv.inter_r(*rs,ri,false); std::printf("rescue %d %u %u\n",m5,ranges(rs->x),rs->x.size()); delete rs;
  for(int i=0;i<20;i++){S* z=new S(set(two,2));delete z;}
}
```

## Sampling limits and downstream-limited findings

- Counts are exhaustive for these six completed, deterministic, single-threaded
  searches, but instrumentation makes them diagnostic rather than timing data.
- Lifetimes are tell-count buckets, not elapsed time. Position counts cover
  changed scalar `nq`; iterator position histories were not collected.
- Metadata query demand was not measured. Cardinality metadata is already
  settled, and span/shape/lifetime evidence is sufficient to decide whether to
  prototype bitmap, inline-pair, or clone-headroom variants.
- One-word bitmap eligibility is universal in these two models, but no
  conversion, extraction, iteration, or mixed-model cost was measured.
- Inline two-pair storage has meaningful reach: one/two-range calls are 69-77%
  in Alpha and about 59-60% in black-hole; 2->3 transitions allocate 96.6-99.2%
  in Alpha and 78.2-83.1% in black-hole.
- One-spare-pair clone headroom has meaningful reach: first clone growth
  allocates 99.7-100% in Alpha and 83.7-91.9% in black-hole.
- Packed front movement remains an expensive large-domain control; the small
  selected models do not erase that cost.
- No cache-miss claim, x86-64 claim, timing acceptance result, query-demand
  conclusion, or full-matrix generalization is made.
