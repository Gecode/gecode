include "all_different.mzn";

predicate gecode_arg_sort_int_offset(array[int] of var int: x,
                                     int: offset,
                                     array[int] of var int: permutation);

predicate fzn_arg_sort_int(array[int] of var int: x,
                           array[int] of var int: permutation) =
  if length(x) <= 1 then
    % The standard definition only constrains neighbours: one value leaves
    % its permutation free apart from all_different
    all_different(permutation)
  else
    gecode_arg_sort_int_offset(x,min(index_set(x)),permutation)
  endif;
