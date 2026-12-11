predicate gecode_alternative_optional(var int: s0,
                                      var bool: m0,
                                      var int: d0,
                                      array[int] of var int: s,
                                      array[int] of var bool: m,
                                      array[int] of var int: d);

predicate fzn_alternative(var opt int: s0,
                          var int: d0,
                          array[int] of var opt int: s,
                          array[int] of var int: d) =
  gecode_alternative_optional(
    if is_fixed(s0) /\ absent(fix(s0)) then 0 else deopt(s0) endif,
    occurs(s0), d0,
    [if is_fixed(si) /\ absent(fix(si)) then 0 else deopt(si) endif | si in s],
    [occurs(si) | si in s], d);
