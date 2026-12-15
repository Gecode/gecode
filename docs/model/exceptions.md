# Model exceptions

Model reports wrong use of its interface by throwing an exception at the call
that went wrong: when a constraint is posted, when the model is compiled, or
when a root or a solution is used. A failed constraint post leaves the model
unchanged, and so does a failed `compile()` on an lvalue model; a failed
`std::move(model).compile()` may leave the model consumed. This page lists the
exception types with a few calls that throw each one. The declarations are in
`<gecode/model/exception.hpp>`, documented under the reference group *Model
exceptions*.

## Model exception types

Every Model exception derives from `Gecode::ModelException`, which derives
from `Gecode::Exception`. Code that catches `Gecode::Exception` therefore
sees them too. `what()` returns the whole message, which names the operation
that failed.

| Exception | Meaning | Example calls that throw it |
| --- | --- | --- |
| `ModelInvalidArgument` | An argument value or combination is not accepted | `maximize(model, x)` after `minimize(model, y)`; an unknown pass name in `enable_passes` or `disable_passes`, at `compile` or `model_compile_pipeline`; disabling a mandatory pass such as `expression-legalization`; a compound expression such as `x[0] + x[1]` as an entry of `branch`; `compiled.variable_group(name)` when no group has that name |
| `ModelInvalidHandle` | A handle is uninitialized, belongs to an unrelated model, or is not available where it is used | a default-constructed `IntRef` passed to `branch`; a handle of another model passed to `distinct` or `rel`; `solution->var(ref)` or `result.solution().value(ref)` with a handle of another model |
| `ModelOutOfRange` | An index or position is outside its valid range | `cells[i]` on an `IntRefArray` with `i` not below its size; `grid.row(r)` on a matrix with `r` not below its row count |
| `ModelLimitExceeded` | A value, size or index exceeds what Model can represent | `distinct(model, offsets, x)` with an offset outside the Gecode integer limits |
| `ModelInvalidState` | The operation is not available in the current state | `model.int_var(0, 1)` after `std::move(model).compile()`; `solution->values(x)` or `result.solution().values(x)` when a variable of `x` is not assigned; `result.solution()` when the search found none; `objective_value()` on a model without an integer objective; `root()` on a default-constructed `CompiledModel` |

Errors during compilation name the pass that found them; the
[pass author guide](passes.md#what-the-compiler-checks) describes those
messages.

## Native exceptions

Where an argument breaks a contract of a native Gecode module, Model throws
the native exception, as the native posting function would:

| Module | Examples |
| --- | --- |
| Integer and Boolean (`Int::`) | `Int::VariableEmptyDomain` from `model.int_var(3, 1)`; `Int::OutOfLimits` from `model.int_var(INT_MIN, 0)`; `Int::NotZeroOne` from `model.bool_var(0, 2)`; `Int::ArgumentSizeMismatch` from `linear` with coefficient and variable arrays of different sizes; `Int::LDSBBadValueSelection` from `branch` with symmetries and `INT_VAL_SPLIT_MIN()` |
| Float (`Float::`) | `Float::VariableEmptyDomain` from `model.float_var(1.0, 0.0)` |
| Set (`Set::`) | `Set::VariableEmptyDomain` from a `set_var` whose lower bound is not a subset of its upper bound; `Set::OutOfLimits` from `set_var` bounds outside `Set::Limits` |

## Other exceptions

Memory exhaustion propagates unchanged, as `Gecode::MemoryExhausted` or
`std::bad_alloc`. An exception thrown by your own code, such as a custom
propagator callback, an output callback or a compilation pass, propagates as
thrown.

## Command-line programs

The [driver options](README.md#running-with-the-driver) and
[`fzn-gecode`](fzn-gecode.md) check the compilation options before they
search. An invalid level, pass name or clique size makes them print a message
and exit with a failure status instead of throwing.
