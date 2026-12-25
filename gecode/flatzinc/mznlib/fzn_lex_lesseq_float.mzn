predicate gecode_lex_lesseq_float(array[int] of var float: x,
                                  array[int] of var float: y);

predicate fzn_lex_lesseq_float(array[int] of var float: x,
                               array[int] of var float: y) =
  gecode_lex_lesseq_float(x,y);
