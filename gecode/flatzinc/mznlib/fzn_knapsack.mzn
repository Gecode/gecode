% Preserve flattened MiniZinc knapsack calls for the Gecode backend.

predicate gecode_knapsack(array[int] of int: w,
                          array[int] of int: p,
                          array[int] of var int: x,
                          var int: W,
                          var int: P);

predicate fzn_knapsack(array[int] of int: w,
                       array[int] of int: p,
                       array[int] of var int: x,
                       var int: W,
                       var int: P) =
  gecode_knapsack(array1d(w), array1d(p), array1d(x), W, P);
