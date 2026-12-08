% The reified form keeps the standard decomposition. Its construction for a
% native regular fails on values outside S instead of reifying them to false.
fzn_regular_set_is_decomposed = true;

predicate gecode_regular_set(array[int] of var int: x, int: Q, int: Smin, int: Smax,
                             array[int] of int: d, int: q0, set of int: F);

predicate fzn_regular_set(array[int] of var int: xs, int: Q, set of int: S,
                          array[int,int] of int: d, int: q0, set of int: F) =
  if length(xs) = 0 then
    % The standard definition takes the minimum of the empty index set of xs,
    % which is undefined and makes the constraint false
    false
  elseif min(S) < -2147483646 \/ max(S) > 2147483646 then
    % Symbols beyond Gecode's integer limits keep the standard definition, as
    % FlatZinc cannot pass them as alphabet bounds
    let {
      int: m = min(index_set(xs));
      int: n = max(index_set(xs)) + 1;
      array[m..n] of var 1..Q: a;
    } in a[m] = q0 /\
      forall (i in index_set(xs)) (xs[i] in S /\ a[i + 1] = d[a[i], xs[i]]) /\
      a[n] in F
  else
    % Callers pass the index set of the columns of d as S, which is a range
    gecode_regular_set(xs, Q, min(S), max(S), array1d(d), q0, F)
  endif;

% Deprecated call
predicate fzn_regular(array[int] of var int: xs, int: Q, set of int: S,
                      array[int,int] of int: d, int: q0, set of int: F) =
  fzn_regular_set(xs, Q, S, d, q0, F);
