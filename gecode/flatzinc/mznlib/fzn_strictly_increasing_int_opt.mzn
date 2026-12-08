predicate gecode_strictly_increasing_int(array[int] of var int: x);

% strictly_decreasing over integers reaches this predicate also for
% non-optional values, as it takes an array of optional values.
predicate fzn_strictly_increasing_int_opt(array[int] of var opt int: xs) =
  if forall (x in xs) (is_fixed(occurs(x))) /\
     (length(xs) = 0 \/ exists (x in xs) (fix(occurs(x)))) then
    % The present values must increase strictly; absent values are ignored.
    % An array of only absent values keeps the standard definition, whose
    % lb_array of it is undefined.
    let {
      array[int] of var int: present = [deopt(x) | x in xs where fix(occurs(x))];
    } in
    if length(present) <= 1 then true else gecode_strictly_increasing_int(present) endif
  else
    % The standard definition
    let {
      array[int] of var opt int: xx = array1d(xs);
      array[1..length(xx)] of var int: y;
      constraint
        forall (i in 1..length(xx)) (
          y[i] =
            if occurs(xx[i]) then deopt(xx[i]) elseif i = 1 then lb_array(xx) - 1 else y[i - 1] endif
        );
    } in forall (i in 2..length(y) where occurs(xx[i])) (deopt(xx[i]) > y[i - 1])
  endif;
