predicate gecode_increasing_float(array[int] of var float: x);

predicate fzn_increasing_float(array[int] of var float: x) =
  gecode_increasing_float(x);
