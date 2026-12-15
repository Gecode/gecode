# Gecode model interface

A `Model` records variables, constraints, branching, output and an optional
objective as data. You build it with ordinary function calls, compile it once,
and search the spaces it creates. There is no `Space` subclass to write, and
no clone constructor, `copy()`, `constrain()` or `print()`.

```text
Model  --compile-->  CompiledModel  --root-->  ModelSpace  --search-->  solution
```

This guide follows the quickstart programs in
[examples/model](../../examples/model/). The reference documentation, built
with the `doc` target, documents every public declaration under the group
*Symbolic models*; this guide names the subgroup for each topic instead of
repeating its contracts. Writing your own compilation passes is covered
separately in [Writing compilation passes](passes.md). If you are porting a
`Space` subclass or MiniModel code, start with
[Migrating to Model](migration.md).

## A first program

[solve.cpp](../../examples/model/solve.cpp) places eight queens and prints the
first solution. It links only the model library, not the driver:

<!-- snippet: examples/model/solve.cpp -->
```cpp
#include <gecode/model.hh>
#include <iostream>

using namespace Gecode;

int
main() {
    Model model;
    IntRefArray queens = model.int_vars(8, 0, 7);
    distinct(model, queens);
    distinct(model, IntArgs::create(8, 0), queens);
    distinct(model, IntArgs::create(8, 0, -1), queens);
    branch(model, queens, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    ModelSolveResult result = solve(model.compile());
    if (result.status().solution == ModelSolutionStatus::None)
        return 1;
    for (int row : result.solution().values(queens))
        std::cout << row << ' ';
    std::cout << '\n';
}
```

[Solving without the driver](#solving-without-the-driver) describes `solve`
and its relatives.

## The quickstarts

Seven small programs show the interface:

| Program | Shows |
| --- | --- |
| [solve.cpp](../../examples/model/solve.cpp) | Solving in one call and reading the solution, without the driver |
| [lifecycle.cpp](../../examples/model/lifecycle.cpp) | Construction, compilation, roots, search and readback without the driver |
| [queens.cpp](../../examples/model/queens.cpp) | Expressions, structured output and the driver |
| [sudoku.cpp](../../examples/model/sudoku.cpp) | Matrix views and grid output |
| [optimization.cpp](../../examples/model/optimization.cpp) | Auxiliary variables and an objective |
| [custom-optimization.cpp](../../examples/model/custom-optimization.cpp) | A custom objective with its own order |
| [compilation-passes.cpp](../../examples/model/compilation-passes.cpp) | A linked compilation pass |

When `GECODE_ENABLE_EXAMPLES` is on, as it is by default in a top-level
build, the build has a target `model-quickstart-<name>` for each of them.
Installing Gecode copies the sources and a standalone `CMakeLists.txt` to
`share/doc/gecode/examples/model`, so they also build against an installed
package:

```sh
cmake -S "$prefix/share/doc/gecode/examples/model" -B build-model-examples \
  -DCMAKE_PREFIX_PATH="$prefix"
cmake --build build-model-examples
build-model-examples/model-quickstart-lifecycle
```

## Headers

`gecode/model.hh` includes the general interface. Programs can also include
the headers by responsibility:

| Header | Contents |
| --- | --- |
| `gecode/model/core.hh` | `Model`, Ref and Aux handles, expressions and variable factories |
| `gecode/model/int.hh` | Integer and Boolean constraints |
| `gecode/model/set.hh` | Set constraints, when set variables are enabled |
| `gecode/model/float.hh` | Float constraints, when float variables are enabled |
| `gecode/model/runtime.hh` | Compilation, roots, branch plans, output and objectives |
| `gecode/model/solve.hh` | `solve`, `solve_best`, `solutions` and `ModelSolution` |
| `gecode/model/driver.hh` | The `Script` driver adapter |
| `gecode/model/print.hh` | Printing models for people to read |
| `gecode/model/passes.hh` | Compilation passes |
| `gecode/model/records/*.hh` | Typed record inspection for passes, one header per constraint family |

`driver.hh`, `print.hh`, `passes.hh` and the record headers are opt-in: the
umbrella header does not include them.

<a id="complete-native-lifecycle"></a>

## Building a model

[lifecycle.cpp](../../examples/model/lifecycle.cpp) builds a small model over
four cells:

<!-- snippet: examples/model/lifecycle.cpp -->
```cpp
Model model;
IntRefArray cells = model.int_vars(4, 0, 3);
IntAux pair_sum = model.int_aux(3, 3);
distinct(model, cells);
rel(model, cells[0] + cells[1] == pair_sum);
variable_group(model, "cells", {cells});
branch(model, cells, INT_VAR_NONE(), INT_VAL_MIN());
```

Constraints and branchings are free functions that take the model first and
otherwise follow the native Gecode functions of the same name: `distinct`,
`rel`, `linear`, `element`, `cumulative`, `branch` and so on. Where native
Gecode takes an `IntVarArgs`, a Model function takes a `Model::IntExprArgs`,
which accepts factory arrays, vectors and braced lists of handles, and matrix
rows, columns and slices. Recording a constraint copies what it needs, so
argument arrays and temporary expressions may be destroyed afterwards.

The reference documentation lists the operations by family under *Integer and
Boolean constraints*, *Set constraints* and *Float constraints*, and the
branchings under *Branching and symmetries*. [Branching](branching.md) lists
the native selectors and which of them `branch` accepts.

### Ref and Aux handles

The factories return two kinds of handle. `int_var` and `int_vars` return
`IntRef` handles, which stay readable from a solution. `int_aux` and
`int_auxs` return `IntAux` handles for variables that only help to state the
model; `expr(model, expression)` returns one too. The two kinds differ in
what they can be used for:

| Use | Ref | Aux |
| --- | --- | --- |
| Constraints, branching and objectives | Yes | Yes |
| Dependencies of custom propagators, branchers and objectives | Yes | Yes |
| `output`, `values` and the other readback functions, `ModelSpace::var` | Yes | No; these functions do not accept an Aux |
| Kept by compilation | Always | May be removed when nothing uses it |

Use a Ref for the decision variables and for every value that a solution
reports, and an Aux for intermediate results. An Aux leaves compilation free
to remove the variable: from `O1` on, `liveness` removes auxiliaries that
nothing uses any longer. To read an auxiliary after all, convert it before
compiling:

<!-- snippet: test/model/guide.cpp -->
```cpp
IntRef visible = model.keep(pair_sum);
```

A variable group may contain Aux handles, but reading the values of a group
that contains one throws `ModelInvalidArgument`; keep those variables first.

Boolean, set and float variables have the same pairs: `BoolRef` and
`BoolAux`, `SetRef` and `SetAux`, `FloatRef` and `FloatAux`. Each factory
also has a form that takes the domain, such as `model.int_vars(n, IntSet({1,
3, 5}))`.

### Expressions

`Model::IntExpr`, `Model::BoolExpr`, `Model::SetExpr` and `Model::FloatExpr`
are values. Building one does not change the model; posting it does. The
[Queens quickstart](../../examples/model/queens.cpp) builds the diagonal
expressions in plain vectors and passes them to `distinct`:

<!-- snippet: examples/model/queens.cpp -->
```cpp
auto queens = model.int_vars(n, 0, n - 1);
std::vector<Model::IntExpr> rising, falling;
for (int column = 0; column < n; column++) {
    rising.push_back(queens[column] + column);
    falling.push_back(queens[column] - column);
}
distinct(model, queens);
distinct(model, rising);
distinct(model, falling);
```

Integer expressions use `+`, `-`, `*`, `/`, `%`, `abs`, `min`, `max`, `sqr`,
`sqrt`, `pow`, `nroot`, `element` and `ite`, as MiniModel does. Boolean
expressions combine handles and relations with `!`, `&&`, `||`, `^`, `==`,
`!=`, `>>` and `<<`, and `rel(model, expression)` posts one. A reification
argument, as in `rel(model, x + y <= 3, imp(b))`, selects the reification
mode.

Some positions need a variable rather than a composition, for example the
operands of `mult` or the entries of a `branch`. There,
`expr(model, expression)` materializes the expression and returns an Aux
handle. The
[optimization quickstart](../../examples/model/optimization.cpp) instead
names each difference of the Golomb ruler with an explicit auxiliary:

<!-- snippet: examples/model/optimization.cpp -->
```cpp
IntAux difference = model.int_aux(0, maximum);
rel(model, difference == marks[j] - marks[i]);
differences.emplace_back(difference);
```

The reference group *Expressions and relations* under each variable family
lists the operators.

### Matrices and groups

`model.matrix(cells, columns, rows)` views a variable array as a grid without
copying it. The [Sudoku quickstart](../../examples/model/sudoku.cpp) posts its
row, column and block constraints on views:

<!-- snippet: examples/model/sudoku.cpp -->
```cpp
auto cells = model.int_vars(81, 1, 9);
auto grid = model.matrix(cells, 9, 9);
for (int i = 0; i < 9; i++) {
    distinct(model, grid.row(i), IPL_DOM);
    distinct(model, grid.column(i), IPL_DOM);
}
for (int row = 0; row < 9; row += 3)
    for (int column = 0; column < 9; column += 3)
        distinct(model, grid.slice(column, column + 3, row, row + 3), IPL_DOM);
```

`variable_group(model, name, variables)` gives a set of variables of one
family a name that survives compilation. A group selects variables for a
branch plan and for reading solutions, as the next sections show.

### Errors

Wrong use throws a subclass of `Gecode::ModelException`, such as
`ModelInvalidArgument` for a malformed argument or `ModelInvalidHandle` for a
handle of another model. A failed call leaves the model unchanged. Native
exceptions, such as an empty integer domain, keep their native types.
[Model exceptions](exceptions.md) lists the exception types with calls that
throw them.

### Copying models

Copying a `Model` gives an independent model that starts from the same
contents. The copy accepts the handles that its source had created at the
time of the copy, so a program can build a common base model and extend
copies of it in different ways. Later changes to the source do not reach the
copy.

[Handle origins](#handle-origins) explains how copying, moving and passes
draw model origins and the process-wide limit on them.

## Compiling

`model.compile()` returns an immutable `CompiledModel`:

<!-- snippet: examples/model/lifecycle.cpp -->
```cpp
const CompiledModel compiled = model.compile();
```

Compiling an lvalue model leaves it unchanged, so it can be extended and
compiled again; compiling an rvalue, as in `std::move(model).compile()`,
consumes it and avoids a copy. One compiled model can create any number of
roots, from any number of threads. The reference group is *Compilation*.

The default level `O1` suits most models and the rest of the guide uses it;
[Compiling in detail](#compiling-in-detail) describes the four levels (`O0`
to `O3`), enabling and disabling passes by name and the caps on the costlier
passes; and [Debugging](#debugging) shows how to print a compiled model and
dump the model around one pass.

## Solving without the driver

Three calls search a compiled model:

| Call | Returns |
| --- | --- |
| `solve(compiled)` | The first solution, or none |
| `solve_best(compiled)` | The best solution, or none |
| `solutions(compiled)` | A lazy range over the solutions |

Each call searches with `DFS`, or with `BAB` when the model declares an
objective, and passes its optional `Search::Options` to the engine, so
threads, stop objects and the other engine settings work as usual. With an
objective, `solve_best` returns the last incumbent and `solutions` yields
ever better ones. Without one, every solution is best, and `solve_best`
returns the first.

[Search options](#search-options) covers time limits, threads, restarts and
large neighbourhood search.

`solve` and `solve_best` return a `ModelSolveResult`. Its `status()` tells
whether a solution was found and how the engine ended, as a
`Search::EndReason`:

| Status | Meaning |
| --- | --- |
| `Found`, `NotEnded` | A solution; the search did not run further |
| `Found`, `Exhausted` | The last incumbent of the exhausted search |
| `Found`, `Limit` | The best solution found before a stop object ended the search |
| `None`, `Exhausted` | The posted search found no solution |
| `None`, `Limit` | A stop object ended the search before it found a solution |

`Exhausted` describes the posted search. Proving infeasibility or optimality
requires exhaustive branching. For example, `assign` can discard alternatives.
A positive float step also allows improvements within that step to be skipped.
The search throws `ModelInvalidState` when a solution leaves the objective
unassigned; branch on the objective's variables.

`result.solution()` throws `ModelInvalidState` when no solution was found.
Its `statistics()` returns the engine's `Search::Statistics` from when the
search ended, such as the explored nodes and failures:

<!-- snippet: test/model/guide.cpp -->
```cpp
const ModelSolveResult result = solve_best(compiled);
const Search::Statistics statistics = result.statistics();
```

`solutions` searches for a solution only when the program reads it or checks
for the end, so leaving a loop early or taking the first few solutions with
`std::views::take` does not search ahead. After the loop, the range's
`status()` tells how the search ended, and its `statistics()` gives the
effort so far:

<!-- snippet: examples/model/lifecycle.cpp -->
```cpp
ModelSolutions range = solutions(compiled);
for (const ModelSolution& solution : range)
    print_values("range", solution.values(cells));
```

A `ModelSolution` owns its solved space, so it stays valid after the search,
the compiled model and the model are gone. Each solution kept holds the
memory of one space.

## Creating roots and searching

The calls above use roots and the native engines, which a program can also
use directly. `compiled.root()` creates a `ModelSpace`, an ordinary Gecode `Space` with the
model's native variables, propagators and branchers. It is returned as a
`std::unique_ptr` and works with every search engine. The lifecycle
quickstart enumerates all solutions with `DFS`:

<!-- snippet: examples/model/lifecycle.cpp -->
```cpp
std::unique_ptr<ModelSpace> root = compiled.root();
DFS<ModelSpace> search(root.get());
while (std::unique_ptr<ModelSpace> solution{search.next()})
    print_values("solution", solution->values(cells));
```

Each root is independent. Roots and their clones share the compiled model's
immutable data, so creating another root does not compile again. The
reference group is *Solving compiled models*.

### Branch plans

`compiled.root(plan)` creates a root whose integer and Boolean branching comes
from a `ModelBranchPlan` instead of the recorded `branch` calls. A plan lists
compiled variable groups and the selectors for them. The lifecycle
quickstart looks up its declared group by name and searches two roots with
different value selection:

<!-- snippet: examples/model/lifecycle.cpp -->
```cpp
const ModelVariableGroup cell_group = compiled.variable_group("cells");
print_first_solution("low-first", compiled, ModelBranchPlan({cell_group}, INT_VAR_SIZE_MIN(), INT_VAL_MIN()),
                     cell_group);
print_first_solution("high-first", compiled, ModelBranchPlan({cell_group}, INT_VAR_SIZE_MIN(), INT_VAL_MAX()),
                     cell_group);
```

The plan must cover every variable of the recorded integer and Boolean
branchings. A model with set, float, custom or assignment branchings cannot
use a plan. `ModelBranchPlan` in the reference states the conditions.

## Reading solutions

`ModelSpace::values` copies the values of assigned variables selected by Ref
handles, as in `solution->values(cells)`. A compiled variable group is read
with `int_values`, `bool_values`, `set_values` or `float_values`, named by
family because a group's family is known only at run time. The returned
vector owns its values, so it stays valid after the solution, the root and the
compiled model are gone. `solution->var(ref)` returns the native variable
while the space lives.

A `ModelSolution` reads the same way: `solution.value(x)` returns one value
and `solution.values(cells)` a vector. It has the
[objective accessors](#objectives) of `ModelSpace`, and `solution.space()`
returns the space for anything else.

Readback does not search or propagate: every selected variable must already
be assigned. Aux handles are not readable; `values({aux})` does not
compile.

## Objectives

`minimize(model, expression)` and `maximize(model, expression)` declare an
integer objective; the
[optimization quickstart](../../examples/model/optimization.cpp) minimizes
the length of a Golomb ruler:

<!-- snippet: examples/model/optimization.cpp -->
```cpp
minimize(model, marks[n - 1]);
```

With an objective, `BAB<ModelSpace>` returns successively better solutions.
A nonempty array, as in `minimize(model, {cost, delay})`,
declares a lexicographic objective, and float variables have their own
`minimize` and `maximize`. A model has at most one objective.

A float objective can take a step, as `FloatMaximizeSpace` does: each new
solution must then be better by more than the step. Without one, BAB may
improve by a single float value at a time:

<!-- snippet: test/model/guide.cpp -->
```cpp
maximize(model, y, 0.01);
```

A positive `-step` option to the driver replaces the declared step. The
`-rel-step r` option, with `r` in [0, 1), requires each new solution to
improve on the best objective `v` by more than `max(step, r*|v|)`.

Each objective kind has its own `ModelSpace` accessor for a solution's value:

| Objective | Accessor | Returns |
|---|---|---|
| Integer expression | `objective_value()` | `int` |
| Array of integer expressions | `lex_objective_values()` | `std::vector<int>` in declaration order |
| Float expression | `float_objective_value()` | `FloatVal` |

An accessor throws `ModelInvalidState` when the model declares another kind of
objective, no objective or a custom objective, and when the value is not
assigned yet.

When the order is not a single value, `custom_objective` records a pruning
function and a comparison over declared variables. The
[custom optimization quickstart](../../examples/model/custom-optimization.cpp)
prefers a smaller maximum of `x` and `y`, then a smaller sum. Its `score`
helper returns that pair for an assigned solution:

<!-- snippet: examples/model/custom-optimization.cpp -->
```cpp
custom_objective(
    model, {x, y},
    [](ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
        const auto bound = score(incumbent);
        Space& home = candidate.home();
        IntVar peak(home, 0, 6), total(home, 0, 12);
        IntVar x = candidate.int_var(0), y = candidate.int_var(1);
        max(home, x, y, peak);
        linear(home, IntVarArgs({x, y}), IRT_EQ, total);
        rel(home, IntVarArgs({peak, total}), IRT_LT, IntArgs({bound.first, bound.second}));
    },
    [](const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
        const auto left = score(candidate), right = score(incumbent);
        if (left < right)
            return SpaceComparison::Better;
        if (right < left)
            return SpaceComparison::Worse;
        return SpaceComparison::Equivalent;
    });
```

The pruning function posts native constraints that only better solutions
satisfy, and the comparison must agree with it. Parallel search may call both
from several threads at once.

## Output declarations

Output declarations make the model print its own solutions. They are a
sequence of text, variables, arrays and grids, rendered in order by
`compiled.render(out, space)` and by the driver. Queens prints one line:

<!-- snippet: examples/model/queens.cpp -->
```cpp
output_text(model, "queens: ");
output(model, queens);
output_text(model, "\n");
```

`ModelOutputFormat` sets the separators, field width, row indentation and
Boolean style. Sudoku indents the rows of its grid:

<!-- snippet: examples/model/sudoku.cpp -->
```cpp
ModelOutputFormat format;
format.row_indent = 2;
output_text(model, "  ");
output(model, grid, format);
output_text(model, "\n");
```

For a layout that the structured forms cannot express,
`output_callback(model, name, dependencies, callback)` calls a function with
a `ModelOutputContext` that reads the declared variables. The reference
group is *Solution output*.

## Running with the driver

`<gecode/model/driver.hh>` runs a model through the same `Script` driver that
the native examples use, with the same command-line options for search
engines, limits, restarts, threads, statistics and Gist. A program defines a
function that builds the model from the parsed options, and passes the model
to `run_model`. Queens:

<!-- snippet: examples/model/queens.cpp -->
```cpp
static Model
queens(const ModelSizeOptions& options) {
    const int n = static_cast<int>(options.size());
    Model model;
    // ... variables, constraints, branching and output as above
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions options("ModelQueens");
    options.size(8);
    options.solutions(1);
    options.parse(argc, argv);

    Model model = queens(options);
    run_model(options, std::move(model));
}
```

`ModelOptions` and `ModelSizeOptions` are the native `Options` and
`SizeOptions` with model options added:

| Option | Effect |
| --- | --- |
| `-model-optimization O0..O3` | Compilation level; `O1` by default |
| `-model-enable-passes a,b` | Enable passes by name |
| `-model-disable-passes a,b` | Disable passes by name |
| `-model-distinct-clique-min-size n` | Smallest clique that `distinct-clique` replaces; 3 by default, at least 2 |
| `-model-print` | Print the compiled model instead of searching |
| `-model-dump-pass key` | Print the model around one pass instead of searching |

[Choosing a level](#choosing-a-level) explains the level and pass options.
`run_model` uses BAB when the model has an objective and DFS otherwise, and
prints each solution through the output declarations.

As with a native `Script`, `-trace` traces only what the model declares:
`trace(model, x, options.trace())` traces the variables `x`, and
`trace(model, options.trace())` traces propagation, commits and posting, with
the native tracers by default.

To build such a program against an installed Gecode, save it as `main.cpp`
beside this `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.18)
project(model-quickstart LANGUAGES CXX)
find_package(Gecode CONFIG REQUIRED COMPONENTS model driver)
add_executable(model-quickstart main.cpp)
target_compile_features(model-quickstart PRIVATE cxx_std_23)
target_link_libraries(model-quickstart PRIVATE
  Gecode::gecodemodel Gecode::gecodedriver)
```

### Customizing the script

`run_model` runs a `ModelScript`, the driver's space for a compiled model. To
add a `constrain`, `spoke` or `hub` step, derive from `ModelScript` and run the
derived script with `ModelScript::run<Script, Engine>(options, model,
args...)`. The extra arguments, typically the handles the hooks read, are
passed to every space the driver creates:

<!-- snippet: test/model/guide.cpp -->
```cpp
class Apart : public ModelScript {
    FloatRef x;
public:
    Apart(const Options& o, const CompiledModel& m, const FloatRef& x0) : ModelScript(o, m), x(x0) {}
    Apart(Apart& other) : ModelScript(other), x(other.x) {}
    Gecode::Space* copy() override { return new Apart(*this); }
    void constrain(const Gecode::Space& best0) override {
        ModelScript::constrain(best0);
        const Apart& best = down_cast<const Apart&>(best0);
        rel(*this, var(x) >= best.var(x).max() + 1);
    }
};

ModelScript::run<Apart, BAB>(options, std::move(model), x);
```

Parallel BAB and portfolio search also need a `compare` override. A hook
posts native constraints on `var(handle)`; the model has already been lowered
when it runs. For incumbent-based relaxation under restart search,
`restart_relax(model, positions)` declares the integer variables to relax,
and the driver applies the `-relax` probability to them. The reference group
*Script driver* documents the hooks and the threads they run on.

## Search options

`solve`, `solve_best` and `solutions` take an optional `Search::Options` as
their second argument and pass it to the engine unchanged, except that the
root is always cloned. They use `DFS`, or `BAB` when the model declares an
objective, and never restart, so `Search::Options::cutoff` has no effect on
them. Programs that use the driver set the same options on the command line
(`-time`, `-node`, `-fail`, `-threads`, `-restart`, `-relax` and so on). A
solve result reports the effort in `result.statistics()`. Stop objects,
thread counts, cutoffs and restart search have their native meaning, which
[Modeling and Programming with Gecode](https://www.gecode.org/doc-latest/MPG.pdf)
describes.

### Time limits

Point `Search::Options::stop` at a stop object such as `Search::TimeStop`,
which must outlive the search. When the limit ends the search, the result
status has `end == Search::EndReason::Limit`: with `solution` `Found`, it is
the best solution so far, not proven optimal; with `None`, no solution was
found in time. The call below gives `solve_best` one second:

<!-- snippet: test/model/guide.cpp -->
```cpp
Search::TimeStop stop(1000);
Search::Options options;
options.stop = &stop;
const ModelSolveResult result = solve_best(compiled, options);
```

### Threads

`Search::Options::threads` runs the same engine on several threads. Parallel
search finds solutions in a nondeterministic order. The same conditions
for proving optimality apply to `solve_best` on any thread count. Parallel `BAB`
compares solutions with `ModelSpace::compare`, so the comparison of a
`custom_objective` may run on several threads at once.

<!-- snippet: test/model/guide.cpp -->
```cpp
Search::Options options;
options.threads = 4;
const ModelSolveResult result = solve_best(compiled, options);
```

### Restarts

A root from `compiled.root()` is an ordinary `Space`, so the native restart
engine `RBS` searches it with a cutoff from `Search::Options::cutoff`. The
program keeps owning the root, and `next()` returns each improving solution
as a new space the caller owns. Restart no-goods work as for a native space.
The loop below keeps the last, best solution:

<!-- snippet: test/model/guide.cpp -->
```cpp
Search::Options options;
options.cutoff = Search::Cutoff::luby(100);
std::unique_ptr<ModelSpace> root = compiled.root();
RBS<ModelSpace, BAB> search(root.get(), options);
std::unique_ptr<ModelSpace> best;
while (std::unique_ptr<ModelSpace> solution{search.next()})
    best = std::move(solution);
```

### Large neighbourhood search

`restart_relax(model, variables)` declares which integer variables (`IntRef`
handles only) large neighbourhood search relaxes; it throws
`ModelInvalidArgument` on an empty selection or when the model already has
one. From the second restart episode on, each selected variable stays free
with probability `p`, as for native `Gecode::relax`, and the others are fixed
to their values in the last solution. Relaxation needs the declaration,
restart search and a positive `p` together.

A plain root from `compiled.root()` never relaxes; `ModelScript`, the
driver's space, applies the declaration in its `spoke()` hook. Without the
command-line driver, construct a `ModelScript` from driver `Options` (header
`gecode/model/driver.hh`, library `gecodedriver`), whose `relax()` gives the
probability and whose `seed` gives the random numbers. Exhausting a relaxed
episode proves nothing, so give LNS a stop object and treat the last
solution as the best found unless the search ends `Exhausted`.

<!-- snippet: test/model/guide.cpp -->
```cpp
restart_relax(model, x);
const CompiledModel compiled = model.compile();
Options options("ModelGuideNeighbourhood");
options.relax(0.5);
ModelScript root(options, compiled);
Search::NodeStop stop(10000);
Search::Options search_options;
search_options.cutoff = Search::Cutoff::constant(50);
search_options.stop = &stop;
RBS<ModelScript, BAB> search(&root, search_options);
```

With the driver, `run_model` uses `RBS` whenever `-restart` selects a restart
mode, and `ModelScript` applies the `restart_relax` declaration with the
`-relax` probability (default `0`). Without all three, the driver silently
runs plain restarts or plain `BAB`. Set `solutions(0)` so `BAB` reports every
improving solution, and give a limit. The `photo` example declares
`restart_relax` and defaults `-relax` and `-time`, but needs `-restart` on
the command line:

<!-- snippet: test/model/guide.cpp -->
```cpp
ModelOptions options("ModelGuideNeighbourhood");
options.solutions(0);
options.restart(RESTART_LUBY);
options.relax(0.5);
options.node(10000);
// ...
restart_relax(model, x);
run_model(options, std::move(model));
```

```sh
photo -restart luby 1
```

For a neighbourhood other than random relaxation of the declared variables,
derive from `ModelScript` and override `spoke(SpokeContext&)`, as in
[Customizing the script](#customizing-the-script). Call
`ModelScript::spoke(sc)` first to keep the `restart_relax` relaxation or omit
it to replace it, post native constraints on `var(handle)` using the
incumbent `sc.last()`, and call `sc.coverage(SpokeCoverage::Partial)` when
the spoke fixes variables.

## Debugging

When a model has no solutions, the wrong solutions or unexpected search
behavior, four checks narrow down the cause: inspect what was recorded and
what compilation made of it with model printing and pass dumps, compare
against compilation at `O0`, check whether the root already fails before
search, and trace propagation. Each subsection below covers one of these.

### Printing models

`<gecode/model/print.hh>` writes a model or a compiled model as text for
people to read, with `print(out, model)` or `out << model`. These functions
are stable, but the text they write is not, so programs should not parse it.
`model_dump_pass(options, key, out)` from `<gecode/model/passes.hh>` asks a
compilation to print the model just before and after one pass. A dump around
`aliasing` shows an equality disappear:

<!-- snippet: test/model/guide.cpp -->
```cpp
Model model;
IntRefArray x = model.int_vars(2, 0, 2);
rel(model, x[0] == x[1]);
branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
ModelCompileOptions options;
model_dump_pass(options, "aliasing", out);
CompiledModel compiled = model.compile(options);
```

<!-- snippet: test/model/guide.cpp -->
```text
model before pass aliasing: 2 int, 0 bool, 0 float, 0 set, 2 operations
variables:
  i0..i1 in 0..2
operations:
  #0 linear [1*i0 -1*i1] == 0
  #1 branch-int [i0 i1] var=none val=min
objective: none
output: none
relax: none
model after pass aliasing: 1 int, 0 bool, 0 float, 0 set, 1 operations
variables:
  i0 in 0..2
operations:
  #0 branch-int [i0] var=none val=min
objective: none
output: none
relax: none
```

Printing the model before compiling and the compiled model after shows what
compilation changed. `print(out, model)` lists the recorded variables and
operations; `out << compiled` (or `print(out, compiled)`) starts with a
header naming the level, such as `compiled model O1`, then lists the passes
that ran, the compiled variables and operations, the objective, the output
and the relaxation. Variables are numbered per family (`i0`, `i1`, ... for
integers) in the compiled store, which need not match the order of the
program's handles after `aliasing` or `liveness`.

With the driver, `-model-print` prints the compiled model and
`-model-dump-pass <pass>` prints the model around one pass; both write to the
solution output and neither searches. A dump key must name a pass in the
selected pipeline: an unknown, disabled or unselected pass (such as `cse` at
the default `O1`) is rejected with `ModelInvalidArgument`, which the driver
reports as invalid model compilation options.

<!-- snippet: test/model/guide.cpp -->
```cpp
print(out, model);
out << compiled;
```

```sh
model-quickstart-queens -model-print 8
model-quickstart-queens -model-dump-pass aliasing 8
```

### Comparing with O0

Every level keeps the solutions of the model, so compiling at `O0`
(`ModelCompileLevel::Direct`), which legalizes without simplifying, separates
a modeling error from the effect of optimization passes. If the model behaves
the same at `O0`, look at the model itself; if only higher levels differ in
propagation, node counts or which variables remain, the difference comes from
a pass, and `-model-disable-passes` or `ModelCompileOptions::disable_passes`
can narrow it down to one. Different solutions between levels would be a
Gecode bug worth reporting. With the driver, `-model-optimization O0` selects
the level; [Choosing a level](#choosing-a-level) describes the levels. Since
compiling an lvalue leaves a `Model` unchanged, the same model can be
compiled at several levels:

<!-- snippet: test/model/guide.cpp -->
```cpp
const CompiledModel direct = model.compile(ModelCompileOptions(ModelCompileLevel::Direct));
const CompiledModel basic = model.compile();
```

### Checking the root status

A root from `compiled.root()` has posted its propagators, but has not
necessarily propagated them to a fixpoint. Calling `root->status()`
propagates it, as for any native `Space`: `SS_FAILED` means the constraints
fail before any branching so the model has no solution, `SS_SOLVED` means
no brancher has alternatives left, and `SS_BRANCH` means search is needed.
`SS_SOLVED` with unassigned variables points to missing or incomplete
branching. After `status()`, the root's domains show what propagation
alone achieves and can be inspected through `root->var(handle)` for any Ref
handle (`values` and the other readback functions require assigned
variables).

An unsatisfiable model also gives a `solve` result with `None` and
`Exhausted`, but the root status shows that it fails without search. Because
`status()` modifies the root, do not pass it to search afterwards expecting
an unpropagated space.

<!-- snippet: test/model/guide.cpp -->
```cpp
std::unique_ptr<ModelSpace> root = compiled.root();
if (root->status() == SS_FAILED)
    out << "the model fails before search\n";
```

### Tracing

`trace(model, variables, events, tracer)` declares a trace of integer
variables (with overloads for Boolean, set and float variables) that every
root posts, so the tracer sees their events during propagation and search as
after a native `trace()` call. `events` combines `TE_INIT`, `TE_PRUNE`,
`TE_FIX`, `TE_FAIL` and `TE_DONE`, defaulting to all of them. The default
tracer, `StdIntTracer::def` (and its Boolean, set and float counterparts),
writes to `std::cerr`; a `StdIntTracer` constructed with a stream writes
there instead. The model borrows the tracer, which must outlive every root,
clone and search of the compiled model.

Traced variables stay live and are not merged with others by optimization, so
tracing can change what compilation does. `trace(model, events, tracer)`
without variables traces propagation, commits and posting (`TE_PROPAGATE`,
`TE_COMMIT`, `TE_POST`) with a `Tracer`, `StdTracer::def` by default; a root
may post only one such general trace, and a second throws
`MoreThanOneTracer`. A trace reports what the root posts, which optimization
may have merged or removed. With the driver, `-trace` takes effect only
through `trace` declarations in the model, as in
[Running with the driver](#running-with-the-driver).

<!-- snippet: test/model/guide.cpp -->
```cpp
StdIntTracer tracer(out);
trace(model, x, TE_PRUNE | TE_FIX, tracer);
```

## Compiling in detail

`compile()` runs a pipeline of named passes selected by a preset level. This
section covers choosing a level other than the default `O1`, enabling or
disabling passes by name and bounding the work of the costlier optional
passes. Writing your own passes is covered in
[Writing compilation passes](passes.md).

### Levels and passes

Compilation runs a pipeline of named passes. Legalization passes turn
high-level operations into forms that native Gecode posts directly, and
optimization passes simplify the result. `ModelCompileOptions` selects one of
four preset levels and adjusts it by pass name:

| Level | Alias | Pipeline |
| --- | --- | --- |
| `Direct` | `O0` | Legalization and preparation only |
| `Basic` | `O1` | Adds `normalization`, `aliasing` and `liveness`; the default |
| `Advanced` | `O2` | Adds `implication-chain` and `cse` |
| `Full` | `O3` | Adds `auto-table`, `distinct-clique` and `lifted-cumulative` |

<!-- snippet: test/model/guide.cpp -->
```cpp
ModelCompileOptions options(ModelCompileLevel::Advanced);
options.enable_passes = {"distinct-clique"};
options.disable_passes = {"cse"};
for (const std::string& name : model_compile_pipeline(options))
    out << name << '\n';
CompiledModel compiled = model.compile(options);
```

`model_compile_pipeline` validates the options and lists the selected passes
in execution order without compiling anything, and
`compiled.pass_names()` reports the same list afterwards. Optional passes can
be enabled at any level, and enabling a pass also selects the passes it
needs, such as `normalization` for `cse`. Legalization passes cannot be
disabled. Every level keeps the solutions of the model; higher levels spend
more compilation time on simplifying it.

### Choosing a level

Start with the default, `O1`. Its passes make linear terms sorted, unique
and nonzero, folding variables that a unary equality fixes into the constant
(`normalization`), apply the equalities that the model asserts
between variables (`aliasing`), and remove auxiliaries that nothing uses
(`liveness`).

`O0` legalizes and prepares the model without simplifying it. Use it to see
the model close to how it was posted, or to check whether a simplification
changes the behavior you observe.

`O2` and `O3` add passes that look for structure across constraints, such as
exact duplicates (`cse`) or cliques of disequalities that one `distinct` can
replace (`distinct-clique`). `auto-table` replaces small groups of
constraints by one table constraint, following Dekker et al.,
[Auto-tabling for subproblem presolving in MiniZinc](https://doi.org/10.1007/s10601-017-9270-5)
(Constraints, 2017). `lifted-cumulative` adds cumulative constraints that
capture how several resources interact, following Sidorov,
[On inferring cumulative constraints](https://doi.org/10.4230/LIPIcs.CP.2026.50)
(CP 2026). These passes spend more compilation time and help only
when the model has that structure, so compare levels on your own models
before changing the default.

Levels can post different propagators, so propagation and node counts can
differ between levels even though the solutions are the same.

Programs that use the driver, and `fzn-gecode`, take the same choices on the
command line:

```sh
model-quickstart-queens -model-optimization O2 -model-disable-passes cse 8
model-quickstart-queens -model-optimization O3 -model-print 8
fzn-gecode -model-optimization O3 -model-pipeline model.fzn
```

`-model-optimization` selects the level, and `-model-enable-passes` and
`-model-disable-passes` take comma-separated pass names, as `enable_passes`
and `disable_passes` do. To see which passes a choice selects, use
`-model-print` with the driver, whose output lists the passes, or
`-model-pipeline` with `fzn-gecode`.
[Running with the driver](#running-with-the-driver) and
[fzn-gecode](fzn-gecode.md) list all options.

### Cost of the optional passes

The passes that `O2` and `O3` add have bounded cost. Below, n is the size of
the model: its operations, their operands and its variables.

| Pass | Level | Caps | Cost |
| --- | --- | --- | --- |
| `implication-chain` | `O2` | None | Linear in n |
| `cse` | `O2` | None | One hash lookup per operation |
| `auto-table` | `O3` | 256 candidates, 100,000 nodes per search | O(n log n), at most 1,048,575 discovery steps, one search per candidate |
| `distinct-clique` | `O3` | 16 probes per edge | Sorting the E disequalities, then at most max(64, 16·E<sub>c</sub>) probes per component |
| `lifted-cumulative` | `O3` | 250,000 cover checks, 128 proofs, 2,048 states per proof | Grouping the cumulative rows, then at most the capped checks and proofs |

- The hash lookups of `cse` make it linear when keys fall into different
  slots, and quadratic in the worst case.
- `auto-table` searches each candidate, a component of at most 24 operations
  over 16 variables, on its own; candidates with equal relations share one
  search. So the pass runs at most 256 searches, and each stops once it counts
  more than 100,000 nodes or 16,384 solutions.
- `distinct-clique` spends one probe per edge on a component that is a clique,
  and at most max(64, 16·E<sub>c</sub>) probes on any other component of
  E<sub>c</sub> edges. A probe is a binary search in one variable's
  neighbours, and the cliques that the probes find are sorted once.
- `lifted-cumulative` groups cumulative rows of at most 64 tasks by their
  starts. Its caps bound the cover checks, the proofs and the states per
  proof for the whole pass.

A pass that reaches a cap rewrites less, but never changes the solutions or
the legalization. The caps are fixed.

## More about models

This section covers two topics that the earlier sections skip: open variable
lists, whose length search decides, and the origins that tie handles to the
model that created them.

### Open variable lists

`model.open_int_list(domain, max)` declares an open integer list, whose
positions a root creates as search needs them, up to `max`. The list has a
length variable, `list.length()`, that constraints and branchings use like any
other `IntRef`. The constructors mirror those of a native `OpenIntVarList`:
the domain can also be omitted for full domains, or replaced by a domain
function or a variable factory, and an optional transition runs whenever a
root creates a position. `model.open_bool_list(max)` declares an open Boolean
list in the same way.

The postings take the list itself, with the native names and arguments:
`rel`, `distinct`, `precede`, `sequence`, `sliding_sum`, `min` and `max` with
a result variable, and `extensional` with a DFA for integer lists;
`extensional` for Boolean lists; and `branch` and `output` for both. This
shortest route follows [open-route](../../examples/open-route.cpp), where the
DFA `paths` accepts the routes from node 0 to node 4:

<!-- snippet: test/model/guide.cpp -->
```cpp
Model model;
const OpenIntRefList route = model.open_int_list(IntSet(0, 4), 5);
extensional(model, route, paths);
distinct(model, route);
branch(model, route, INT_VAR_NONE(), INT_VAL_MIN());
output(model, route);
minimize(model, route.length());
```

`space.var(route)` returns the root's native `OpenIntVarList`, which value
functions and transitions can also read through the `ModelSpace`. A
`ModelBranchPlan` does not replace the branching on an open list.

### Handle origins

Handles carry the identity of the model that created them, an *origin*.
Constructing or copying a `Model` draws a new origin; moving keeps it.
Origins are never reused.

## Custom propagators and branchers

`post(model, name, dependencies, callback)` records a function that posts
native propagators when a root is created, and
`branch(model, name, dependencies, callback)` one that posts native branchers.
The callback sees only the variables declared in its `ModelDependencies`,
through a context:

<!-- snippet: test/model/guide.cpp -->
```cpp
branch(model, "brancher", {x}, [x](ModelBrancherContext& context) {
    branch(context.home(), context.var(x), INT_VAR_SIZE_MIN(), INT_VAL_MIN());
});
```

The callback runs once per root, on the thread that calls `root()`; clones
copy the actors it posted. Compilation keeps the declared variables, Aux ones
included, and resolves them to the compiled variables. Model copies share the
callback object, so mutable state that it captures needs synchronization.

## FlatZinc

The installed `fzn-gecode` records each FlatZinc instance as a model and
compiles it at `O1` by default. It accepts the level and pass options above,
and `-model-pipeline` prints the selected passes;
[Running FlatZinc with fzn-gecode](fzn-gecode.md) describes its Model options.
Operations that exist only for FlatZinc and MiniZinc spellings, such as
one-based graph constraints, `regular` with a transition table and
`seq_precede_chain`, live in `gecode/model/flatzinc.hh`, an internal header
that is not installed. C++ models use the general headers, which offer
`extensional` with a `DFA` and `precede` with an array of values instead.

## Further reading

- [Migrating to Model](migration.md) maps `Space` subclasses and MiniModel
  code onto the Model interface.
- [Branching](branching.md) lists the native selectors that `branch` and
  `assign` accept.
- [Model exceptions](exceptions.md) lists the exception types and calls that
  throw them.
- [Running FlatZinc with fzn-gecode](fzn-gecode.md) describes the Model
  options of `fzn-gecode`.
- [Writing compilation passes](passes.md) explains linked passes, typed edits
  and what a pass author must guarantee.
- [Adding a variable family](variable-families.md) lists what a new native
  variable type touches when it becomes a Model family.
- The `examples/` directory holds the Gecode examples, written with Model,
  with more complete uses of the interface.
