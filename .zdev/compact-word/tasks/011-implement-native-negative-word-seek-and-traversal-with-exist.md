+++
schema_version = 1
id = "compact-word-011"
key = "native-negative-word-traversal"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Implement native negative word seek and traversal with existing support ranks

## Outcome

Produce a correctness-checked native word traversal candidate for Linear::NegSupportIter while retaining the current rank-based support representation, with bounded evidence suitable for later combined evaluation.

## Context

Read the updated area brief and misc/compact-inline-word/task009/README.md as historical evidence, not as authority for its superseded local performance gates. Start in gecode/int/linear/int-dom.hpp: negative reset currently decodes backward runs, skips ranges while updating p, then skips values arithmetically; adjust preserves arithmetic within runs. SupportSet indexes ascending value rank, not bit position. IntVarImp stores a uint64_t _bits with arbitrary _base, but word_mode and storage are private. The source seams are gecode/int/var-imp.hpp, var-imp/int.hpp and Support's int-type.hpp; use a small internal snapshot access seam rather than teaching every iterator another mode.

## Boundaries

- Keep support recording and tells rank-based in this task. Preserve the 64-byte IntVarImp, general iterator sizes, public modeling API, pair/bounds traversal, and allocation-free word seek. Do not change admission policy or redesign DomEq enumeration.
- Use existing Support bit operations and portable contracts; add a narrowly needed primitive only when the consumer requires it. Do not introduce a generic cursor or backend framework.
- Correctness is a hard gate. Local speedup size is evidence, not an acceptance threshold: no mandatory 20% win and no rejection of the whole design for inherited or unrelated regressions. Keep reproducible candidates available for the later combined comparison. Limit local tuning to the initial candidate and at most one evidence-led revision; use one longer reversed repeat only to resolve overlapping results, then report uncertainty.

## Done when

- [x] Native negative reset/adjust traverse word values directly, preserve emitted values, ascending support ranks p, early rejection and the residual d on success and failure, and leave bounds/pair behavior intact. Rank initialization counts actual set bits, including holes skipped by a threshold; adjust advances one domain value at a time.
- [x] Threshold handling is correct for signed residuals, arbitrary negative bases, non-unit negative coefficients and both int and long long Val instantiations. Avoid overflowing subtraction/negation, invalid shifts and zero-bit scans; inspect whether any threshold division is paid in the hot path rather than blindly replacing the existing cheap comparisons with division.
- [x] Long contiguous runs retain cheap arithmetic value progression or a measured equivalent; fragmented words avoid repeated run materialization. Generated complete-caller code establishes where dispatch, bit scans and any divisions occur, including bounds/pair fallback costs.
- [x] A retained diagnostic independently checks values, ranks and residual evolution across reset/adjust, including impossible residuals, holes, threshold endpoints and terminal failure. Existing domain-linear and integer tests pass; add permanent tests only for an uncovered semantic case.
- [x] Record pinned source/build settings, the exact candidate or patch, semantic checks and absolute time/instruction results for the existing negative-support wrapper and complete DomEq caller with word, long-run, bounds and external controls. Distinguish candidate-caused changes from task009's inherited element/control costs and leave a clear candidate for the support-mask task and combined evaluation. If production retention is not justified, retain a directly applicable patch or source revision with build/replay commands; rank-maintenance cost is not a reason to abandon the full physical-mask follow-up.

## Validation

- Use task009's retained build/validation and targeted-review cursor drivers as starting points; extend only the focused diagnostic needed to expose rank and residual correctness, with an independent value-domain oracle. Check both Val widths, coefficients -1 and non-unit negatives, shifted/negative-base words and both ends of the 64-bit span.
- Run existing Int::Basic/Int::Dom and affected domain-linear equality tests plus assertion/sanitizer checks appropriate to the new internal access and bit arithmetic. No new broad test framework or allocation campaign is needed unless allocation/ownership changes.
- Inspect generated NegSupportIter and complete DomEq code and run sequential matched before/after measurements in two reversed rounds. Keep setup out of isolated timing, verify semantics first, and record allocations in the native seek path. Full model acceptance and admission comparisons belong to the later combined evaluation.

## Result

Retained correctness-checked native negative word traversal with ascending support ranks; fragmented-word complete DomEq improves, while mixed fallback and long-run results remain for combined evaluation.

Validation:

- Fresh oracle checks covered 59,768 iterator cases plus 3,484 wide signed-residual cases.
- Existing regressions, 546-line differential, complete DomEq checks, assertions, ASan/UBSan, layouts, and allocation probes passed.
- Independent verifier passed snapshot W608dd1fefc773866 with 380 primary and 220 longer-repeat measurement rows intact.
