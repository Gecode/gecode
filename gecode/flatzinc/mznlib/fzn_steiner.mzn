predicate gecode_steiner(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,array[int] of var bool:ns,array[int] of var bool:es,var int:cost);
predicate fzn_steiner(int:N,int:E,array[int] of int:from,array[int] of int:to,array[int] of int:weight,array[int] of var bool:ns,array[int] of var bool:es,var int:cost)=gecode_steiner(N,E,from,to,weight,ns,es,cost);
