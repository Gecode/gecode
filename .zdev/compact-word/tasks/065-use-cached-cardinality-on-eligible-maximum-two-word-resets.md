+++
schema_version = 1
id = "compact-word-065"
key = "reuse-two-word-rank"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-059"]
+++
# Use cached cardinality on eligible-maximum two-word resets

## Outcome

Negative two-word SupportIter resets use the cached final rank when no cutoff is needed, avoiding redundant masks and popcounts without changing seek arithmetic.

## Context

Read the current follow-up brief and task048/round10 and task049 repairs. In the retained gecode/int/linear/int-dom.hpp, negative int reset around449–470 and long-long reset around687–701 copy the two masks, start from x.max(), possibly seek a cutoff, then mask/popcount both words to obtain the final support rank. When the maximum already satisfies the residual bound, the full snapshot is unchanged and its last rank is x.size()-1. Prior actual emitted int code retained masks and both counts on this path. Preserve the different int and long-long arithmetic: int's bounded binary multiply/add seek is deliberate, while long-long uses guarded signed quotient handling. next_two_value and p's rank are coupled.

## Boundaries

- No added iterator fields, wider arithmetic everywhere, unconditional int division, representation changes or int/long-long template unification.
- Only skip work on a proved no-cutoff full-snapshot branch; retain cutoff masking and rank calculation where the subset changed.
- Keep the task046 external vectorization and all one-word/bounds/external fallback behavior. Retain an independent candidate-relative patch.

## Done when

- [x] Implement the no-cutoff fast path for both relevant arithmetic types, using cached cardinality minus one and the unchanged full mask snapshot.
- [x] Show the cutoff and no-cutoff branches produce identical ordered values, support ranks and residual updates to the baseline, including holes and crossing the64/128 boundary.
- [x] Inspect complete int and long-long DomEq callers to verify skipped masks/counts on the intended branch and report any frame/code-size change on fallback paths.
- [x] Provide exact replay commands and patch application order for the later comparison; do not mark runtime benefit as established.

## Validation

- Reuse the complete int/long-long DomEq matrix from tasks048/049 and domain/iterator probes: both signs of coefficient, negative bases, first/last representable values, holes, cutoff on either half and no eligible value.
- Use assertion and UBSan checks for zero/full-width masks, signed multiplication/division limits and rank underflow; retain existing event/dependent tell checks.
- Add only a missing no-cutoff-versus-cutoff semantic case if existing probes do not distinguish these branches; no new benchmark family.

## Result

Retained an independent cached-cardinality fast path for both negative two-word resets, preserving cutoff arithmetic and shared value consumption, with recoverable fixture sources and complete caller evidence.

Validation:

- Independent full review plus one bounded replay-source correction and fresh focused recheck PASS at Waa26dd202482c139. Fresh 1297-file reconstruction and isolated reset patch replay pass; task064 is not stacked.
- All 60 original executions (15 probes before/after in Release and assertion/ASan/UBSan) pass, including 2304 rank cases and 48 local complete DomEq cases. Corrected retained wrappers pass 12 affected executions; actual changed-header/local-body/vtable/library bindings verified. All substantial work serial at priority 15; no measurements.
- No-cutoff callers bypass masks and both rank popcounts; int and long-long bodies each grow 12 bytes, frames unchanged at 576 and 176 bytes; copied traversal remains identical. Ruff, ty and formatting pass. The staged whitespace check reports four trailing-space lines in verbatim diagnostic output in validation.txt; those bytes are preserved. Four unchanged analyzer warnings, Apple arm64 coverage and disabled Darwin leak checks remain explicit; runtime benefit and screening readiness unestablished.
