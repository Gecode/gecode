predicate gecode_dconnected(array[int] of int: from,array[int] of int: to,
  array[int] of var bool: ns,array[int] of var bool: es);
predicate fzn_dconnected(array[int] of int: from,array[int] of int: to,
  array[int] of var bool: ns,array[int] of var bool: es) =
  if length(ns) = 0 then false else
  let { int: lo = min(index_set(ns)) } in
  gecode_dconnected([from[e]-lo+1 | e in index_set(from)],
                    [to[e]-lo+1 | e in index_set(to)],ns,es)
  endif;
