predicate gecode_piecewise_linear_non_continuous(var float: x, var float: y,
  array[int] of float: x_start, array[int] of float: x_end,
  array[int] of float: y_start, array[int] of float: y_end);

predicate fzn_piecewise_linear_non_continuous(var float: x, var float: y,
  array[int] of float: x_start, array[int] of float: x_end,
  array[int] of float: y_start, array[int] of float: y_end) =
  gecode_piecewise_linear_non_continuous(x,y,x_start,x_end,y_start,y_end);
