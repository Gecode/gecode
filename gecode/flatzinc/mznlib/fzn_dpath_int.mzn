predicate gecode_dpath(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es);
predicate fzn_dpath(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es)=gecode_dpath(N,E,from,to,source,sink,ns,es);
