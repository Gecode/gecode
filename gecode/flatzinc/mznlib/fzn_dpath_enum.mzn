predicate gecode_dpath(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es);
predicate fzn_dpath(array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es)=
  assert(index_set(from)=index_set(to) /\ index_set(from)=index_set(es),"fzn_dpath: edge array index sets must match") /\
  let { int:N=card(index_set(ns)), int:E=card(index_set(es)), int:lo=enum2int(min(index_set(ns))),
        array[1..E] of int:f=array1d(1..E,[from[e]-lo+1|e in index_set(from)]),
        array[1..E] of int:t=array1d(1..E,[to[e]-lo+1|e in index_set(to)]) }
  in gecode_dpath(N,E,f,t,source-lo+1,sink-lo+1,ns,es);
