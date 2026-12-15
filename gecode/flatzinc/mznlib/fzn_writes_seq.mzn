predicate gecode_writes_seq_offset(array[int] of var int: I, int: offset, array[int] of var int: P,
                                   array[int] of var int: V, array[int] of var int: O);

predicate fzn_writes_seq(array[int] of var int: I, array[int] of var int: P,
                         array[int] of var int: V, array[int] of var int: O) =
  gecode_writes_seq_offset(I,if length(I) = 0 then 1 else min(index_set(I)) endif,P,V,O);
