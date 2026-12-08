predicate gecode_dtree(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:root,array[int] of var bool:ns,array[int] of var bool:es);
predicate fzn_dtree(array[$$E] of $$N:from,array[$$E] of $$N:to,var $$N:root,array[$$N] of var bool:ns,array[$$E] of var bool:es)=
  if length(ns) = 0 then false else
  let { int: lo = enum2int(min(index_set(ns))) } in
  gecode_dtree(length(ns),length(es),
               [enum2int(from[e])-lo+1 | e in index_set(from)],
               [enum2int(to[e])-lo+1 | e in index_set(to)],
               enum2int(root)-lo+1,ns,es)
  endif;
