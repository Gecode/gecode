predicate gecode_strictly_increasing_int(array[int] of var int: x);

predicate fzn_strictly_increasing_int(array[int] of var int: x) =
  if length(x) = 0 then
    % The standard definition takes the minimum of the empty index set,
    % which is undefined and therefore false
    false
  elseif length(x) = 1 then
    true
  else
    gecode_strictly_increasing_int(x)
  endif;
