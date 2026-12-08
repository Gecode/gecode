predicate gecode_network_flow_cost(
  array [int] of int: arcs,
  array [int] of int: balance,
  array [int] of int: weight,
  array [int] of var int: flow,
  var int: total_cost,
);

predicate fzn_network_flow_cost(
  array [int, 1..2] of int: arcs,
  array [int] of int: balance,
  array [int] of int: weight,
  array [int] of var int: flow,
  var int: total_cost,
) =
  let { int: shift = if length(balance) = 0 then 0 else min(index_set(balance)) - 1 endif }
  in gecode_network_flow_cost([arcs[a,j] - shift | a in index_set_1of2(arcs), j in 1..2],
                              balance, weight, flow, total_cost);
