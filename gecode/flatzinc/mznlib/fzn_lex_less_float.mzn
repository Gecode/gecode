predicate gecode_lex_less_float(array[int] of var float: x,
                                array[int] of var float: y);

predicate fzn_lex_less_float(array[int] of var float: x,
                             array[int] of var float: y) =
  gecode_lex_less_float(x,y);
