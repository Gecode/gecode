predicate gecode_dwst(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,var int:root,array[int] of var bool:es,var int:cost);
predicate fzn_dwst(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,var int:root,array[int] of var bool:es,var int:cost)=gecode_dwst(N,E,from,to,weight,root,es,cost);
