+++
schema_version = 1
id = "compact-012"
key = "stream-iterator-tells"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Restore streaming in-place iterator tells

## Outcome

All six range/value iterator tell families use compact streaming algorithms that preserve the old XOR-list algorithms' consumption and event behavior without materializing iterator input or snapshotting the complete old domain.

## Context

Compact-011 source coverage found eager Region acquisition on iterator tells and a double materialize/snapshot path for dependent intersection. Rework the tells in gecode/int/var-imp/int.hpp and their helpers in gecode/int/var-imp/int.cpp using the corresponding main-branch XOR-list implementations as the algorithmic reference. The valid compact shapes differ by aliasing: dependent narrow consumes its iterator directly into separate final storage; dependent inter/minus retain the old Inter/Diff and ToRanges compositions; all dependent paths keep the old domain readable while streaming the final result. Independent intersection writes behind its read cursor, while independent subtraction retains only its small overwrite frontier.

## Boundaries

- Cover narrow, inter, and minus for both range and value iterators as one coherent tell-family change.
- Do not use lazy Region construction as the normal solution: none of the six tell paths may materialize the complete iterator input or snapshot the complete old domain.
- Independent intersection writes behind its source cursor; independent subtraction protects only one or two frontier pairs and performs one memmove of the untouched suffix after the external iterator ends.
- Dependent narrow consumes its iterator directly into separate final storage; dependent inter and minus preserve the old Inter/Diff iterator compositions, including ToRanges for value iterators; all keep the old domain readable until the streamed final result is complete.
- Remove ScratchRanges, snapshot_pairs, and materialized-result helpers if no specifically justified exceptional caller remains.
- Preserve generic iterator deltas, exact modification events, canonical pair ordering, bounds-mode null storage, and dependent alias safety.
- Do not add a general container or retain profiling instrumentation.

## Done when

- [x] The six iterator tell families do not construct Region-backed scratch objects, materialize iterator input, or snapshot the complete current domain on their supported paths.
- [x] Independent intersection writes safely behind its read cursor, and independent subtraction protects only the overwrite frontier and moves the untouched suffix once after source exhaustion.
- [x] Dependent inter and minus stream through the old iterator compositions into final storage without a materialized input plus old-domain snapshot.
- [x] Existing focused iterator, event, clone, and recomputation tests pass, including prior ordering and unread-source overwrite regressions.
- [x] Representative source coverage or counters confirm zero removed materialization, snapshot, and Region calls in the designated model cases.

## Validation

- Build the optimized candidate and the focused integer test binary.
- Run the focused IntVar iterator, dependent tell, event, clone, and recomputation tests.
- Run sports-league, black-hole, Steiner, Sudoku, and multi-bin-packing comparisons with identical semantic tuples.
- Compare retired instructions and runtime against compact-011 and the pinned XOR baseline for the affected cases.

## Result

Restored streaming compact iterator tells with bounded frontier protection and detached alias-safe result storage.

Validation:

- Release build passed.
- Int::Basic passed 20 iterations and Int::Dom passed 3 iterations.
- Sports League, Black Hole, Steiner, Sudoku, and Multi Bin Packing produced solutions; Sports League and Black Hole matched solution, node, and failure tuples across restoration settings.
- Independent verification passed at snapshot Wb495500a8a34185e.
