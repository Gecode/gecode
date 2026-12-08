predicate gecode_minimum_arg_float_offset(array[int] of var float: x,
                                          int: offset,var int: index);

predicate fzn_minimum_arg_float(array[int] of var float: x,var int: index) =
  gecode_minimum_arg_float_offset(x,min(index_set(x)),index);
