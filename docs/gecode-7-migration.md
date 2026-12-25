# Gecode 7 migration notes

Gecode 7 is a major release with source- and build-level breaking changes. This
guide summarizes how to adapt Gecode 6 code; see `changelog.in` for the full
list of changes.

## Build and toolchain requirements

- **C++23**: Gecode and code including its headers require C++23 with explicit
  object parameters (deducing `this`): GCC 14, Clang 18, AppleClang 17, or
  MSVC 19.32 (Visual Studio 2022 17.2) or newer.
- **CMake only**: Autoconf and Makefile builds are removed. See the
  [CMake build reference](cmake-build.md).
- **Qt 6**: Qt 5 support is removed; Gist and Qt-backed FlatZinc features
  require Qt 6.
- **Linking and `config.hpp`**: MSVC auto-linking
  (`gecode/support/auto-link.hpp`) and the Autoconf `PACKAGE_*` and
  `GECODE_HAS_BUILTIN_*` macros are removed. Link through `Gecode::*` CMake
  targets and check `Gecode_VERSION` or `GECODE_VERSION`.
- **32-bit x86 floats**: x87 arithmetic is no longer supported; 32-bit x86 GCC
  builds need `-msse2 -mfpmath=sse`.

## Naming and enum constants

Functions, variables, and member functions use `snake_case`, and abbreviated
enum constants use descriptive names. Strict-less relation constants use `_LT`,
while less-or-equal keeps `_LQ`. None of the old spellings have compatibility
aliases.

| Gecode 6 | Gecode 7 |
|---|---|
| `IRT_LE`, `FRT_LE`, `SRT_LE` | `IRT_LT`, `FRT_LT`, `SRT_LT` |
| `RM_NONE`, `RM_CONSTANT`, `RM_LINEAR`, `RM_LUBY`, `RM_GEOMETRIC` | `RESTART_NONE`, `RESTART_CONSTANT`, `RESTART_LINEAR`, `RESTART_LUBY`, `RESTART_GEOMETRIC` |
| `RM_PMI`, `pmi()` | `RM_RIMP`, `rimp()` |
| `TT_FIXP`, `TT_FIXS`, `TT_FIXE` | `TT_FIXED_PROCESSING`, `TT_FIXED_START`, `TT_FIXED_END` |
| `SRT_DISJ`, `SRT_CMPL` | `SRT_DISJOINT`, `SRT_COMPLEMENT` |
| `SOT_DUNION`, `SOT_INTER` | `SOT_DISJOINT_UNION`, `SOT_INTERSECTION` |
| `SM_STAT` | `SM_STATISTICS` |
| `SearchTracer::AOE` | `SearchTracer::OTHER` |
| `CPLT_ASSIGNMENT` (test) | `COMPLETE_ASSIGNMENT` |
| `MT_ANY`, `MT_NOT`, `MT_FIRST` (test) | `MATCH_ANY`, `MATCH_NOT`, `MATCH_FIRST` |
| `nooverlap`, `binpacking`, `modeventdelta` | `no_overlap`, `bin_packing`, `modevent_delta` |
| `dfsengine`, `clearall`, `arg2intvarargs` | `make_dfs_engine`, `clear_all`, `to_int_var_args` |

## Scoped enums

Existing public enums are now `enum class`, with `using enum` at their scope so
unqualified spellings such as `IRT_EQ`, `SS_FAILED`, and `IntVarBranch::SEL_RND`
still compile. Their values no longer convert implicitly to `int` or `bool`, or
mix with other enums; convert explicitly with `std::to_underlying` or
`static_cast`.

`IntPropLevel` is an `enum class` with underlying type `unsigned int` and
defines `|`, `&`, and `|=`. Test bits explicitly with
`(ipl & IPL_BASIC) != IPL_DEF`. `IPL_BITS_` is removed. For command-line
options choosing an enum value, use `Driver::EnumOption<E>` instead of casting
to `int`.

## Optimization, cloning, and downcasts

Best-solution search now ranks solutions with `Space::compare()` while
`constrain()` continues to prune search. The standard optimization base classes
(`IntMinimizeSpace`, `FloatMaximizeSpace`, and so on) implement `compare()`.
Models with a custom `constrain()` must also override `compare()`, returning
`SpaceComparison` (`Better`, `Equivalent`, `Worse`, or `Incomparable`). The
helpers `compare_int()`, `compare_float()`, and `compare_lex()` cover standard
objectives with `Sense::Minimize` or `Sense::Maximize`:

```cpp
void constrain(const Space& best) override {
    const auto& b = down_cast<const Model&>(best);
    rel(*this, cost, IRT_LT, b.cost.val());
}

SpaceComparison compare(const Space& other) const override {
    const auto& o = down_cast<const Model&>(other);
    return compare_int(cost.val(), o.cost.val(), Sense::Minimize);
}
```

`down_cast<T>` checks the type with `dynamic_cast` when assertions are enabled
and compiles to `static_cast` otherwise; use it where the dynamic type is
known, such as in `constrain()`, `compare()`, `Brancher::commit()`, and
`Propagator::advise()`.

`Space::clone()` now returns the static type of the space it is called on, so
cloning a `Model` returns `Model*` without a cast (cloning through a `Space*`
still returns `Space*`). Because `clone()` is a template with an explicit object
parameter, pointers to member to it no longer work.

## Random number generation (`Rnd`)

`Rnd` is now a splittable value type (SplitMix by default, or any engine via
`RndGenerator`) with complete state save/restore:

- The seed constructor is `explicit`: write `INT_VAL_RND(Rnd(42))` instead of
  `INT_VAL_RND(42)`, and `opt.rnd()` instead of `Rnd(opt.seed())`.
- Use `state()` and `state(text)` instead of `seed()`.
- Copying an `Rnd` no longer advances the original. Pass a distinct split to
  each consumer (for example `relax(*this, x, sx, rnd.split(sc), p)` in
  `spoke()`).
- Seeded sequences differ from Gecode 6.

## Meta-search hooks: `hub()` and `spoke()`

`master()`, `slave()`, and `MetaInfo` are replaced with no compatibility
aliases:

```cpp
// Gecode 6
bool master(const Gecode::MetaInfo& mi) override;
bool slave(const Gecode::MetaInfo& mi) override;

// Gecode 7
void hub(Gecode::HubContext& hc) override;
void spoke(Gecode::SpokeContext& sc) override;
```

RBS calls `hub()` on its hub and `spoke()` on each spoke (a clone searched for
one episode); PBS calls `hub()` once and `spoke()` on each asset's spoke.

Context accessors:

| Gecode 6 (`MetaInfo`) | Gecode 7 (`HubContext` / `SpokeContext`) |
|---|---|
| `mi.type()`: `RESTART`, `PORTFOLIO` | `engine()`: `MetaEngine::Restart`, `Portfolio` |
| `mi.reason()`: `RR_INIT` / `RR_NO` | `event()`: `MetaEvent::Start` |
| `RR_SOL`, `RR_LIM`, `RR_CMPL` | `MetaEvent::Solution`, `Limit`, `Exhausted` |
| (none) | `MetaEvent::Incomplete` (e.g., LDS at its limit) |
| `mi.restart()`, `mi.fail()` | `episode()`, `statistics().fail` |
| `mi.solution()` | check `event()` |
| `mi.last()`, `mi.nogoods()` | `last()`, `nogoods()` |
| `mi.asset()` | `asset()`, and `assets()` for the count |

`episode()` starts at zero and increments for every new spoke; it names the
ended episode in `hub()` and the starting episode in `spoke()`. `last()` is
valid only while the hook runs; clone it to keep it.

Decisions and spoke coverage replace the Boolean return values:

| Gecode 6 | Gecode 7 |
|---|---|
| `master()` returns `true` | `hc.decision(MetaDecision::Restart)` (default) |
| `master()` returns `false` | `hc.decision(MetaDecision::Continue)` (legal after `Solution` or `Limit`) |
| (none) | `hc.decision(MetaDecision::Finish)` (ends with `EndReason::Incomplete`) |
| `slave()` returns `true` | `SpokeCoverage::Full` (default) |
| `slave()` returns `false` | `sc.coverage(SpokeCoverage::Partial)` |
| (none) | `sc.coverage(SpokeCoverage::Reduced)` |

Setting `Continue` on another event throws `IllegalMetaDecision`. To prove no
further solution exists, fail the hub instead of choosing `Finish`.

Coverage tells the engine what a spoke covers of the hub's search space (the
engine trusts the declaration):

- `Full`: only branching and hub-implied constraints. Exhausting it is a proof,
  and its no-goods hold in the hub.
- `Reduced`: prunes solutions while keeping at least one (or one optimal)
  solution, such as symmetry breaking. Exhausting it is a proof, but its
  no-goods do not hold in the hub.
- `Partial`: searches a subset of the hub's space, such as LNS. Exhausting it
  is not a proof, and its no-goods do not hold in the hub.

`nogoods()` is empty unless the ended spoke was `Full`, and PBS drops an
exhausted `Partial` asset instead of ending the portfolio. Other behavioral
changes:

- RBS calls `hub()` with `MetaEvent::Start` before cloning the first spoke, and
  with `MetaEvent::Incomplete` after an incomplete episode (defaulting to
  `Finish` for `Full`/`Reduced` and `Restart` for `Partial`).
- For best-solution engines (`RBS<T, BAB>`), RBS constrains the hub before
  calling `hub()`, so overrides that skip the default `hub()` keep the bound;
  `RBS<T, DFS>` no longer calls `constrain()`.
- PBS propagates the hub (`status()`) after `hub()`, so `hub()` may post
  constraints. If the hub had branchers and a spoke has none after `spoke()`,
  PBS throws `Search::SpokeNoBrancher` instead of returning an unassigned
  solution.

`examples/qcp.cpp` shows a typical override: a PBS `spoke()` that calls the
`ModelScript` default and then posts a different branching for each asset.
The examples were rewritten in place as Model programs, so
`examples/crossword.cpp` and `examples/photo.cpp` no longer override these
hooks.

## `Cutoff::copy()`

`Search::Cutoff` adds a pure virtual `copy()` member function so each asset in
a `PBS<T, RBS>` portfolio gets its own cutoff sequence (with distinct seeds for
`Cutoff::rnd()`):

```cpp
Gecode::Search::Cutoff*
MyCutoff::copy() const {
    return new MyCutoff(*this);
}
```

Cutoffs owning child generators copy them with `copy()`.

## `end_reason()` replaces `stopped()`

`Search::Engine::stopped()`, `Search::Base<T>::stopped()`, and the experimental
`limited()` are removed. After `next()` returns `nullptr`, inspect
`end_reason()` (`Gecode::Search::EndReason`):

| Gecode 6 | Gecode 7 |
|---|---|
| `stopped()` is `true` | `end_reason() == EndReason::Limit` |
| `stopped()` is `false` after no solution | `EndReason::Exhausted` or `EndReason::Incomplete` |
| `limited()` is `true` (`AStar`, `CABS`) | `EndReason::Incomplete` |
| last `next()` returned a solution | `EndReason::NotEnded` |

Use `EndReason::Exhausted` when a proof of unsatisfiability or optimality is
required; `EndReason::Incomplete` ends without a proof (for example LDS at its
discrepancy limit) and cannot be resumed. To resume after `EndReason::Limit`,
reset or raise the stop object before calling `next()` again.

## Portfolio stop objects

`PBS` now checks its own stop object against the combined statistics of the
whole portfolio rather than per asset. Put per-asset limits in the options of
each engine builder:

```cpp
Gecode::Search::Options a, b;
a.stop = &dfs_stop;
b.stop = &lds_stop;
Gecode::SEBs sebs({Gecode::dfs<Model>(a), Gecode::lds<Model>(b)});
Gecode::PBS<Model> engine(model, sebs, portfolio_options);
```

## Other API and module changes

- **Parameter passing**: owned and reference-counted types (`IntSet`, `DFA`,
  `Rnd`, `Action`, `CHB`, `*Args`, etc.) and `FloatVal` are passed by `const&`,
  or by value and moved (so non-movable types no longer compile there).
  Propagators overriding `solution_distribution` or `domain_size_sum` must take
  their `SendMarginal` or `InDecision` parameter by `const&`.
- **Special members and operators**: copy assignment of `Home` and `Space` is
  deleted. Because range and value iterators (`IntSetRanges`, `IntVarValues`,
  etc.) now use defaulted constructors, `const IntSetRanges r;` no longer
  compiles without an initializer. Redundant `operator!=` definitions are
  removed; write `a != b` rather than `operator!=(a, b)`.
- **Heap contract**: `Heap` allocation and reallocation require positive sizes;
  use `rfree()` instead of `rrealloc(..., 0)`.
- **Float**: Gecode's native `Float::Interval` replaces the bundled Boost
  interval library. `Float::RoundingBase` and `Float::Rounding` drop the Boost
  rounding API (`RoundingControl`, `unprotected_rounding`, `get_rounding_mode`,
  etc.), and `FloatVal::FloatValImpType` is now `Float::Interval`.
- **FlatZinc**: `FlatZinc::Error` and `FlatZinc::AST::TypeError` derive from
  `std::exception`; `AST::TypeError::what()` returns `const char*`.
  `FlatZincSpace` is created by `FlatZinc::parse` and searched by `run`; its
  variable arrays (`iv`, `bv`, `sv`, `fv`), `to_*` converters, `constrain`,
  `compare`, `slave`, `print` and `shrink_arrays`, the array printing of
  `Printer`, and `BranchInformation` are removed. The constraint registry
  `gecode/flatzinc/registry.hh` is removed too: post constraints through
  [Model](model/README.md) instead.
- **FlatZinc branch plugins**: `BranchPlugin` uses interface version 2.0, and
  1.0 plugins are rejected. `branch` takes a `BranchContext&` instead of the
  `FlatZincSpace&`, and variable indexes in the call address its `ints`,
  `bools`, `sets` and `floats` arrays. Update the interface id and rebuild.
