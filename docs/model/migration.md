# Migrating to Model

This page shows how a model written as a native `Space` subclass, with or
without MiniModel, maps onto the Model interface. The constraints,
propagation levels and branching selectors stay the same; what changes is
where the model lives and how solutions are read. The [tutorial](README.md)
introduces each part in more detail.

## From a Space subclass

A native model is a class: its members hold the variables, its constructor
posts the constraints, and it implements cloning and printing. A Model is a
value that a function builds and returns. The compiled model creates the
spaces, so there is no clone constructor or `copy()`, and output
declarations replace `print()`.

The Queens example as a Gecode 6 `Script`, shortened to one propagation
variant:

```cpp
class Queens : public Script {
public:
    IntVarArray q;
    Queens(const SizeOptions& opt) : Script(opt), q(*this, opt.size(), 0, opt.size() - 1) {
        const int n = q.size();
        distinct(*this, IntArgs::create(n, 0, 1), q, opt.ipl());
        distinct(*this, IntArgs::create(n, 0, -1), q, opt.ipl());
        distinct(*this, q, opt.ipl());
        branch(*this, q, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    }
    Queens(Queens& s) : Script(s) {
        q.update(*this, s.q);
    }
    Space* copy() override {
        return new Queens(*this);
    }
    void print(std::ostream& os) const override {
        os << "queens\t" << q << '\n';
    }
};

int main(int argc, char* argv[]) {
    SizeOptions opt("Queens");
    opt.size(8);
    opt.parse(argc, argv);
    Script::run<Queens, DFS, SizeOptions>(opt);
}
```

As a Model, with `#include <gecode/model/driver.hh>`:

```cpp
static Model
queens(const ModelSizeOptions& opt) {
    const int n = static_cast<int>(opt.size());
    Model model;
    auto q = model.int_vars(n, 0, n - 1);
    distinct(model, IntArgs::create(n, 0, 1), q, opt.ipl());
    distinct(model, IntArgs::create(n, 0, -1), q, opt.ipl());
    distinct(model, q, opt.ipl());
    branch(model, q, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    output_text(model, "queens\t");
    output(model, q);
    output_text(model, "\n");
    return model;
}

int main(int argc, char* argv[]) {
    ModelSizeOptions opt("Queens");
    opt.size(8);
    opt.parse(argc, argv);
    run_model(opt, queens(opt));
}
```

The posting calls keep their names and arguments, with the model in place of
the space. The table lists the other parts:

| Space subclass | Model |
| --- | --- |
| An `IntVarArray` member created in the constructor | `model.int_vars(n, min, max)`, kept in a local variable |
| A variable used only to state constraints | `model.int_aux(min, max)`; see [Ref and Aux handles](README.md#ref-and-aux-handles) |
| An `IntVarArgs` argument | A `Model::IntExprArgs`, which accepts handle arrays, vectors and braced lists of handles, and matrix rows, columns and slices |
| Clone constructor and `copy()` | Nothing; `ModelSpace` implements cloning |
| `print()` | `output_text` and `output`, or `output_callback` for other layouts |
| `IntMinimizeSpace` or `IntMaximizeSpace` with `cost()` | `minimize(model, x)` or `maximize(model, x)` |
| `IntLexMinimizeSpace` or `IntLexMaximizeSpace` | `minimize(model, {a, b})` or `maximize(model, {a, b})` |
| `FloatMinimizeSpace` or `FloatMaximizeSpace` | `minimize(model, x)` or `maximize(model, x)` with a float variable; post a compound expression with `expr(model, x)` first |
| `constrain()` for an order that is not a single cost | `custom_objective`, or a `constrain` override in a `ModelScript` subclass |
| A propagator posted in the constructor | `post(model, name, dependencies, callback)` |
| A brancher posted in the constructor | `branch(model, name, dependencies, callback)` |
| `Script::run<Queens, DFS, SizeOptions>(opt)` | `run_model(opt, std::move(model))` with `ModelSizeOptions`; it uses BAB when the model has an objective |
| `DFS<Queens> e(new Queens(opt))` | `auto root = compiled.root();` and `DFS<ModelSpace> e(root.get());` |
| `q[i].val()` in a solution | `solution->values(q)`, or `solution->var(q[i])` for the native variable |

`ModelOptions` and `ModelSizeOptions` are the native `Options` and
`SizeOptions` with the model options added, so options such as `opt.ipl()`
work as before.

Posting into a `Model` records the constraint and does not propagate. A
model that is inconsistent from the start still compiles, and its root
space is failed, so search finds no solution. Code that inspected domains
right after posting, for example to print the initial domain sizes, can do so
on a root instead: call `root->status()` and read `root->var(x)`.

## From MiniModel

MiniModel expressions and relations have direct counterparts. The
difference is that a Model expression is a value: building it does not touch
any space, and posting it records it in the model.

| MiniModel | Model |
| --- | --- |
| `LinIntExpr`, `LinIntRel` | `Model::IntExpr`; relations such as `x + y <= 3` convert to `Model::BoolExpr` |
| `BoolExpr` | `Model::BoolExpr` |
| `SetExpr` | `Model::SetExpr` |
| `LinFloatExpr`, `LinFloatRel` | `Model::FloatExpr`; float relations post with `rel(model, relation)` |
| `rel(home, expression)` | `rel(model, expression)` |
| `expr(home, expression)`, returning an `IntVar` or `BoolVar` | `expr(model, expression)`, returning an `IntAux` or `BoolAux` |
| `sum(x)`, `sum(a, x)` | `sum(x)`, `sum(a, x)` |
| `Matrix<IntVarArray> m(x, w, h)` | `model.matrix(x, w, h)` |
| `m(c, r)`, `m.row(r)`, `m.col(c)`, `m.slice(fc, tc, fr, tr)` | `grid(c, r)`, `grid.row(r)`, `grid.column(c)`, `grid.slice(fc, tc, fr, tr)` |
| A propagation level when posting an expression | One `IntPropLevel` for the whole expression, given to `rel` or `expr`, for example `IPL_DOM` |

The integer operators (`+`, `-`, `*`, `/`, `%`, `abs`, `min`, `max`, `sqr`,
`sqrt`, `pow`, `nroot`, `element`, `ite`) and the Boolean connectives keep
their MiniModel meaning; the reference group *Expressions and relations*
under each variable family lists them.

## What to read next

- [Ref and Aux handles](README.md#ref-and-aux-handles) explains which
  variables a solution can read.
- [Choosing a level](README.md#choosing-a-level) explains the compilation
  levels.
- [Branching](branching.md) lists the native selectors that `branch`
  accepts.
- [Model exceptions](exceptions.md) lists what Model throws on wrong use.
