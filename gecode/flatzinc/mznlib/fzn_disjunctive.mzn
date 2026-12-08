predicate gecode_schedule_unary(array[int] of var int: x,
                                array[int] of var int: p);

predicate fzn_disjunctive(array[int] of var int: s,
                          array[int] of var int: d) =
  assert(index_set(s) == index_set(d),
    "disjunctive: the array arguments must have identical index sets",
    forall (i in index_set(d)) (d[i] >= 0) /\
    if forall (i in index_set(d)) (is_fixed(d[i])) then
      gecode_schedule_unary(
        [s[i] | i in index_set(d) where fix(d[i]) > 0],
        [fix(d[i]) | i in index_set(d) where fix(d[i]) > 0])
    else
      gecode_schedule_unary(array1d(s),array1d(d))
    endif
  );
