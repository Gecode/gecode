predicate gecode_nooverlap(array[int] of var int: x,
                            array[int] of var int: w,
                            array[int] of var int: y,
                            array[int] of var int: h,
                            bool: strict);

predicate fzn_diffn_nonstrict(array[int] of var int: x,
                              array[int] of var int: y,
                              array[int] of var int: dx,
                              array[int] of var int: dy) =
    gecode_nooverlap(x,dx,y,dy,false);
