# Width-specialized integer variables: current reassessment

## Recommendation

Width-specialized integer variables are **deferred**. The allocator-rounded
memory result is positive, but the current evidence does not bound the API,
arithmetic, code-size, build-time, or propagator-instantiation costs, which is
the task's explicit condition for deferral.

The accepted compact shapes clear the task's 25% allocator-rounded threshold
for both 16-bit and 8-bit endpoint pairs, in working spaces and exact-live
clones. That evidence could motivate a separately approved narrow tracer-bullet
investigation which keeps the existing 32-bit implementation unchanged and
tests whether a static narrow type can avoid a tax on ordinary `IntVar` objects
and hot paths.

Deferral does not approve an investigation, implementation, task bundle, shared
abstraction, public API, supported widths, arithmetic policy, build policy, or
pull-request placement. Those costs are not bounded by the memory arithmetic
and must be measured before any production design is chosen.

## Evidence

### Accepted representation and shapes

Current `IntVarImp` is a 64-byte object on the accepted Apple Clang 21,
Darwin 25.6 arm64 build. It stores authoritative 32-bit bounds inline. Bounds mode has a null
pair pointer and no auxiliary allocation. Sparse mode stores complete canonical
`RangePair { int min; int max; }` values in one space-owned array, with explicit
live count and capacity. The accepted working policy starts at two pairs and
grows by 1.5 times rounded up; cloning copies live pairs into independent,
exact-live storage.

The retained compact measurements use these two representative sparse shapes:

| Shape | Working live/capacity | Clone live/capacity |
| --- | ---: | ---: |
| Medium | 6 / 8 | 6 / 6 |
| Highly fragmented | 64 / 93 | 64 / 64 |

The distinction matters: working-space storage is calculated from capacity,
while clone storage is calculated from live count. Narrower endpoints do not
alter the accepted capacity or clone policy in this projection.

### Allocator-rounded projection

`Space::alloc<T>(n)` requests `sizeof(T) * n` bytes through `Space::ralloc`.
The current `MemoryManager::alloc` rounds each request independently to
`GECODE_MEMORY_ALIGNMENT`, which defaults to 8 bytes. For endpoint width `w`,
the projected pair size is `2w`, and the reserved bytes for one pair buffer are:

```text
round8(count * 2w) = (count * 2w + 7) & ~7
```

Applying that formula to working capacity and clone live count gives:

| Endpoint width | Pair size | Working medium / fragmented | Clone medium / fragmented |
| --- | ---: | ---: | ---: |
| 32-bit | 8 B | 64 / 744 B | 48 / 512 B |
| 16-bit | 4 B | 32 / 376 B | 24 / 256 B |
| 8-bit | 2 B | 16 / 192 B | 16 / 128 B |

A disposable probe with the checkout's current Apple Clang reported an
8-byte pointer and pair size/alignment values of 8/4, 4/2, and 2/1 bytes for
two `int32_t`, `int16_t`, and `int8_t` endpoints respectively. The accepted
instrumented build supplied the separate 64-byte concrete `IntVarImp` layout.

Relative to the accepted 32-bit pair buffer, 16-bit storage saves 50% for the
medium working shape, about 49.5% for the fragmented working shape, 50% for
the medium clone, and 50% for the fragmented clone. The corresponding 8-bit
savings are 75%, about 74.2%, about 66.7%, and 75%. Every required row exceeds
25%, even after the small medium-clone request rounds from 12 to 16 bytes.

These figures cover allocator-reserved pair-buffer bytes on the current
8-byte-aligned configuration. They do not predict whole-model RSS, allocator
high-water after repeated growth, clone time, or the fraction of variables that
become sparse. Other platforms or a non-default `GECODE_MEMORY_ALIGNMENT` need
their own calculation and measurement.

## Current source audit

- `IntVarImp` and its pair iterators are concrete, 32-bit classes. The inline
  bounds, cached cardinality, public query and tell signatures, deltas, and
  private pair representation all use `int` or `unsigned int`; width
  specialization is not a local typedef change.
- `IntVarImpConf` owns one integer event lattice, modification-event-delta
  field, and clone-list slot (`idx_c == 0`, `idx_d == -1`). Endpoint width does
  not itself require another event family or kernel slot. Whether heterogeneous
  implementations can safely share the clone list remains a prototype question,
  not a proven current invariant.
- `IntView`, derived integer views, public `IntVar` handles, `IntVarRanges`, and
  `IntVarValues` expose the current concrete implementation and `int` values.
  Pointer-based range iteration makes narrow storage attractive, but public
  iterator and view types would need an explicit static-width design.
- Integer branchers and choices are built around `IntView` and `int`. Choice
  archives serialize integer minima and selected values through the existing
  integer archive operators. A narrow-only slice could plausibly reuse promoted
  `int` choice values; wider-than-32-bit variables would require a separate
  archive and arithmetic audit.
- Search cloning and recomputation operate through `Space::clone`, typed handle
  updates, branch choices, and commit replay. The accepted exact-live clone
  policy is already explicit in `IntVarImp`'s copy constructor. Width savings
  therefore apply to stored clones, but do not by themselves establish runtime
  benefit under full-copy, default, and recomputation-heavy search.
- The integer library has a broad compiled source surface. CMake lists sources
  explicitly in `cmake/GecodeSources.cmake`, and the Autotools inventory does
  likewise. Adding concrete widths or templated propagator families can grow
  build time, library text, exported symbols, diagnostics, and maintenance even
  without changing default-variable runtime state.

## Invalidated assumptions in the old proposal

- The compact prerequisite is no longer the older `5f762444eb` prototype. The
  accepted implementation uses a null pointer in bounds mode, starts sparse
  capacity at two rather than four, and has direct alias-safe scalar and
  iterator tells.
- Exact-live cloning is not a proposed default awaiting validation. It is the
  measured accepted clone policy, distinct from 1.5-times working growth.
- A trait-based rewrite of the current 32-bit implementation is not a harmless
  first step. Pre-templating accepted code would add risk before a narrow type
  proves that its API, runtime, and library costs are worthwhile.
- Sharing `IntVarImpConf` and its clone slot is plausible but not sufficient to
  prove that a heterogeneous clone list works with concrete copy entry points,
  subscriptions, forwarding, and clone-failure recovery.
- The earlier four-width family, automatic model-interface selection,
  cross-width widening rules, always-built policy, `IntVar` alias change, and
  `IntVar64`/128-bit arithmetic plan are unapproved speculative scope.
- Endpoint ratios alone are not memory results. Capacity and per-allocation
  rounding must be included, and whole-model benefit depends on sparse-domain
  incidence and search restoration behavior.

## Ideas that remain useful

- Contiguous endpoint-only pairs are the enabling representation: unlike linked
  nodes, narrowing endpoints can reduce most bytes in each sparse entry.
- Static concrete handles and views could avoid runtime width tags and preserve
  the ordinary 32-bit `IntVar` path. This is the right direction to test before
  considering shared implementation machinery.
- Integer modification events describe domain changes rather than endpoint
  width, so reusing the event semantics is a reasonable prototype goal.
- Stored endpoint width must remain separate from arithmetic and public-value
  width. Promotion before arithmetic, exact cardinality, limits, deltas,
  branching values, and archive formats all require an explicit audit.
- A narrow tracer bullet should measure pair bytes, object layout, clone time,
  propagation/search runtime, text size, clean and incremental build time, and
  exported surface before broader constraint coverage is discussed.

## Possible fresh-investigation boundary

A separately approved investigation, if pursued, should begin without changing
the accepted 32-bit implementation. It should test the smallest static narrow slice that can
answer the remaining questions: one concrete narrow variable implementation,
typed handle/view/iterators, construction and domain updates, cloning and
recomputation, branching/archive behavior, and a small homogeneous constraint
path. It must report default-`IntVar` object and hot-path neutrality as well as
memory, runtime, build, and text-size costs.

The investigation should stop rather than generalize if it needs runtime width
tags, new kernel slots, a larger ordinary `IntVarImp`, or speculative conversion
of unrelated propagators. Wider-than-32-bit variables are a separate problem:
their arithmetic and serialization requirements must not be used to shape the
first narrow experiment.
