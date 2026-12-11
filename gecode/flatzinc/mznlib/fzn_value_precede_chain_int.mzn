include "seq_precede_chain.mzn";

predicate gecode_precede(array[int] of var int: x, int: s, int: t);

predicate fzn_value_precede_chain_int(array[int] of int: order, array[int] of var int: xs) =
  if length(order) = 0 then
    true
  elseif min(index_set(order)) = 1 /\
         forall (i in index_set(order)) (order[i] = i) /\
         max(order) = ub_array(xs) then
    % As in the standard definition, this case needs no lower bound on xs
    seq_precede_chain(xs)
  else
    let {
      int: l = lb_array(xs);
      int: u = ub_array(xs);
      array[int] of int: c = array1d(order);
      % The standard definition maps every value in l..u to its position in
      % order, which does not compile for unbounded xs
      constraint assert(l != -infinity /\ u != infinity,
                        "value_precede_chain: xs must be bounded");
    } in
    % Each value in c precedes its successor, as in the standard definition
    % also for repeated values. A successor that no element of xs can take
    % holds trivially. A successor that equals its predecessor, or whose
    % predecessor no element can take, cannot occur at all. This keeps
    % values outside l..u, which may exceed Gecode's limits, out of
    % gecode_precede.
    forall (i in 1..length(c) - 1 where c[i + 1] in l..u) (
      if c[i] = c[i + 1] \/ not (c[i] in l..u) then
        forall (x in xs) (x != c[i + 1])
      else
        gecode_precede(xs, c[i], c[i + 1])
      endif
    )
  endif;
