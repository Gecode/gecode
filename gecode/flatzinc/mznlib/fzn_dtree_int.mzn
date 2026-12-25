predicate gecode_dtree(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:root,array[int] of var bool:ns,array[int] of var bool:es);
predicate fzn_dtree(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:root,array[int] of var bool:ns,array[int] of var bool:es)=gecode_dtree(N,E,from,to,root,ns,es);
