# compact-038 investigation: movable live window

## Decision

Reject the movable-live-window variant without prototyping it. Retain the
current packed pair buffer in production.

The retained model histories put a small ceiling on the benefit. Front-position
scalar `nq` calls account for 12.73--20.13% of changed `nq` calls in Alpha and
19.24--24.52% in reified black-hole, but only 5.24--6.11% and 2.40--3.94% of all
tells, respectively. These front counts overstate movement opportunity because
the instrumentation classifies a changed `nq` as front whenever the domain
minimum changes; this includes an endpoint trim, which changes `_pairs[0].min`
without moving any survivor. The retained counts are call-weighted and exclude
iterator writers and unsuccessful/no-op scalar calls
(`.zdev/compact/background/compact-033-measurement-report.md:22-63`; classification
definition in `.zdev/compact/background/compact-033-instrumentation.patch:125-140`).

More directly, the matched-history movement counters give an all-movement
ceiling of 0.045--0.056 moved pairs per tell in Alpha and 0.216--0.384 in
reified black-hole. A head offset could remove only a strict subset of that
traffic. It would add head-aware indexing and ownership rules to every sparse
access, iterator, query, tell, writer, growth, contraction, adoption, and clone
path. That trade is not justified. Two recent ABI-neutral extra representation
modes reinforce the risk: compact-036 regressed every one of 27 reified
black-hole instruction pairs by 0.879--1.206%, and compact-037 regressed the same
model by 13.986--17.119% retired instructions
(`.zdev/compact/background/compact-036-investigation-report.md:3-22`;
`.zdev/compact/background/compact-037-investigation-report.md:222-250`).

This investigation used immutable task snapshot `W18360d32c212bbda` at clean,
safe HEAD `55095d546d0438e0e09dc4ac56021ab4ed2dc8e8`. It changes no production
source, maintained test, or `.zdev` file.

## Measured relevance

The source values are the compact-033 total tell, changed `nq`, and front
position tables (`compact-033-measurement-report.md:26-33,39-63`). Division gives:

| Model | Restoration | Front `nq` | Changed `nq` | All tells | Front / changed `nq` | Front / all tells |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 5,206 | 25,866 | 89,810 | 20.13% | 5.80% |
| Alpha | 8/2 | 6,543 | 42,556 | 124,961 | 15.38% | 5.24% |
| Alpha | 32/33 | 22,126 | 173,768 | 361,933 | 12.73% | 6.11% |
| Reified black-hole | 1/1 | 5,327 | 21,723 | 220,230 | 24.52% | 2.42% |
| Reified black-hole | 8/2 | 7,944 | 33,403 | 330,481 | 23.78% | 2.40% |
| Reified black-hole | 32/33 | 39,521 | 205,449 | 1,003,753 | 19.24% | 3.94% |

The classification is an upper bound on candidate calls, not on moved pairs.
Current `nq_full` handles the first and last ranges without search. Removing the
minimum of a non-singleton first range only increments that range's minimum;
only deleting a singleton moves the following suffix
(`gecode/int/var-imp/int.cpp:482-520`). Internal mutation dominates the same
histories (`compact-033-measurement-report.md:39-51`) and a head would not make
arbitrary middle deletion constant-time.

Compact-036 counted bytes passed to every instrumented explicit `memmove`, not
just front cuts (`compact-036-investigation-report.md:176-186`). Dividing its
matched model totals by the 8-byte `RangePair` size and then by total tells gives:

| Model | Restoration | All moved bytes | All moved pairs | Moved pairs / tell |
| --- | ---: | ---: | ---: | ---: |
| Alpha | 1/1 | 32,512 | 4,064 | 0.045 |
| Alpha | 8/2 | 55,568 | 6,946 | 0.056 |
| Alpha | 32/33 | 130,296 | 16,287 | 0.045 |
| Reified black-hole | 1/1 | 380,528 | 47,566 | 0.216 |
| Reified black-hole | 8/2 | 588,608 | 73,576 | 0.223 |
| Reified black-hole | 32/33 | 3,085,344 | 385,668 | 0.384 |

The raw totals appear at
`.zdev/compact/background/compact-036-investigation-report.md:757-819`.
They include the movement categories a head cannot remove: middle `nq`
deletion and insertion shift following ranges (`int.cpp:502-506,522-545`) and
iterator-writer movement of an untouched suffix (`int.hpp:874-899`). They also
include prefix-removal movement in `gq_full` (`int.cpp:410-427`). Therefore the
table is a conservative ceiling on all measured explicit movement; removable
front movement is necessarily smaller. The counters do not attribute movement
by operation, so they cannot support a more favorable estimate.

## What a head offset would and would not remove

The general `gq_full` path currently performs three distinct jobs:

1. It locates the first surviving range by advancing `first`.
2. The same traversal sums each discarded range's width and accounts for the
   trimmed part of the surviving range.
3. It moves the surviving suffix to slot zero.

The first two jobs are at `gecode/int/var-imp/int.cpp:410-422`; the `memmove` is
at `int.cpp:423-425`. A live-window head removes only the third job. It neither
finds the surviving range nor computes the exact cardinality decrement. The
one- and two-survivor shortcuts already avoid a general suffix move and avoid
scanning discarded widths (`int.cpp:386-408`).

For a synthetic domain of `R` singleton ranges, repeatedly deleting the first
singleton makes the packed array move

```text
(R-1) + (R-2) + ... + 2 = R(R-1)/2 - 1 = Theta(R^2)
```

pairs before the final two-range collapse. This is 2,015 pairs for `R=64` and
130,815 for `R=512`. A head-aware window reduces survivor movement in that pure
history to geometric contraction/rebase copies, hence `O(R)`, while leaving any
lookup and discarded-width accounting unchanged. The adverse scaling is real:
retained controls found the 64-range first-singleton deletion about 2.85 times
XOR instructions and the 512-range drop-first case 9.93 times XOR
(`.zdev/compact/tasks/031-investigate-and-reduce-sparse-movement-and-first-growth-cost.md:18-28`;
`.zdev/compact/background/compact-033-measurement-report.md:148-154`). Those are
synthetic shape controls, not evidence that model histories pay the cumulative
quadratic cost. The measured model ceiling above establishes relevance, and it
is too small to pass the prototype gate.

## Considered head-aware design

The following rules describe the rejected design; they are not production
requirements or evidence that the compiler preserves the present object layout.

- `_pairs` remains the allocation base and the only pointer passed to
  `Space::free`. Sparse live data begins at `_pairs + head`. The live count stays
  `_range_count`; tail capacity is `_capacity - head - _range_count`.
- `pairs()`, forward and backward iteration, binary searches, membership,
  median, regrets, invariant checks, scalar tells, and iterator writers index
  from the live beginning. Today `pairs()` returns the allocation base and both
  iterators derive their cursors from it (`gecode/int/var-imp/int.hpp:95-108,
  333-404`), while the field contract stores only base, count, capacity, and
  size (`gecode/int/var-imp.hpp:105-145`).
- Front deletion advances `head`; it never changes the allocation base.
  Appending first consumes tail space. If tail space is insufficient but total
  slack (`head + tail capacity`) can satisfy the request, one overlap-safe
  rebase moves the live pairs to slot zero and resets `head`. Otherwise growth
  follows the existing 1.5-times policy and copies only the live window into a
  new allocation at head zero. The current policy is defined at
  `gecode/int/var-imp/int.cpp:42-73`, and allocation replacement currently
  copies exactly its initialized prefix before freeing the base
  (`gecode/int/var-imp/int.hpp:67-81`).
- Contraction allocates the existing policy-sized capacity,
  `max(2, ceil(1.5 * live_count))`, copies only live pairs, frees the old base,
  and resets `head` to zero. The current below-25%-occupancy gate and copy path
  are at `int.cpp:76-95`.
- Collapse to one range copies that live pair into inline `dom`, frees the
  allocation base with its full allocation capacity, clears base/capacity/head,
  and restores bounds mode. Current collapse and interval replacement follow
  this ownership pattern (`int.cpp:97-105,191-211,274-291`).
- Exact-live clones allocate `_range_count` pairs, copy only the source live
  window, and set clone head to zero. The current clone already allocates exact
  live capacity and copies each live pair (`int.cpp:562-577`).
- An adopted result publishes its allocation base, capacity, and zero head.
  It never publishes an interior pointer. Current adoption frees the old base
  and transfers the result allocation directly (`int.cpp:217-246`).
- Alias-safe writers define unread source from the old live window. They retain
  the current bounded two-pair rescue and detach rule, keep the old allocation
  readable until its unread window is consumed, and count every rebase, growth,
  contraction, or rescue copy. Current intersection and subtraction writers
  document and implement that ownership boundary
  (`gecode/int/var-imp/int.hpp:633-680,787-825`).

These rules preserve an ordered contiguous live sequence. They do not speed an
arbitrary middle delete, authorize gaps or unordered storage, or establish a
four-byte metadata fit. No compiler-layout claim is made because the measured
gate rejected the variant before a layout probe.

## Reproduction and validation disposition

The retained arithmetic can be recomputed without rebuilding Gecode:

```sh
test "$(git rev-parse HEAD)" = 55095d546d0438e0e09dc4ac56021ab4ed2dc8e8
test -z "$(git status --porcelain)"

awk 'BEGIN {
  row("Alpha","1/1",5206,25866,89810,32512)
  row("Alpha","8/2",6543,42556,124961,55568)
  row("Alpha","32/33",22126,173768,361933,130296)
  row("black-hole","1/1",5327,21723,220230,380528)
  row("black-hole","8/2",7944,33403,330481,588608)
  row("black-hole","32/33",39521,205449,1003753,3085344)
}
function row(m,s,f,n,t,b) {
  printf "%s %s front/changed=%.2f%% front/all=%.2f%% pairs=%d pairs/tell=%.3f\n",
         m,s,100*f/n,100*f/t,b/8,(b/8)/t
}'

git diff --check
git status --short
```

The expected percentages are 12.73--20.13% of changed `nq` and 5.24--6.11%
of all tells for Alpha, and 19.24--24.52% and 2.40--3.94% for reified
black-hole. The expected moved-pair totals are 4,064/6,946/16,287 and
47,566/73,576/385,668, or 0.045--0.056 and 0.216--0.384 pairs per tell.

Semantic, fault, sanitizer, model-candidate, and compiler-layout runs are
intentionally inapplicable: the measured gate rejected the variant before any
prototype. Current tests were inspected for the existing public query, scalar,
clone, iterator-order/delta, sparse-order, and pair-buffer fault coverage in
`test/int/basic.cpp:75-242,315-695`, `test/int/dom.cpp:225-274`, and
`test/fault.cpp:460-510,1237-1256`; no maintained test is needed for a rejected
design. After retention, the coordinator should index this report from
`.zdev/compact/brief.md`, then require `git diff --check` and a final diff
containing only the report and that brief index.
