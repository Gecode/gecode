predicate gecode_path(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es);
predicate fzn_path(int:N,int:E,array[int] of int:from,array[int] of int:to,var int:source,var int:sink,array[int] of var bool:ns,array[int] of var bool:es)=gecode_path(N,E,from,to,source,sink,ns,es);
