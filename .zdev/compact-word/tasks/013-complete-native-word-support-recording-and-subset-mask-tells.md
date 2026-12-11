+++
schema_version = 1
id = "compact-word-013"
key = "native-word-support-mask-tell"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-011"]
+++
# Complete native word support recording and subset-mask tells

## Outcome

Produce a complete DomEq word support path from value enumeration through physical support-mask recording to an allocation-free internal domain tell, with reproducible evidence for combined evaluation.

## Context

Use the preceding task’s correctness-qualified traversal candidate, whether retained in production or supplied as a reproducible patch/revision; applying that retained candidate is part of this task, not a hidden prerequisite. In gecode/int/linear/int-dom.hpp, SupportIter::init currently allocates SupportSet by x.size(), support() records p, and SupportSet::tell reconstructs values through ResultIter and Values::ToRanges before narrow_r. Both positive and negative iterators share this machinery. DomEq currently collects all supports before any tell. Read gecode/int/linear/post.hpp's normalize and its posting callers to verify that duplicate variables are merged before DomEq receives its views. IntVarImp::commit_word already updates cardinality, normalizes a one-run result to bounds, classifies events and notifies advisors; it is private and its generic delta defaults matter to compatibility.

## Boundaries

- Use physical support bits indexed by c minus the captured base only for word-backed views; retain the existing rank-based SupportSet and tell fallback for bounds and pairs. Do not materialize word support as ranges or allocate an auxiliary word support bitset.
- Keep the new tell internal and explicitly subset-only. It is not a change to narrow_r's replacement contract, a public modeling feature, a new admission rule or a broad propagator rewrite. Preserve IntVarImp and general iterator sizes.
- Keep all enumeration before mutation and verify alias normalization from actual callers rather than assuming distinct views. If that invariant does not hold at a supported entry point, resolve it locally before using snapshot-relative masks; do not silently restore removed values or reuse stale storage.
- Correctness is a hard gate; performance remains finite experimental evidence. Use an initial candidate and at most one evidence-led revision, two reversed measurement rounds and at most one longer ambiguity-resolving repeat. Preserve a correctness-qualified reproducible candidate even without a standalone target win, and defer the design decision to combined evaluation.

## Done when

- [x] At word support initialization, capture base and original domain bits once and start an empty supported mask. Record each support at c-base using that immutable coordinate system, for both positive and negative iteration; never confuse physical bit offsets with ascending ranks. Recognize all-supported by equality with original bits, not by a full 64-bit mask or cardinality alone. Remove rank-maintenance work from word-only support where it has become unused; preserve ranks for ordinary fallback paths.
- [x] Word support collection avoids the Region allocation of the rank bitset and tell reconstruction through ResultIter/ToRanges. The nonword support path remains efficient, with no unnecessary word-mask setup or per-value work beyond justified dispatch. Shared SupportSet changes are validated for both coefficient signs and mixed-mode equations.
- [x] The internal mask tell documents its base/domain snapshot and subset preconditions, validates them in focused tests and debug assertions without redundant release-path checks, handles empty support as failure and identical support as no change, and applies a proper subset directly through existing word finalization with current old bounds/cardinality. It preserves domain values, cached size, word-to-bounds collapse, events and advisor deltas of the existing support tell, including generic delta behavior where that is the contract; it never admits values absent from the input domain.
- [x] Complete DomEq checks cover no support, all support, a single supported value, a contiguous retained run, fragmented supports, endpoint removal and interior holes on shifted and negative-base words, with both coefficient signs and both Val widths. Confirm enumeration-before-tells and normalization of duplicate/cancelling input terms through the posting path.
- [x] Retain independently checked complete-consumer results, source/build pins and the exact full-path candidate, comparing the preceding traversal-only candidate and the task baseline. Record time, instructions and relevant Region/support allocation work for word, long-run, bounds, pair and mixed inputs, with generated-code evidence for fallback overhead. Clearly identify interactions with admission and external element costs for the later combined evaluation. If the full-path prototype is removed from production, preserve its complete applicable patch or source revision and build/replay commands so combinations remain runnable.

## Validation

- Run existing integer and domain-linear equality tests and focused assertion/sanitizer checks. Extend retained diagnostics only for missing physical-mask, event/delta or alias cases; compare complete propagated domains/events against an independent support oracle and the previous rank-based path before measuring.
- Use the existing advisor probe style to verify empty/no-op/proper-subset tells, bounds collapse and actual delta semantics. Check no invalid 64-bit shifts or scan-on-zero and that c-base is computed safely before narrowing the offset.
- Measure complete DomEq initialization, support enumeration/recording and resulting tells, not only reset/adjust. Use sequential matched measurements and inspect generated complete-caller code for both signs and fallback modes. Record limitations and carry the candidate forward; do not repeat the full model/adoption campaign in this task.

## Result

Completed native physical support-mask recording and internal subset-mask tells for word-backed DomEq domains, retaining the qualified candidate for combined evaluation.

Validation:

- Independent Sol-low verification passed at snapshot Wbfcf88e3b86bafdf.
- Release and ASan/UBSan validation passed: 73 regression groups, 320 support/advisor cases, 64 complete-mask cases, 30 alias cases, and 63,252 traversal cases.
- Two reversed measurement rounds and allocation/codegen audits are retained in misc/compact-inline-word/task013/.
