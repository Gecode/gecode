# Adding a Model variable family

Model has four variable families. Integer and Boolean are always present. Set
and float are compiled only under `GECODE_HAS_SET_VARS` and
`GECODE_HAS_FLOAT_VARS`. A new native variable type, such as `WordVar`,
becomes a Model family the same way. This guide lists every place such a
family touches, with set and float as the precedent to copy.

Model describes each family once, in a family table. Code that treats every
family alike walks it with `for_each_family` or `visit_family` and keeps
per-family state in a `FamilyArray` indexed by `family_index`. The
[family table recipe](#the-family-table-recipe) adds a new family to that code.
The remaining [seams](#seams) are family-specific: public vocabulary, records,
expressions, dependencies, branching, output, objectives and printing. They
name each family directly under its guard. The native module comes first,
because Model lowers to ordinary native variables, propagators and branchers.
Model adds no variable implementation of its own.

The examples use `word` and `GECODE_HAS_WORD_VARS` as placeholder names.

## Vocabulary and storage

A family provides the same public types as set and float, nested in `Model`
and guarded:

- handles: `WordRef`, `WordAux`, `WordRefArray`, `WordAuxArray`,
  `WordRefMatrix`;
- arguments: `WordExpr`, `WordExprArgs`, `WordRefArgs`, and
  `OptionalWordExpr` with `OptionalWordExprArgs`;
- factories: `word_var`, `word_vars`, `word_aux`, `word_auxs`, plus
  `word_var_count()` on `Model` and `CompiledModel`;
- retention: `WordRef keep(WordAux)`, which validates the handle and sets its
  retention bit.

A handle is a 64-bit origin and local index. Records store only the 32-bit
local index into the family's own domain pool.

Storage costs two lazily allocated pointers in `Records`: the family module
(`ValuePtr<WordModule>`) and its retention bits (`ValuePtr<BitPool>`). The
module stays null until first use, which is a variable declaration or a
record of the family. The retention bits stay null while every variable of
the family is retained, that is, until the first auxiliary. `ModelSpace`
holds one native variable array in `SpaceVariables`. The objective fields
come on top of that only if the family has an objective.

## The family table recipe

Four steps, all under the family guard, add a family to the table:

1. **Description** in [store.hpp](../../gecode/model/store.hpp): define
   `WordFamily` beside `SetFamily`. Give it the handle, variable, array,
   argument and value types, its `ModelVariableType`, and the diagnostic
   `article`, `noun` and `reader`. Include `count`, both `retained` overloads,
   `declared`, `value`, and the declaration of `variables`. Add `Word` to
   `ModelVariableType` and append `WordFamily` to the `Families` list. List
   order, not the type value, gives the family index.
2. **Space variables** in [runtime.hh](../../gecode/model/runtime.hh): append
   `WordVarArray` to `SpaceVariables` at the same position. A `static_assert`
   in store.hpp checks that both lists agree.
3. **Variable creation** in [runtime.cpp](../../gecode/model/runtime.cpp):
   define `WordFamily::variables` to create one variable per domain, as
   `FloatFamily::variables` does.
4. **Module slot** in `Records`: add `ValuePtr<WordModule> words` and
   `ValuePtr<BitPool> word_retained`. `count` reads the module, and
   `retained` returns the bits.

With those four steps, the table-driven code needs no further edits. The family
gets origin spans and ancestral handles, construction validation, the compiled
handle map and its groups, retention marks and the handle map in Basic
analysis, and pass maps and removal. At runtime, it gets the retention maps,
dependency resolution, readback through `VariableFamily<WordRef>`, and
creation, compaction and cloning of the space variables.

## Seams

Paths are relative to `gecode/model/` unless they say otherwise.

### Public surface

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| Types and factories | [core.hh](../../gecode/model/core.hh) | Declare the handle, argument, optional and matrix types, the `ArrayTraits` specializations, the factories and the counts, all under the family guard. A `WordRelation` that converts to `BoolExpr` needs a guarded `BoolExpr` constructor. | `SetRef` and `FloatRef` blocks, `OptionalSetExpr`, `set_vars_impl` |
| Posting header | new `word.hh`, included by [model.hh](../../gecode/model.hh) | Native vocabulary only, in the form `post(Model&, ...)`. Include `int.hh`, and wrap the whole body in the guard. | [set.hh](../../gecode/model/set.hh), [float.hh](../../gecode/model/float.hh) |
| Runtime declarations | [runtime.hh](../../gecode/model/runtime.hh) | Add the `ModelDependencies` field, constructor parameter, handle types and `add` overload, the `DependencySpans` field, `ModelDependencyView::var` and `word_var`, the `ModelOutputContext` value readers, `branch`, `output`, `ModelSpace::var`, `values` and the group reader `word_values`, and the `CompiledModel` count. Add `minimize` and `maximize` only for an objective. | float and set blocks |
| Frontend header | [flatzinc.hh](../../gecode/model/flatzinc.hh) | Only FlatZinc spellings that no general function provides. A family absent from FlatZinc adds nothing here. | `flatzinc_completion_branch` for sets and floats |
| Pass interface | [passes.hh](../../gecode/model/passes.hh), [passes.cpp](../../gecode/model/passes.cpp), [branching.hh](../../gecode/model/records/branching.hh), [custom.hh](../../gecode/model/records/custom.hh) | `ModelPassContext::word_expr`, `remove_word_aux`, the variable count and domain reader, a `ModelWordBranchRecord`, and `ModelCustomRecord::word_count`. `for_each_operand` reports the family through `ModelVariableType`. | `set_expr`, `ModelSetBranchRecord` |
| Solutions | [solve.hh](../../gecode/model/solve.hh) | `ModelSolution::value` and `values`. Add an objective value reader only for an objective. | `value(SetRef)`, `float_objective_value` |
| Driver adapter | [driver.hh](../../gecode/model/driver.hh) | No change. Its only family-specific step is the float BAB step for a float objective. | `check_float_step` |

### Canonical store and records

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| Module and records | [store.hpp](../../gecode/model/store.hpp) | One `WordModule` with domains, branch variables, branch records and the family's record pools. The recipe covers its `Records` slot. | `SetModule`, `FloatModule` |
| Operation kinds | [store.hpp](../../gecode/model/store.hpp) | Append guarded `OperationKind` values before `End`, at least `WordBranch` and, with expressions, `WordExpression`. | `SetBranch`, `FloatExpression` |
| Record descriptions | [record-families.hpp](../../gecode/model/record-families.hpp) | One `RecordFamily<K>` per new kind, with a case in the kind visitor. Operands are described through a family method of every describer (see below). | `RecordFamily<OperationKind::SetBranch>` |
| Branch selectors | [store.hpp](../../gecode/model/store.hpp) | Selector codes must classify through `variable_selection_state` and `is_merit_selection`, and `word_value_state` classifies value codes. See [Branch selector codes](#branch-selector-codes). | `set_value_state`, the `static_assert` block at the top |
| Branch functions | [store.hpp](../../gecode/model/store.hpp) | A `BranchFunctionPool<WordVar>` in `CustomStore` and a case in `branch_function_pool`. This needs a native `BranchTraits<WordVar>`. | `set_branch_functions` |

### Construction and identity

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| Identity and validation | [model-internal.hpp](../../gecode/model/model-internal.hpp), [posting-internal.hpp](../../gecode/model/posting-internal.hpp), [model.cpp](../../gecode/model/model.cpp) | A `WordIdentity::extract` that rejects compound expressions in variable positions, and `validate_word`. | `SetIdentity`, `validate_set` |
| Expressions | [model-internal.hpp](../../gecode/model/model-internal.hpp), [expression-walk.hpp](../../gecode/model/expression-walk.hpp), new `word-expr.cpp` | Expression node, builder and recorder (deferred to an expression record), plus the operand walk. Cross-family nodes go into `BoolExpressionNode::Kind` or `IntExpressionNode::Kind`. | [set-expr.cpp](../../gecode/model/set-expr.cpp), [float-expr.cpp](../../gecode/model/float-expr.cpp) |
| Posting | new `word.cpp` | Recorders validate every handle before staging, append within one `StoreEdit`, and commit the operation last. | [set.cpp](../../gecode/model/set.cpp), [float.cpp](../../gecode/model/float.cpp) |
| Branching | new `word-branch.cpp` | Encode with `encode_var_branch` and `encode_value_selector`, append states with `append_branch_states`, and record functions with `record_branch_functions`. | [set-branch.cpp](../../gecode/model/set-branch.cpp) |
| Dependencies and groups | [model.cpp](../../gecode/model/model.cpp), [store.hpp](../../gecode/model/store.hpp) | Custom propagators, branchers and output callbacks store their word dependencies as `word_first/word_count` spans, and custom objectives as a pool. `variable_group` accepts a word group. | `CustomRecord`, `OutputCallbackRecord`, `CustomObjective` |

### Compilation

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| Retention and groups | [compile.cpp](../../gecode/model/compile.cpp), [inspection.cpp](../../gecode/model/inspection.cpp) | Mark retained branch variables and branch-group readability, and list branch groups for inspection. | `s.sets->branches` |
| Validation | [compile-validation.cpp](../../gecode/model/compile-validation.cpp) | Custom and callback dependency spans, output segments, and one structural check per new operation kind. | `validate_set_branches`, `validate_floats` |
| Expression legalization | [legalize-expr.cpp](../../gecode/model/legalize-expr.cpp), [compile-pipeline.cpp](../../gecode/model/compile-pipeline.cpp) | Lower deferred word expressions to typed records, clear the expression pool, list the kind in `needs_expression_legalization`, and recognize the pool in `has_expression_records` ([store.hpp](../../gecode/model/store.hpp)). | `SetExpression`, `FloatExpression` |
| Named legalization | [compile-pipeline.cpp](../../gecode/model/compile-pipeline.cpp), new `legalize-word.cpp` | A required rewrite is a named pass. Register it in every build with a guarded body, because pass slots exist even without the family. | `set-global-legalization`, [legalize-set.cpp](../../gecode/model/legalize-set.cpp) |
| Basic analysis | [optimize/basic.cpp](../../gecode/model/optimize/basic.cpp) | The expression remapper, dependency and output marks, domain compaction, the rebuilt module, record copies, and branch-repeat detection. | `ExpressionRemapper::set`, `float_branch_repeats` |
| Pass edits | [passes.cpp](../../gecode/model/passes.cpp) | List non-editable branch kinds in `uneditable_name`. Add the record views to `PassView`, and queue removals in `remove_word_aux` like the other families. | `PassView::SetBranch`, `remove_set_aux` |

### Lowering and runtime

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| Lowering | [lower.cpp](../../gecode/model/lower.cpp), [lowering-internal.hpp](../../gecode/model/lowering-internal.hpp), new `lower-word.cpp` | `Lowering` exposes the space's `WordVarArray` from `family_variables<WordFamily>`. Add one dispatch case per kind, and route deferred kinds to the unreachable path. Branch lowering decodes selectors with a `BranchStateCursor` and posts native `branch`. | [lower-set.cpp](../../gecode/model/lower-set.cpp), [lower-float.cpp](../../gecode/model/lower-float.cpp) |
| Runtime accessors | [runtime.cpp](../../gecode/model/runtime.cpp) | Define the `ModelDependencyView`, `ModelSpace` and `ModelSolution` accessors by forwarding to the family templates. | `ModelSpace::var(SetRef)` |
| `root(plan)` | [runtime.cpp](../../gecode/model/runtime.cpp) | Reject recorded word branching, as for sets and floats. | `SetBranch` case |
| Output | [output.cpp](../../gecode/model/output.cpp), [model.cpp](../../gecode/model/model.cpp) | New `ModelOutputKind` values, a writer, the context readers, and the callback dependency count. | `write_set`, `SetScalar` |
| Printing | [print.cpp](../../gecode/model/print.cpp) | Names for kinds, selectors and output kinds, record labels, the dependency letter, variable runs, and the summary count. | `set_value_names`, `format_set_expression` |

### FlatZinc, build, tests and documentation

| Seam | File | Contract for a new family | Precedent |
| --- | --- | --- | --- |
| FlatZinc model route | `gecode/flatzinc/model-route*.{hh,cpp}`, [variable-slots.hh](../../gecode/flatzinc/variable-slots.hh), [plugin.hh](../../gecode/flatzinc/plugin.hh) | Needed only when FlatZinc has the family. Then it needs declarations, aliases, output, search annotations, restart values, predicate rows, slots and plugin arguments. | `new_set_var`, `post_set_search`, [model-route-set.cpp](../../gecode/flatzinc/model-route-set.cpp) |
| Sources | [cmake/GecodeSources.cmake](../../cmake/GecodeSources.cmake), [CMakeLists.txt](../../CMakeLists.txt) | `GECODE_MODEL_WORD_SOURCES`, appended when the native module is enabled, and the module in `model_deps`. A public header goes in `GECODE_MODEL_PUBLIC_HEADERS`, which drives installation and Doxygen. | `GECODE_MODEL_SET_SOURCES` |
| Guard | [config.hpp.in](../../gecode/support/config.hpp.in) | The native module defines the guard. Model reuses it and adds no option. | `GECODE_HAS_SET_VARS` |
| Tests | `test/model/` | Lifecycle, readback, branching and output in `runtime.cpp`. Validation in `compile.cpp`, print labels in `print.cpp`, rollback in `fault.cpp`. `support.hh` accessors and the `semantic-coverage.cpp` header list and macro. Matrices in [test/model.cpp](../../test/model.cpp). | the set and float cases in each file |
| Doxygen | [doxygen.conf.in](../../doxygen/doxygen.conf.in), [exception.hpp](../../gecode/model/exception.hpp) | Add `GECODE_HAS_WORD_VARS=1` to `PREDEFINED`, so the guarded declarations are documented. Model exceptions stay in `FuncThrowModel`. Each new file carries `// STATISTICS: model-any`. | `GECODE_HAS_SET_VARS=1` |

## Places that enumerate families

Each place below lists the current families. A new family extends it
directly.

| Place | Enumeration | What a new family changes |
| --- | --- | --- |
| Family table ([store.hpp](../../gecode/model/store.hpp), [runtime.hh](../../gecode/model/runtime.hh)) | `Families` and `SpaceVariables`: integer, Boolean, float, set | See [the recipe](#the-family-table-recipe). |
| `ModelVariableType` ([runtime.hh](../../gecode/model/runtime.hh)) | `Integer, Boolean, Set, Float`, unguarded | Append `Word`, and add a case to the switches over it: group readability in compile.cpp, `variable_group` in model.cpp, auto-table and branch-symmetry. |
| `OperandRole` ([record-families.hpp](../../gecode/model/record-families.hpp)) | `Integer = 1, Boolean, Set, Float`, used in CSE keys | Append `Word`. |
| Describers ([record-families.hpp](../../gecode/model/record-families.hpp), [print.cpp](../../gecode/model/print.cpp)) | `integer`, `boolean`, `set`, `floating` methods; `for_each_operand` and `remap_operands` take four sinks | Each describer gains a `word` method, and both functions take a fifth sink. That changes callers in basic, auto-table, implication-chain and passes. |
| `OperationKind` ([store.hpp](../../gecode/model/store.hpp)) | guarded float and set blocks before `End`; `FloatExpression` beside the other expression kinds | Append a guarded block before `End`. `operation_kind_count` follows. |
| `BoolExpressionNode::Kind`, `IntExpressionNode::Kind` ([model-internal.hpp](../../gecode/model/model-internal.hpp)) | guarded float and set kinds | Add kinds only for cross-family relations and integer results. Their readers in int-expr, legalize-expr, expression-walk, basic and print switch on them. |
| `ModelOutputKind` ([runtime.hh](../../gecode/model/runtime.hh)) | set kinds unguarded, float kinds guarded and last | Append guarded word kinds. The `static_assert` on `output_names` in print.cpp names the last kind. |
| `ModelOrderKind` ([global.hh](../../gecode/model/records/global.hh)) | `Integer, Boolean, Set`, public; sets share `OrderRecord` and `OrderPools::sets` | Extend it only if word orders share the order record. Then also extend `record_order` in posting-internal.hpp and the `lower_order` switch in [lower-int.cpp](../../gecode/model/lower-int.cpp). Floats instead have their own `FloatOrder` kind. |
| `ObjectiveKind` ([store.hpp](../../gecode/model/store.hpp)) | `Float` is the only variable-family kind | Change only for a word objective. That also needs `ModelSpace` objective state and, if search steps the bound as it does for floats, a driver check. |
| `Records` ([store.hpp](../../gecode/model/store.hpp)) | `floats`/`float_retained`, `sets`/`set_retained` | The module slot in the recipe. |
| `CustomStore` ([store.hpp](../../gecode/model/store.hpp)) | `*_dependencies`; `*_branch_functions` per family | One dependency pool, one `BranchFunctionPool`, and a `branch_function_pool` case. A family with native LDSB also adds a `BranchSymmetryPool` and a `branch_symmetry_pool` case. |
| `BranchStateStore` ([store.hpp](../../gecode/model/store.hpp)) | one `selectors` pool shared by all families | No new field. Word branch records keep a `state_index` into it. |
| `CustomRecord`, `OutputCallbackRecord`, `CustomObjective` ([store.hpp](../../gecode/model/store.hpp)) | `*_first/*_count` spans; `CustomObjective` pools | One span or pool each. Also update `dependency_spans` in [runtime-internal.hpp](../../gecode/model/runtime-internal.hpp), callback lowering in [lower.cpp](../../gecode/model/lower.cpp), and the print helpers. |
| `ModelDependencies`, `DependencySpans` ([runtime.hh](../../gecode/model/runtime.hh)) | one field per family | One field, returned by `WordFamily::declared`. Callers name the optional fields because their positions depend on the build. |
| Native selector agreement ([store.hpp](../../gecode/model/store.hpp), [print.cpp](../../gecode/model/print.cpp)) | `static_assert` that set and float codes equal `IntVarBranch` codes | See [Branch selector codes](#branch-selector-codes). |
| `VariableSlots` ([variable-slots.hh](../../gecode/flatzinc/variable-slots.hh)), plugin arguments ([plugin.hh](../../gecode/flatzinc/plugin.hh)) | `Int, Bool, Set, Float` | Only with FlatZinc support. |
| Test footprints ([fault.cpp](../../test/model/fault.cpp)) | `Footprint` counts per family | One count, so rollback checks cover the family. |

## Order and code conventions

### Branch selector codes

Branch records store the native selector code. One classification, written
with `IntVarBranch` codes, decides which selectors keep a decay or a
generator, which take a merit function, and how a selector is printed. Set and
float can share it because their codes equal the `IntVarBranch` codes, which
`static_assert`s in store.hpp and print.cpp check.

`WordVarBranch` breaks that agreement. It has no `SEL_MIN_*` and `SEL_MAX_*`
selectors, so every code from `SEL_SIZE_MIN` on is four lower than its
integer counterpart. Its `SEL_AFC_SIZE_MIN` is 16, which `IntVarBranch` reads
as `SEL_SIZE_MIN`, a selector without state. Shared classification would lose
the decay. Word branching therefore needs family-aware classification and
names before it can reuse the branch helpers. Value codes are already
classified per family.

### Guards and enumerations

New enumeration values go inside the family guard and after the existing
guarded blocks. An unguarded enumeration keeps its current values: the set
values of `ModelVariableType` and `ModelOutputKind` stay where they are.
Functions with one argument per family, such as `remap_operands`, take the
new argument unconditionally and ignore it when the guard is off, as the set
and float sinks are ignored today.
