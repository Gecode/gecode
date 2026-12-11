predicate gecode_piecewise_linear(var float: x, var float: y,
  array[int] of float: x_knot, array[int] of float: y_knot);

predicate fzn_piecewise_linear(var float: x, var float: y,
  array[int] of float: x_knot, array[int] of float: y_knot) =
  gecode_piecewise_linear(x,y,x_knot,y_knot);
