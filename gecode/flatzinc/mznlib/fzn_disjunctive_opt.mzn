predicate gecode_schedule_unary_optional(array[int] of var int: x,
                                         array[int] of var int: p,
                                         array[int] of var bool: m);

predicate fzn_disjunctive_opt(array[int] of var opt int: s,
                              array[int] of var int: d) =
  assert(index_set(s) == index_set(d),
    "disjunctive: the array arguments must have identical index sets",
    forall (i in index_set(d)) (d[i] >= 0) /\
    if forall (i in index_set(d)) (is_fixed(d[i])) then
      gecode_schedule_unary_optional(
        [if is_fixed(s[i]) /\ absent(fix(s[i])) then 0 else deopt(s[i]) endif |
          i in index_set(d) where fix(d[i]) > 0],
        [fix(d[i]) | i in index_set(d) where fix(d[i]) > 0],
        [occurs(s[i]) | i in index_set(d) where fix(d[i]) > 0])
    else
      gecode_schedule_unary_optional(
        [if is_fixed(si) /\ absent(fix(si)) then 0 else deopt(si) endif |
          si in s],
        array1d(d),[occurs(si) | si in s])
    endif
  );
