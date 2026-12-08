# Branching

`branch(model, variables, variable_selection, value_selection)` and
`assign(model, variables, variable_selection, assignment)` take the native
Gecode selectors and post the native brancher when a root is created. This
page lists the native selectors and says which ones the Model functions
accept. The Model declarations are in `<gecode/model/runtime.hh>`, documented
under the reference group *Branching and symmetries*; the selectors
themselves are documented with the native variable families.

## What the Model functions accept

The Model functions accept every native selector and the same optional
arguments as native posting:

- a tiebreak of up to four variable selectors, built with `tiebreak`;
- merit functions, tiebreak limits, and value and commit functions;
- a branch filter and a print function.

These functions run during search, possibly on several threads at once. The
*Branching* section of the reference group *Branching and symmetries* says
how roots and clones copy and share them.

They differ from native posting in three ways:

- Each entry of `variables` must be a Ref or Aux handle. A compound
  expression throws `ModelInvalidArgument`; materialize it with
  `expr(model, expression)` first.
- A selector that carries a native AFC, action or CHB object, such as
  `INT_VAR_AFC_MAX(afc)` with an `IntAFC`, throws `ModelInvalidArgument`,
  because such an object belongs to one space. Use the form with a decay
  value, which creates a new object for each root, or, for integer and
  Boolean variables, a declaration that several branchings can share:

  ```cpp
  ModelIntAction activity = action(model, x, 0.95);
  branch(model, x, INT_VAR_ACTION_SIZE_MAX(activity), INT_VAL_MIN());
  ```

  `afc`, `action` and `chb` declare such objects over integer or Boolean
  variables.
- `INT_VAR_MERIT_MIN` and the other merit selectors need a merit function,
  and `INT_VAL` and the other function-based value selectors need a value
  function. Without one they throw `ModelInvalidArgument`.

The tables below list the native selectors. "Yes" means that the Model
function accepts the selector in its plain form; the forms with a native
object are rejected as described above.

## Integer variables

| Selectors | Accepted |
| --- | --- |
| `INT_VAR_NONE`, `INT_VAR_RND` | Yes |
| `INT_VAR_MERIT_MIN`, `INT_VAR_MERIT_MAX` | Yes, with a merit function |
| `INT_VAR_DEGREE_MIN`, `INT_VAR_DEGREE_MAX`, `INT_VAR_DEGREE_SIZE_MIN`, `INT_VAR_DEGREE_SIZE_MAX` | Yes |
| `INT_VAR_MIN_MIN`, `INT_VAR_MIN_MAX`, `INT_VAR_MAX_MIN`, `INT_VAR_MAX_MAX`, `INT_VAR_SIZE_MIN`, `INT_VAR_SIZE_MAX` | Yes |
| `INT_VAR_REGRET_MIN_MIN`, `INT_VAR_REGRET_MIN_MAX`, `INT_VAR_REGRET_MAX_MIN`, `INT_VAR_REGRET_MAX_MAX` | Yes |
| `INT_VAR_AFC_MIN`, `INT_VAR_AFC_MAX`, `INT_VAR_AFC_SIZE_MIN`, `INT_VAR_AFC_SIZE_MAX` | Yes, with a decay or a `ModelIntAFC` declaration |
| `INT_VAR_ACTION_MIN`, `INT_VAR_ACTION_MAX`, `INT_VAR_ACTION_SIZE_MIN`, `INT_VAR_ACTION_SIZE_MAX` | Yes, with a decay or a `ModelIntAction` declaration |
| `INT_VAR_CHB_MIN`, `INT_VAR_CHB_MAX`, `INT_VAR_CHB_SIZE_MIN`, `INT_VAR_CHB_SIZE_MAX` | Yes, without an object or with a `ModelIntCHB` declaration |
| `INT_VAL_MIN`, `INT_VAL_MED`, `INT_VAL_MAX`, `INT_VAL_RND` | Yes |
| `INT_VAL_SPLIT_MIN`, `INT_VAL_SPLIT_MAX`, `INT_VAL_RANGE_MIN`, `INT_VAL_RANGE_MAX`, `INT_VALUES_MIN`, `INT_VALUES_MAX` | Yes |
| `INT_VAL` | Yes, with a value function |
| `INT_ASSIGN_MIN`, `INT_ASSIGN_MED`, `INT_ASSIGN_MAX`, `INT_ASSIGN_RND` | Yes, with `assign` |
| `INT_ASSIGN` | Yes, with `assign` and a value function |

## Boolean variables

| Selectors | Accepted |
| --- | --- |
| `BOOL_VAR_NONE`, `BOOL_VAR_RND`, `BOOL_VAR_DEGREE_MIN`, `BOOL_VAR_DEGREE_MAX` | Yes |
| `BOOL_VAR_MERIT_MIN`, `BOOL_VAR_MERIT_MAX` | Yes, with a merit function |
| `BOOL_VAR_AFC_MIN`, `BOOL_VAR_AFC_MAX` | Yes, with a decay or a `ModelBoolAFC` declaration |
| `BOOL_VAR_ACTION_MIN`, `BOOL_VAR_ACTION_MAX` | Yes, with a decay or a `ModelBoolAction` declaration |
| `BOOL_VAR_CHB_MIN`, `BOOL_VAR_CHB_MAX` | Yes, without an object or with a `ModelBoolCHB` declaration |
| `BOOL_VAL_MIN`, `BOOL_VAL_MAX`, `BOOL_VAL_RND` | Yes |
| `BOOL_VAL` | Yes, with a value function |
| `BOOL_ASSIGN_MIN`, `BOOL_ASSIGN_MAX`, `BOOL_ASSIGN_RND` | Yes, with `assign` |
| `BOOL_ASSIGN` | Yes, with `assign` and a value function |

## Set variables

| Selectors | Accepted |
| --- | --- |
| `SET_VAR_NONE`, `SET_VAR_RND` | Yes |
| `SET_VAR_MERIT_MIN`, `SET_VAR_MERIT_MAX` | Yes, with a merit function |
| `SET_VAR_DEGREE_MIN`, `SET_VAR_DEGREE_MAX`, `SET_VAR_DEGREE_SIZE_MIN`, `SET_VAR_DEGREE_SIZE_MAX` | Yes |
| `SET_VAR_MIN_MIN`, `SET_VAR_MIN_MAX`, `SET_VAR_MAX_MIN`, `SET_VAR_MAX_MAX`, `SET_VAR_SIZE_MIN`, `SET_VAR_SIZE_MAX` | Yes |
| `SET_VAR_AFC_MIN`, `SET_VAR_AFC_MAX`, `SET_VAR_AFC_SIZE_MIN`, `SET_VAR_AFC_SIZE_MAX` | Yes, with a decay |
| `SET_VAR_ACTION_MIN`, `SET_VAR_ACTION_MAX`, `SET_VAR_ACTION_SIZE_MIN`, `SET_VAR_ACTION_SIZE_MAX` | Yes, with a decay |
| `SET_VAR_CHB_MIN`, `SET_VAR_CHB_MAX`, `SET_VAR_CHB_SIZE_MIN`, `SET_VAR_CHB_SIZE_MAX` | Yes, without an object |
| `SET_VAL_MIN_INC`, `SET_VAL_MIN_EXC`, `SET_VAL_MED_INC`, `SET_VAL_MED_EXC`, `SET_VAL_MAX_INC`, `SET_VAL_MAX_EXC`, `SET_VAL_RND_INC`, `SET_VAL_RND_EXC` | Yes |
| `SET_VAL` | Yes, with a value function |
| `SET_ASSIGN_MIN_INC`, `SET_ASSIGN_MIN_EXC`, `SET_ASSIGN_MED_INC`, `SET_ASSIGN_MED_EXC`, `SET_ASSIGN_MAX_INC`, `SET_ASSIGN_MAX_EXC`, `SET_ASSIGN_RND_INC`, `SET_ASSIGN_RND_EXC` | Yes, with `assign` |
| `SET_ASSIGN` | Yes, with `assign` and a value function |

## Float variables

| Selectors | Accepted |
| --- | --- |
| `FLOAT_VAR_NONE`, `FLOAT_VAR_RND` | Yes |
| `FLOAT_VAR_MERIT_MIN`, `FLOAT_VAR_MERIT_MAX` | Yes, with a merit function |
| `FLOAT_VAR_DEGREE_MIN`, `FLOAT_VAR_DEGREE_MAX`, `FLOAT_VAR_DEGREE_SIZE_MIN`, `FLOAT_VAR_DEGREE_SIZE_MAX` | Yes |
| `FLOAT_VAR_MIN_MIN`, `FLOAT_VAR_MIN_MAX`, `FLOAT_VAR_MAX_MIN`, `FLOAT_VAR_MAX_MAX`, `FLOAT_VAR_SIZE_MIN`, `FLOAT_VAR_SIZE_MAX` | Yes |
| `FLOAT_VAR_AFC_MIN`, `FLOAT_VAR_AFC_MAX`, `FLOAT_VAR_AFC_SIZE_MIN`, `FLOAT_VAR_AFC_SIZE_MAX` | Yes, with a decay |
| `FLOAT_VAR_ACTION_MIN`, `FLOAT_VAR_ACTION_MAX`, `FLOAT_VAR_ACTION_SIZE_MIN`, `FLOAT_VAR_ACTION_SIZE_MAX` | Yes, with a decay |
| `FLOAT_VAR_CHB_MIN`, `FLOAT_VAR_CHB_MAX`, `FLOAT_VAR_CHB_SIZE_MIN`, `FLOAT_VAR_CHB_SIZE_MAX` | Yes, without an object |
| `FLOAT_VAL_SPLIT_MIN`, `FLOAT_VAL_SPLIT_MAX`, `FLOAT_VAL_SPLIT_RND` | Yes |
| `FLOAT_VAL` | Yes, with a value function |
| `FLOAT_ASSIGN_MIN`, `FLOAT_ASSIGN_MAX`, `FLOAT_ASSIGN_RND` | Yes, with `assign` |
| `FLOAT_ASSIGN` | Yes, with `assign` and a value function |

## Symmetry breaking

`branch` has overloads for integer, Boolean and set variables that take a
`ModelSymmetries` collection and post the branching with LDSB, as the native
overloads with `Symmetries` do. The symmetry builders, such as
`variable_symmetry` and `rows_interchange`, take Model handles. Value
selections that native LDSB rejects throw `Int::LDSBBadValueSelection`, as
they do natively.

## Branch plans

A `ModelBranchPlan` replaces the recorded integer and Boolean branchings of a
root. It checks its selectors as `branch` does, and it applies only to
integer and Boolean variables; see [Branch plans](README.md#branch-plans) in
the tutorial and `ModelBranchPlan` in the reference. A plan does not replace
the branching on an open list, which each root posts where it was recorded.
