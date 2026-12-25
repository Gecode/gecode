include "all_different.mzn";

% x < y without the linear constraint, whose reified strict form is relaxed.
function var bool: gecode_float_less(var float: x, var float: y) :: promise_total =
  let {
    var bool: b;
    constraint float_lt_reif(x, y, b);
  } in b;

% The standard decomposition needs a reified float disequality.
predicate fzn_arg_sort_float_reif(array[int] of var float: x,
                                  array[int] of var int: permutation,
                                  var bool: b) =
  b <-> (all_different(permutation) /\ forall (j in 1..length(x)-1) (
    x[permutation[j]] <= x[permutation[j+1]] /\
    (permutation[j] < permutation[j+1] \/ gecode_float_less(x[permutation[j]], x[permutation[j+1]]))
  ));
