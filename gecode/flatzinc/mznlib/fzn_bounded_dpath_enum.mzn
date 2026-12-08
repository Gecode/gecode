predicate gecode_bounded_dpath(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es,var int:cost);
predicate fzn_bounded_dpath(array[int] of int:from,array[int] of int:to,array[int] of int:weight,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es,var int:cost)=
  assert(index_set(from)=index_set(to) /\ index_set(from)=index_set(weight) /\ index_set(from)=index_set(es),"fzn_bounded_dpath: edge array index sets must match") /\
  let { int:N=card(index_set(ns)), int:E=card(index_set(es)), int:lo=enum2int(min(index_set(ns))),
        array[1..E] of int:f=array1d(1..E,[from[e]-lo+1|e in index_set(from)]),
        array[1..E] of int:t=array1d(1..E,[to[e]-lo+1|e in index_set(to)]),
        array[1..E] of int:w=array1d(1..E,[weight[e]|e in index_set(weight)]) }
  in gecode_bounded_dpath(N,E,f,t,w,source-lo+1,sink-lo+1,ns,es,cost);
