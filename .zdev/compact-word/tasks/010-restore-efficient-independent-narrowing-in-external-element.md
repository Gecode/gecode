+++
schema_version = 1
id = "compact-word-010"
key = "specialize-external-narrowing-execution"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Restore efficient independent narrowing in external Element consumers

## Outcome

Remove avoidable nonword narrowing overhead from complete Element propagation, or leave a bounded, measured diagnosis that identifies the remaining repair without discarding the combined word design.

## Context

Read the area brief and [task-009 evidence](../../../misc/compact-inline-word/task009/README.md). External value-only Element propagation regressed about 23% against pairs although both domains remained external. Start at gecode/int/element/int.hpp: the value-only branch calls prune_val(), builds ToRanges<IterIdxUnmark>, and calls x0.narrow_r(home,ir,false). Follow gecode/int/var-imp/int.hpp narrow_r, narrow_ranges and narrow_ranges_nonword and their declarations in gecode/int/var-imp.hpp. The child introduced an ordinarily outlined nonword helper whereas pair narrow_ranges is forceinline. Current diagnosis finds a 336-byte helper frame, a runtime depends branch despite the false argument, and iterator state passed through the stack. Reconfirm these details in the newly pinned build. The external pruning loop is already specialized in generated code; do not presume repeated cursor-mode tests explain its cost. The task-009 codegen collector retains callers and pruning helpers but omits the narrowing helper bodies, so extend the focused collection to include those callees.

## Boundaries

- Keep this repair at the word/nonword narrowing execution boundary. Do not redesign Element support lists or introduce a public API, general dispatch framework, or blanket forceinline annotations. Preserve dependent-input visibility, replacement behavior, exact events/deltas, and allocation/ownership rules.
- Preserve the public runtime API. Choose between a private compile-time dependency specialization and narrowly targeted inlining from complete-caller evidence; do not force-inline every writer.

## Done when

- [x] Pin the pre-change child and current pair control with matched Release flags and variant-local headers/libraries; confirm the external value-only source-to-call path, helper frame, depends branch, iterator loads/stores, and already-specialized pruning loop.
- [x] Implement the smallest justified specialization, starting with a private compile-time dependency choice or selective inlining. Compare one alternative only if generated code shows a remaining call/spill or code-size problem. Show whether the known-false caller loses dependent-only work and unnecessary iterator spills, including transferred caller stack/code-size cost; a helper disappearing by name is insufficient.
- [x] Compare complete Element status calls for external index/value/both changes and the existing bounds/word controls, retaining absolute time, instructions, equal work/results and variation in two reversed collection rounds. Keep initialization and external mutation outside timing as in the existing diagnostic.
- [x] If specialization does not explain or repair the regression, inspect the remaining caller/callee chain and perform one bounded contrast targeting the largest observed residual cost (for example selective pruning-helper inlining only when call/spill evidence supports it). Record what changed and what remained. A local regression or inconclusive timing triggers this diagnosis and later combination evaluation, not rejection of unrelated word work.
- [x] Retain the justified experimental repair, or preserve a correct mixed-result prototype as an applicable patch/source revision with build/replay commands for combined evaluation. If evidence contradicts the mechanism, explain the failed hypothesis and next bounded contrast. Follow the brief’s combined-decision rules; repair or remove semantically faulty code before completion.

## Validation

- Reuse misc/compact-inline-word/task009/element.cpp and the existing run-element.py measurement method in a new task output directory; update only the small runner/collector pieces needed to use newly pinned builds and include outlined narrowing bodies. Retain complete propagate, prune_val/prune_idx and relevant narrowing disassembly for both signed-char and short Element specializations.
- Run the existing Int::Basic, Int::Dom and Int::Element selections and child/pair differential before timing; check all nine Element diagnostic cases against its scalar relation oracle. No new regression tests are expected for a pure execution-shape change. Add one focused semantic test only if investigation exposes an uncovered behavior; if buffer or ownership logic changes, also run the existing relevant assertion/sanitizer and fault checks.
- Record bounded findings and runnable reproduction commands under a new misc/compact-inline-word evidence directory, linking the result from the brief. Timing jobs run sequentially; residual costs and uncertainty feed the combined evaluation.

## Result

Retained private dependency specialization and bounded Element diagnosis; the external value-only regression persists, with validated inlining alternatives preserved for combined evaluation.

Validation:

- All five variants passed 132 selected tests and the 546-line differential.
- All nine Element cases matched the scalar oracle across two reversed primary and residual timing rounds.
- Independent verifier passed snapshot Wd00d8b8b53a8a6a7 with no validation writes.
