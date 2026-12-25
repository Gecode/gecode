predicate gecode_dreachable(
  array[int] of int: from, array[int] of int: to, var int: root,
  array[int] of var bool: ns, array[int] of var bool: es);
predicate fzn_dreachable(
  array[int] of int: from, array[int] of int: to, var int: root,
  array[int] of var bool: ns, array[int] of var bool: es
) = if length(ns) = 0 then false else
  let { int: lo = min(index_set(ns)) } in
  gecode_dreachable([from[e]-lo+1 | e in index_set(from)],
                    [to[e]-lo+1 | e in index_set(to)],root-lo+1,ns,es)
  endif;
