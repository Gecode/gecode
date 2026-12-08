predicate gecode_maximum_arg_float_offset(array[int] of var float: x,
                                          int: offset,var int: index);

predicate fzn_maximum_arg_float(array[int] of var float: x,var int: index) =
  gecode_maximum_arg_float_offset(x,min(index_set(x)),index);
