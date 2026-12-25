include "all_different.mzn";
% A reified arg_sort uses a decomposition.
include "fzn_arg_sort_float_reif.mzn";

predicate gecode_arg_sort_float_offset(array[int] of var float: x,
                                       int: offset,
                                       array[int] of var int: permutation);

predicate fzn_arg_sort_float(array[int] of var float: x,
                             array[int] of var int: permutation) =
  if length(x) <= 1 then
    % As fzn_arg_sort_int: one value leaves its permutation free apart from
    % all_different
    all_different(permutation)
  else
    gecode_arg_sort_float_offset(x,min(index_set(x)),permutation)
  endif;
