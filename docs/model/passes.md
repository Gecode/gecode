# Writing compilation passes

A compilation pass is a C++ function that inspects the model during
`Model::compile()` and rewrites parts of it with typed edits. Passes are
linked into the program and registered in one `ModelCompileOptions` value;
there is no global registry and no plugin loading. This guide assumes the
[Model tutorial](README.md) and follows
[compilation-passes.cpp](../../examples/model/compilation-passes.cpp). The
declarations are in `<gecode/model/passes.hh>`, documented under the reference
group *Compilation passes*.

## A first pass

A pass has the type `ModelRewritePass`, a `std::function<void(ModelPassContext&)>`.
The quickstart pass rewrites an equality `2*x = c` with an even `c` to
`x = c/2`, and erases the empty equality `0 = 0`:

```cpp
void
halve_even_equalities(ModelPassContext& context) {
    for (const auto& row : ModelIntLinear::records(context)) {
        const ModelRecordView<ModelIntTerm> terms = ModelIntLinear::terms(context, row.index);
        const int right = row.record.right();
        if (row.record.relation() != IRT_EQ)
            continue;
        if (terms.empty() && right == 0) {
            context.erase(row.operation);
        } else if (terms.size() == 1 && terms[0].coefficient() == 2 && right % 2 == 0) {
            const Model::IntExpr x = context.int_expr(terms[0].variable());
            const int value = right / 2;
            const IntPropLevel ipl = row.record.ipl();
            context.replace(row.operation, [x, value, ipl](Model& builder) { rel(builder, x == value, ipl); });
        }
    }
}
```

`ModelIntLinear::records(context)`, from `<gecode/model/records/linear.hh>`,
lists the unreified integer linear operations. Each row gives the record's
relation, right-hand side and propagation level, the index that `terms` takes,
and an operation token. `erase` removes the operation that a token names, and
`replace` runs a builder that posts the replacement with ordinary Model
functions. The replacement posts with the row's propagation level, so the
rewrite keeps the strength the user asked for.

The quickstart registers the pass in two ways:

```cpp
ModelCompileOptions added;
model_add_pass(added, "example/halve-even-equalities", ModelPassPlacement::before("aliasing"),
               halve_even_equalities);
print_solutions("added pass", model.compile(added), values);

// Basic does not select cse, so enable it before replacing it.
ModelCompileOptions replaced;
replaced.enable_passes = {"cse"};
model_replace_pass(replaced, "cse", halve_even_equalities);
print_solutions("replaced cse", model.compile(replaced), values);
```

Both compilations have two operations instead of three and the same five
solutions as the model compiled without the pass:

```text
no pass: 3 operations, solutions (2,0) (2,1) (2,2) (2,3) (2,4)
added pass: 2 operations, solutions (2,0) (2,1) (2,2) (2,3) (2,4)
replaced cse: 2 operations, solutions (2,0) (2,1) (2,2) (2,3) (2,4)
```

## Where a pass runs

The built-in passes form a fixed sequence of slots in three stages:

```text
legalization:
  graph-legalization, static-symmetry-legalization, sort-by-legalization,
  alternative-span-legalization, flexible-unary-legalization,
  optional-cumulatives-legalization, packing-legalization,
  array-update-legalization, float-piecewise-legalization,
  float-neural-legalization,
  expression-legalization, reification-legalization, boolean-legalization,
  implication-chain, bool2int-to-channel, integer-arithmetic-legalization,
  set-global-legalization, count-global-legalization,
  count-matches-legalization, network-flow-legalization, regular-to-dfa,
  auto-table, compact-cumulative-legalization
optimization:
  normalization, aliasing, liveness, cse, distinct-clique,
  lifted-cumulative
preparation:
  lowering-preparation
```

Legalization turns high-level operations into forms that native Gecode posts
directly. Optimization simplifies them, and preparation builds the shared
tables, automata and constant element arrays that every root uses. A pass sees the model in the form
that the preceding slots leave: before `expression-legalization`, expressions
are still whole; after it, they have become typed operations.

`ModelPassPlacement::before(key)` and `after(key)` anchor an added pass to a
built-in slot. A slot exists even when its pass is disabled or does nothing
for this model, so placement does not depend on the level. Passes added on
the same side of one slot run in registration order. Anchoring to another
user pass, and `after("lowering-preparation")`, are rejected.

`model_compile_pipeline(options)` lists the passes that a compilation would
run, user passes included, without running any of them. `model_dump_pass`
accepts a user key as well as a built-in one, which helps when a pass does not
do what you expect.

## Adding, replacing and selecting

`model_add_pass(options, key, placement, pass)` adds a pass under a new key.
`model_replace_pass(options, key, pass)` gives an existing built-in or added
key a new implementation. Keys are nonempty and case-sensitive. A duplicate
key, a missing target, a second replacement of one target, or an empty
function throws `ModelInvalidArgument` and leaves the options unchanged.

A replacement keeps the target's key, position and selection. It runs only if
the target is selected, which is why the quickstart enables `cse` before
replacing it: the default `Basic` level does not select `cse`. An added pass
is selected by default. `enable_passes` and `disable_passes` take user keys as
well as built-in ones.

Inside a replacement of a built-in pass, `context.run_builtin()` runs the
original implementation. It may be called once, before any inspection or
edit, and the rest of the pass then sees its result. A replacement can thus
delegate the built-in work and refine what it leaves.

Registration copies the key and the function into the options. Copies of the
options share them, and other options are not affected.

## Inspecting the model

The context describes the model as it stands when the pass starts:

- `int_domain(i)`, `int_domains()`, `bool_domains()`, and the set and float
  counterparts for variable domains;
- `for_each_operand(operation, visit)` for the variables of an operation,
  each as a `ModelVariableIndex` that carries its family, except expression operations, packing assignments and open-list
  operations, whose operands are opaque and which throw
  `ModelInvalidArgument`;
- the family views in the opt-in record headers for everything else.

Every record family has one view with a context overload, in a header such
as `<gecode/model/records/element.hh>` (`ModelElement`), `<gecode/model/records/global.hh>`
(`ModelDistinct`, `ModelIntGlobal` and others) or
`<gecode/model/records/scheduling.hh>` (`ModelUnary`, `ModelCumulative`, `ModelSpan`).
The views list each operation exactly once. A view's `records(context)`
yields `ModelPassRecord` values:

```cpp
for (const auto& entry : ModelDistinct::records(context)) {
    // entry.record:    accessors for the operation's fields
    // entry.index:     the ModelRecordIndex that payload accessors take
    // entry.operation: the token for erase and replace
}
```

Record views exist only through a pass context: there is no way to inspect
the records of a compiled model. The reference groups *Integer and Boolean
record inspection*, *Set record inspection* and *Float record inspection* list
the views and their accessors.

Variables are named by local indexes, which refer to the model as the pass
sees it, after earlier passes have merged or removed variables. Each family
has its own index type: `ModelIntIndex`, `ModelBoolIndex`, `ModelSetIndex`
and `ModelFloatIndex`. Payload spans of indexes are `ModelIndexes` views. A
field that holds a variable or a constant is a `ModelIntOperand` or
`ModelBoolOperand`, a field whose family depends on the record is a
`ModelVariableIndex`, and a field that not every record has is a
`std::optional`. Counts, flags and spans are zero, false and empty where they
do not apply, and `ipl()` is then `IPL_DEF`.

`int_expr(i)`, `bool_expr(i)`, and the set and float forms turn a local index
into an expression that a replacement builder can use. They also accept the
Ref and Aux handles of the authored model and resolve them through the
earlier passes.

What the pass inspects does not change while it runs. Views, payload spans,
rows, terms, tokens and the expressions from `int_expr` stay valid until the pass returns,
however many edits it requests. None of them may be kept after the pass
returns.

## Typed edits

A pass changes the model only through these calls:

| Call | Effect |
| --- | --- |
| `erase(operation)` | Remove the operation |
| `replace(operation, builder)` | Replace the operation by what `builder` posts |
| `alias_int(keep, other)` | Declare two integer variables equal |
| `remove_int_aux(i)`, `remove_bool_aux(i)`, ... | Remove an auxiliary variable that nothing uses |

Each operation accepts at most one erase or replacement. Branching, custom
actor, branching object, packing assignment and open-list operations cannot
be erased or replaced; a pass can only read them, open-list operations
through `ModelOpenIntList` in `<gecode/model/records/branching.hh>`.

`replace` calls its builder at once with a `Model&`. The builder posts with
the public Model functions and may create auxiliary variables. It may not
create retained variables or change retention, change the output, objective,
branching or variable-group declarations, or add custom actors. While the builder
runs, the enclosing context rejects every call, so obtain the expressions the
builder needs before calling `replace`, as the quickstart does with `x`. The
`Model&` is valid only until the builder returns.

The edits take effect when the pass returns. Operations that a builder posts
do not appear in the current pass's views, and local indexes stay stable for
the whole pass. Variable aliases and removals apply after the operation
edits, so a removal is checked against the operations that survive them.

## What the pass author guarantees

The compiler checks that edits are well formed, but it cannot check that
they keep the meaning of the model. That is the pass author's responsibility:

- **Same solutions.** The model after the pass must have the same solutions
  as before, with the same multiplicity.
- **Search requirements.** The compiler remaps branchings, output and
  objectives through aliases and removals, but it cannot tell whether an
  alias or a removal changes what they mean. The pass must not.
- **Custom actors.** A custom propagator or brancher may depend on more than
  its declared variables, so do not move constraints across one.
- **The replaced role.** A replacement takes over the role of its target. An
  optional optimization may leave equivalent operations unchanged. A required
  legalization must remove the raw forms it is responsible for, or call
  `run_builtin()`. A replacement of `expression-legalization` must lower every
  expression, and a replacement of `lowering-preparation` must prepare the
  shared payloads.

When a pass replaces or splits the Basic passes, each must still have its
named behavior: `normalization` makes linear terms sorted, unique and
nonzero; `aliasing` applies the asserted equalities and intersects domains;
`liveness` removes unused auxiliaries; `cse` may remove exact duplicates.

## Compatibility

The pass and record API stays source-compatible through Gecode 7.x. A 7.x
release may add record families, record kinds and enumerators to the opcode
and kind enumerations, so a `switch` over one needs a `default` branch. The
form that a posting records, and the slot where an early form such as
`ModelRegular` or a `Bool2Int` channel is legalized, may also change; a form
keeps its meaning while it exists.

A pass leaves the records it does not recognize unchanged: it does not erase
or replace an operation whose family, kind or opcode it does not know. Such a
pass keeps working when records are added. A replacement of a required
legalization is the exception: it must remove every early form of its slot,
so a form added later makes the compilation throw `ModelInvalidState`. Prefer
adding a pass before the legalization. The text of `print()` and the numbering
of records are not stable.

## What the compiler checks

After a pass returns, the compiler checks the edited records, operand types,
limits and references, and the requirements of the slots that follow. After
the last pass it checks that every operation can be lowered. A failed check
does not run the original implementation; the compilation throws a
`ModelException` whose message names the pass and, where it applies, the
operation:

```text
Model::compile: pass 'key': operation 3: invalid payload span
```

Wrong arguments to the context throw `ModelInvalidArgument` or
`ModelOutOfRange`. A call that the pass state does not allow, such as a
second `run_builtin()`, and a pass that leaves the model unready for the next
slot throw `ModelInvalidState`. An exception from a builder aborts the whole
compilation, even when the pass catches it. Exceptions from the pass itself
propagate to the caller of `compile`.

For an alias, the compiler merges the two variables and intersects their
domains. When built-in aliasing would keep them apart, or their domains have no
common value, it posts their equality instead, so no alias fails the
compilation. Auxiliary removals are checked when they apply. An auxiliary that
an operation, output, objective, branching, custom actor or retained handle
still uses cannot be removed.

## Lifetime and threads

A selected pass runs once per compilation. Roots, clones and search never run
it again, and the compiled model does not keep it. Compiling an lvalue model
leaves the model unchanged if a pass fails; compiling an rvalue may leave it
moved-from.

Options may be shared by concurrent compilations, each with its own context
and edits. A pass that captures mutable state must synchronize it, and
registering a pass in options requires exclusive access to them. A
compilation without user passes allocates nothing for them.
