predicate gecode_precede(array[int] of var int: x, int: s, int: t);

predicate fzn_seq_precede_chain_int(array[int] of var int: xs) =
  if length(xs) = 0 then
    true
  else
    let {
      int: u = ub_array(xs);
      % A positive value v needs 1..v-1 at earlier positions, so no value
      % above the length of xs occurs. This bounds the chain also when xs is
      % unbounded.
      int: n = min(u, length(xs));
    } in
    if u < 0 then
      % The standard definition keeps the running maximum of xs and 0 within
      % the bounds of xs, which fails when every value is negative
      false
    else
      forall (x in xs) (x <= n) /\
      forall (v in 1..n - 1) (gecode_precede(xs, v, v + 1))
    endif
  endif;
