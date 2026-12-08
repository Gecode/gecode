predicate gecode_dreachable(
  array[int] of int: from, array[int] of int: to, var int: root,
  array[int] of var bool: ns, array[int] of var bool: es);

predicate fzn_dreachable(
  int: N, int: E, array[int] of int: from, array[int] of int: to,
  var int: root, array[int] of var bool: ns, array[int] of var bool: es
) = if length(ns) = 0 then false else gecode_dreachable(from,to,root,ns,es) endif;
