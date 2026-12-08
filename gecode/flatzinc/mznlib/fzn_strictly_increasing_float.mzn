predicate gecode_strictly_increasing_float(array[int] of var float: x);

predicate fzn_strictly_increasing_float(array[int] of var float: x) =
  gecode_strictly_increasing_float(x);
