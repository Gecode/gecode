# Final bitset validation

Closeout, 2026-09-14: **CHECKED NO CHANGE**. This is neither `ACCEPT` nor
`NOT ACCEPTED` for a new candidate. compact-045 rejected the allocated and
inline bitset candidates and did not adopt a combined mode, so compact-046 has
no changed source to evaluate.

## Source and layout

The admitted HEAD is `41f3bb4cfa9d273bec15654e7be60f5568c0790c`.
Both required production-only comparisons completed successfully with no
output:

```sh
git diff --exit-code 6e3624eafef05467aa03428bdbfe5aab03b13355 HEAD -- . ':(exclude).zdev'
git diff --exit-code 35f9951e3685e9ab8618995907d6d336eb9c81cd HEAD -- . ':(exclude).zdev'
```

The first proves byte identity to the selected production baseline. The second
proves that compact-045 and its closeout commit changed only `.zdev` records.
Production remains the single nullable-pair backend: `IntVarImp` is 64 bytes,
the null pair pointer selects allocation-free bounds mode, and non-null storage
holds canonical `RangePair` entries. `IntVarImpFwd`, `IntVarImpBwd`, and
`IntVarRanges` are 16 bytes; `IntVarValues` is 24 bytes. Inspection of the
integer variable implementation found no bitset domain mode, candidate switch,
or candidate instrumentation. Unrelated support and propagator bitsets are not
domain backends.

No candidate build/compiler/CPU identity, bitmap capacity, word-clone interval,
candidate RSS, or candidate allocator traffic exists to report. Creating those
facts would require a new candidate and would contradict the checked-no-change
selection.

## Inherited validation and debt

No 303-row campaign, fixed-work benchmark, regression suite, fault suite, or
new binary was run for this closeout. The identical production source inherits
compact-015's sealed historical campaign without reclassifying it: all 303 rows
had identical normalized solution content and search tuples; 284 passed, 14
were credible regressions, 2 were conflicting near-boundary rows, and 3 were
CV-inconclusive. Ten fixed-work iterator and packed-front-movement controls
were also credible regressions.

The September 14 compact-015 waiver permits retaining that source; it does not
turn any regression, conflict, or inconclusive row into a pass. The debt remains
actionable: current pairs still have XOR-relative tell-entry membership,
construction-plus-exact-clone, and first-split instruction costs of about
1.97x, 2.80x, and 13.8x respectively, alongside the historical fixed-work and
303-row losses. Any future source candidate must receive its own full frozen
semantic, runtime, instruction, memory, regression, and fault evaluation under
the brief protocol; it cannot inherit this waiver.

## Classification

`CHECKED NO CHANGE`: production and maintained tests are unchanged, there is no
bitset candidate or instrumentation to accept or reject, and the inherited
fixed-work/XOR debt and waiver remain explicitly unresolved.
