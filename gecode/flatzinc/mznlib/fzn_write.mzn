predicate gecode_write_offset(array[int] of var int: I, int: offset, var int: i, var int: v,
                              array[int] of var int: O);

predicate fzn_write(array[int] of var int: I, var int: i, var int: v,
                    array[int] of var int: O) =
  gecode_write_offset(I,if length(I) = 0 then 1 else min(index_set(I)) endif,i,v,O);
