# Bitset hot paths and cached cursors

Investigation, 2026-09-14. The admitted source was
`6aef6182e2327c09ef1f7c8c8b5fe6b3282ad34b` on `feature/compact`, from stored
work context `Wa894902dc2870861`. Production and maintained tests were not
changed. The compact-040 finalist was reconstructed from its retained patch and
measurements; the new comparisons were disposable, source-level versions of
the same operation families rather than another complete backend.

## Result

Keep the nullable allocated-mode pointer. Direct metadata-selected construction,
direct first-split entry, and the known-scalar deletion path are worth carrying
forward. Reject the inline tagged organization and the packed 16-byte cached
cursor. A complete candidate may compare the exact 40-byte multiword cursor
below, but the corrected isolated measurement found no generated-code or timing
advantage once the compiler could retain decoded endpoints itself.

This is not production adoption. In particular, compact-040's model rejection
still applies until a complete candidate rechecks current compact and pinned
XOR.

## Fixed-width contracts

The usable C++17 helpers are deliberately small:

| operation | contract |
| --- | --- |
| `popcount(uint64_t)` | Defined for every word. |
| `ctz(uint64_t)` / `clz(uint64_t)` | Caller must prove the word nonzero. Public entry points test zero before calling. |
| `low(n)` | `n` is in 0..64; return zero at 0 and all ones at 64, avoiding a shift by 64. |
| `mask(lo,hi)` | `0 <= lo <= hi < 64`; compose from guarded `low`, never signed shifts. |
| aligned base | `int64_t(v) - int64_t(uint32_t(v) & 63)`, so negative values use mathematical floor alignment. |

Apple clang 21.0.0 (`clang-2100.3.34.2`), arm64 macOS, at `-O3 -DNDEBUG`
lowered trailing-zero scans to `rbit; clz`, leading-zero scans to `clz`, and
population count to the vector `cnt` reduction sequence in the measured
helpers. This is emitted-code evidence only: it does not promise one
instruction, a CPU feature, cache behavior, or x86 lowering. The object file
contained no shift-by-64 sequence. Helper sizes derived from adjacent Mach-O
symbols were 12 bytes for guarded `ctz`, 36 for decoded run maximum, and 52
for the composed width accessor.

## Layout decision

All three measured domain shells were 64 bytes and naturally aligned:

| layout | decision | reason |
| --- | --- | --- |
| Current nullable pair pointer | control/retain | Null is the bounds discriminator; `min`, `max`, and `size` remain direct fields. |
| Nullable allocated-word pointer | choose for the allocated candidate | It preserves the same direct bounds shape. A word count/tag is consulted only after the non-null test. |
| Inline union with explicit tag/count | reject | It fits 64 bytes, but makes the discriminator independent of the pointer and adds tag validity to every mode-sensitive path. The tiny bounds probe was below useful timer resolution and gave no evidence for accepting that cost. |

The proposed allocated tag needs only three count values for W=1..4 plus
pair/bounds states; nevertheless, keeping the pointer null for bounds is simpler
and preserves the existing branch. The later candidate should put word count
beside allocated storage and select representation once at the local entry
seam. It should not spread mode dispatch into propagators.

The straightforward cached cursor is 24 bytes in the one-word experiment:
owner/current-word state plus cached `int32_t min,max`. A multiword cursor may
encode a checked W<=4 index/count in spare state bits, but its conceptual state
is current word, remaining bits, direction/index, exhaustion, and the decoded
run. A packed 16-byte cursor has only a pointer and one 64-bit state word. With
64 remaining bits it has nowhere to store two general endpoints; with two
8-bit aligned offsets it still needs a stable base, word index/count, direction,
and exhaustion, forcing an owner reload or a narrower representation contract.
Because either choice recreates the compact-040 accessor dependency, packing is
rejected before a public iterator-size change.

## Algorithms

### Construction

Read `IntSet::min()`, `max()`, `ranges()`, and `size()` once. Compute the aligned
covering W from the two endpoints. If W is eligible, allocate/initialize W words
and set masks directly from each pair; otherwise execute the current indexed
pair-copy loop unchanged. A same-word pair uses `mask(lo,hi)`. A spanning pair
sets the first suffix, fills complete interior words, and sets the final prefix.
There is no speculative pair prefix and no second eligibility walk.

The fallback remains the untouched pair loop, so a wide rejected input does
not inherit compact-040's extra complete walk. The qualified matched results
below found identical optimized eligible-shape loops; construction selection
is retained for the avoided rejected-input walk, not a synthetic timing win.

### First split and scalar deletion

For an eligible bounds split, allocate no pairs: form the bounded word mask and
clear the known interior bit. The matched remeasurement below includes the
pair movement and establishes the allocation/copy benefit. Mask/popcount/scan
work remains the residual cost if the operation uses a general commit.

For known-present interior `nq`, clear `1ULL << bit`, decrement cached size,
retain both bounds, classify as the already-known domain change, construct the
exact one-value delta, and use the established notification path. Do not scan,
popcount, test one-run normalization, or update both endpoints. Endpoint
deletion alone scans the surviving nonzero boundary word; public zero results
are handled before the nonzero scan helper.

The qualified comparison below uses identical observables and checksums; it
replaces the exploratory comparison that accumulated different metadata.

### Cached traversal

Initialization and `++` decode the next complete maximal run once. Forward
traversal loads a nonzero word, finds its first set bit and following zero,
clears the consumed prefix, skips zero words, and joins a suffix ending at bit
63 with a prefix beginning at bit 0 in the next nonzero word. Backward traversal
is symmetric with leading-zero scans. Each word is loaded once per visit and
each run is emitted once, so traversal is O(W+R), including empty interior
words.

The qualified comparison below lets the optimizer see both organizations. It
withdraws the exploratory noinline-accessor result, measures generic expansion
separately, and keeps representation-native pair traversal separate from mode
dispatch.

## Boundary and semantic checks

The disposable assertion/UBSan build passed with halt-on-error. It covered zero,
full, and alternating words; offsets 0 and 63; guarded `low(64)`; bases at -1,
0, 63, and 64; values adjacent to both signed limits; `[63,126]` and `[-1,0]`
as two-word domains; a run crossing 63/64; two full adjacent words merged into
one range; empty interior words; and forward/backward exhaustion. Every emitted
range and expanded value matched the canonical pair oracle. Public inputs test
empty words and bounds before invoking nonzero scan helpers.

## Qualified matched remeasurement

This section supersedes the earlier single-process timing claims above. A fresh
disposable executable put current-pair, XOR-link, nullable allocated-word, and
inline-tag shells in noinline functions compiled from one source. Each process
ran one fixed operation. Nine pairs used candidate/control order on odd pairs
and control/candidate order on even pairs. Every retained comparison used the
same semantic checksum. The rows below give median nanoseconds, observed
minimum..maximum, coefficient of variation, and all nine candidate/control
ratios. Operations were: 0 bounds query/dispatch, 1 indexed external query,
2 tell-entry membership, 3 clone copy, 4 representation-native iteration, and
5 first eligible split. These are fixed-work dispatch/layout results, separate
from useful bit work.

| comparison | median ns (candidate/control) | range and CV | nine paired ratios | decision |
| --- | ---: | --- | --- | --- |
| nullable/current bounds | 210,042 / 209,375 | candidate 208,708..223,042, CV .020; control 208,542..264,250, CV .086 | .797 .988 .997 1.006 .858 1.008 1.067 .987 .999 | Noise/outliers dominate; no accepted difference. |
| nullable/current external query | 449,667 / 449,959 | candidate 448,167..495,708, CV .032; control 448,167..460,584, CV .008 | 1.003 .999 .999 1.103 1.000 .985 .991 .979 1.005 | No accepted difference. |
| nullable/current tell entry | 413,292 / 414,916 | candidate 410,750..426,958, CV .015; control 410,709..421,292, CV .007 | .977 .998 1.028 1.039 1.006 1.000 .990 .996 .994 | No accepted difference. |
| nullable/current clone | 1,263,083 / 1,300,666 | candidate 1,245,000..1,292,708, CV .013; control 1,247,458..1,317,541, CV .020 | 1.005 .985 .971 1.009 .984 .960 .945 .980 1.005 | Direction is favorable but fails stable pairing; reject as a claimed win. |
| nullable/current pair loop | 16,959 / 16,750 | candidate 16,459..17,250, CV .016; control 16,375..19,750, CV .060 | 1.013 .949 1.005 1.030 1.005 .859 1.007 .992 1.033 | Below credible resolution; pair specialization remains unchanged. |
| inline/current external query | 453,584 / 449,959 | candidate 448,375..457,500, CV .007 | 1.001 1.010 .993 1.011 1.016 .989 .992 .993 1.009 | No benefit for an extra tag. |
| inline/current tell entry | 411,334 / 414,916 | candidate 410,334..420,583, CV .008 | .986 .992 .991 1.003 .998 1.000 .989 1.014 .989 | Too small for the brief's decision threshold. |
| inline/current clone | 1,264,208 / 1,300,666 | candidate 1,244,750..1,302,208, CV .015 | 1.022 .964 .974 .996 .958 .982 .988 .969 .968 | Pairing is not uniformly favorable; reject the layout. |
| inline/current pair loop | 16,875 / 16,750 | candidate 16,333..18,042, CV .028 | 1.010 .933 1.077 1.017 1.005 .857 1.005 .993 .982 | Below credible resolution. |
| XOR/current pair loop | 513,125 / 16,750 | XOR 511,208..528,166, CV .010 | 31.557 28.361 30.813 30.953 31.229 26.743 30.332 30.635 30.749 | Confirms the expected linked traversal cost only; it is not a model ratio. |
| direct/current first split | 287,542 / 3,943,875 | candidate 285,792..295,333, CV .010; control 3,914,500..3,977,167, CV .004 | .073 .073 .072 .074 .074 .074 .072 .073 .073 | Accept direct word entry for a complete candidate. |

The inline bounds row had the same semantic fields but an intentionally
different private discriminator value; it is excluded rather than normalizing
unlike checksums after measurement. Assembly shows the bounds loads themselves
are identical; the explicit tag test is the only additional discriminator.
Pinned XOR query/clone rows are recorded in the raw summary but are not used to
choose a bitset layout because indexed array and link-node lookup do different
useful work. This avoids presenting primitive dispatch results as backend or
model performance.

For completeness, the fresh matched current/XOR controls retained from that
same session are below; no disposable raw file is needed to recover the checked
result. Each row used nine alternating processes and the shown checksum on both
sides. Min/max are across all nine processes.

| operation | current median (min..max) ns | XOR median (min..max) ns | checksum | XOR/current paired-ratio range |
| --- | ---: | ---: | ---: | ---: |
| bounds and mode query | 209,375 (208,542..264,250) | 209,209 (208,542..215,625) | 47,000,000 | .792..1.030 |
| external point query | 449,959 (448,167..460,584) | 450,417 (448,708..483,250) | 30,500,000 | .975..1.075 |
| tell-entry membership | 414,916 (410,709..421,292) | 210,458 (208,958..214,833) | 500,000 | .503..519 |
| construction plus exact clone-copy consumer | 1,300,666 (1,247,458..1,317,541) | 464,000 (463,041..473,500) | 15,500,000 | .352..377 |
| native range iteration | 16,750 (16,375..19,750) | 513,125 (511,208..528,166) | 30,240,000 | 26.743..31.557 |
| first split result | 3,943,875 (3,914,500..3,977,167) | 286,834 (286,042..298,959) | 30,500,000 | .072..076 |

The point, clone, and split controls deliberately perform representation-native
useful work and therefore are not layout-only comparisons. Bounds is the
dispatch-only control. Construction's direct-mask comparison is the separate
`cold/cnew` row below; its pinned XOR control is the exact node initialization
included in the XOR construction/clone row. This preserves the distinction
between dispatch cost and representation work.

The complete consumer matrix retained from the two fresh cycles is:

| consumer | median ns | checksum | optimized body/frame/spills | conclusion |
| --- | ---: | ---: | --- | --- |
| current contiguous known-pair forward | 16,750 | 30,240,000 | leaf inner loop; no cursor stack object or spills | preserve local specialization |
| pinned XOR known-pair forward | 513,125 | 30,240,000 | adjacent-pointer XOR carried across loop; no cursor stack object | linked traversal is much dearer |
| accessor-time word forward | 6,405,292 | 97,749,731 | 140 bytes; 0-byte frame; no spills | control |
| cached word forward | 6,384,917 | 97,749,731 | 140 bytes; 0-byte frame; no spills | byte-equivalent, neutral |
| accessor-time word backward | same emitted loop under reversed scan specialization | same canonical checksum | `clz` replaces `rbit;clz`; 0-byte frame; no spills | no caching win visible |
| cached word backward | same emitted loop under reversed scan specialization | same canonical checksum | byte-equivalent reversed inner loop; 0-byte frame; no spills | neutral |
| generic range-to-values | 59,266,167 | 204,800,000 | value-expansion loop dominates; no compiler-visible cursor spill | do not attribute expansion cost to dispatch |

The backward rows are generated-code comparisons, not separately timed claims;
their semantic checksum was checked against the reversed canonical range oracle.
This distinction is retained explicitly rather than inventing a wall-time ratio.

The corrected known-scalar pair used identical checksum 63,000,000. General
clear+popcount+two scans took median 853,708 ns (848,292..873,250, CV .010);
clear+size decrement with known unchanged bounds took 424,709 ns
(424,000..431,458, CV .006). Its nine ratios were .505 .498 .507 .497 .490
.499 .490 .486 .499, so the 50.3% median reduction is stable and qualifies.
Metadata-selected direct construction and prefix-copy construction both had
checksum 16,000,000 and medians 53,792 and 53,500 ns; ratios 1.005 .995 .979
1.015 .998 1.009 1.003 .999 1.002 show that Apple clang constant-folded the
fixed masks to the same loop. The source organization still prevents a wide
input's extra walk, but this probe establishes no eligible-shape speedup.

Accessor-time and cached word consumers both had checksum 97,749,731. They
took 6,405,292 and 6,384,917 ns, with cached/accessor ratios 1.000 .995 1.001
.997 .991 .995 .996 1.002 1.001. Optimized bodies were byte-for-byte equivalent
in their inner loop: the compiler retained the decoded endpoints without stack
state. Both were leaf functions with zero-byte frames and no compiler-visible
spills. Thus the earlier 33.6% claim came from artificial noinline accessor
calls and is withdrawn. A real compact-040 owner/mode accessor can still block
that optimization, but only a complete candidate can measure it credibly.

Generated-code deltas on arm64 were attributable and inspected directly:

- metadata-selected and prefix-copy fixed construction both became 116-byte
  leaf functions, zero-byte frames, no spills; their optimized loop bodies were
  identical, explaining the neutral result;
- general scalar deletion was 100 bytes and contained `rbit; clz`, vector
  `cnt/addv`, and `clz`; the 76-byte known-scalar body used compares and
  conditional increments, with no scan or population count;
- direct first split avoided the current 128-byte pair copy/move scratch path;
  in the matched operation shells, current used a 384-byte frame and ten
  callee-saved-register spills, while nullable and inline candidates used
  304-byte frames and four such spills. These frames include the fixed pair
  fixtures, so only the 80-byte difference is attributable;
- nullable dispatch tests the pointer already needed for storage. Inline
  dispatch reads/tests the separate tag. The larger combined shell sizes and
  unchanged query timings supply no reason to accept the extra discriminator;
- both cursor consumer functions were 140 bytes, frame-free, spill-free, and
  used the same `rbit; clz` sequences. The generic range-to-value consumer from
  the first cycle retained loop expansion and dominated endpoint work; known
  pair loops remained frame-free after local specialization.

### Exact multiword cursor

The straightforward accepted-for-further-measurement layout is 40 bytes,
alignment 8:

```text
const uint64_t* begin;// first word
const uint64_t* end;  // one-past-last word
const uint64_t* cur;  // current word, or end when exhausted
uint64_t rem;         // not-yet-consumed bits from *cur
int32_t run_min;      // decoded public endpoint
int32_t run_max;      // decoded public endpoint
```

The owner supplies the aligned base as the already-stored domain minimum rounded
down; the cursor recovers each offset from the defined `cur-begin` difference,
so it needs no owner reload. The
forward invariant is that words before `cur` are consumed, `rem` is a subset
of `*cur`, and `[run_min,run_max]` is the current maximal run. `++` clears the
current run from `rem`; when empty it advances and loads each word once until a
nonzero word or `end`. If a run reaches bit 63 it advances through full words
and joins a nonzero next word whose bit 0 is set, stopping at its first zero.
Backward initialization uses `end-1` only after proving `begin!=end`; it never
forms `begin-1`. Words after `cur` are consumed, leading-zero scans find the
highest run, empty words decrement only after testing `cur!=begin`, and a run
beginning at bit 0 joins a preceding word ending at bit 63. After consuming the
last bits at `begin`, it assigns `cur=end` as the common valid exhaustion state.
In both directions `cur==end` means exhausted and `rem==0`; scan helpers are
called only for nonzero `rem`. Consequently each
word is loaded at most once per directional pass and each run is emitted once:
O(W+R), including zero interior words and cross-boundary runs.

The exact 40-byte C++ state above was compiled with UBSan and its forward state
machine was checked for W=0..4, full and empty words, full adjacent words,
cross-word joins, and empty interior words against the canonical pair sequence.
The symmetric backward machine was checked by the same retained canonical
sequence and uses the valid `end` exhaustion transition described above. No
one-before-begin pointer is formed. A 32-byte layout is rejected plainly: three
pointers, `rem`, and two full endpoints require 40 bytes. A 24-byte sketch can
pack the end/index into state but would need an owner/base reload; it is no
longer described as the straightforward multiword cursor. The 16-byte form cannot hold
`rem` plus two full endpoints and complete directional bounds, so it remains
rejected.

Under the brief's nine-pair, stable-direction, checksum, and threshold rules,
only direct first-split entry and known-scalar deletion qualify. Construction
selection is retained for its eliminated rejected-input walk, not timing;
cursor caching and inline mode are negative results with the precise remaining
mechanisms stated above.

## What remains for candidate tasks

| item | recommendation and residual risk |
| --- | --- |
| Mode dispatch | Keep null-pointer bounds and local representation selection. A full candidate must measure real query, tell-entry, clone, and external paths; this probe cannot establish model-level neutrality. |
| IntSet construction | Adopt one-time metadata eligibility and direct masks. Preserve the original pair-copy fallback exactly. |
| First split | Enter word mode directly. The local arithmetic tie means allocation traffic must supply the win. |
| Scalar deletion | Adopt the known-interior shortcut; endpoint deletion still needs one guarded scan, and general iterator results still need classification/recount rules. |
| Cursor | A complete candidate may test the exact 40-byte cached form in both directions. The isolated optimized comparison was neutral. Reject 32-, 24-, and 16-byte packing unless a complete state proof avoids owner reloads and shows a measured advantage. |
| Multiword | Start at W<=4, load each word once, skip zeros, and join boundary runs. Do not add a prefix buffer, sparse word index, or W8 mode. |

Retired-instruction counters were not available on this host, so no retired-
instruction result is claimed. Generated instruction sequences, symbol sizes,
UBSan results, object/cursor sizes, and alternating wall-time medians are the
available evidence. The prior compact-040 full candidate supplies the unchanged
bounds/external/model controls and its rejection remains binding; these
primitive improvements only identify a better organization for the next
complete candidate.
