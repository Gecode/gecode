predicate gecode_wst(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,array[int] of var bool:es,var int:cost);
predicate fzn_wst(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,array[int] of var bool:es,var int:cost)=gecode_wst(N,E,from,to,weight,es,cost);
