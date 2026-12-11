+++
schema_version = 1
id = "compact-word-041"
key = "finish-simple-bounds-tells"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-039"]
+++
# Finish simple bounds iterator results without general storage work

## Outcome

A measured bounds-only result path removes avoidable general finalization from simple iterator tells while preserving their exact public behavior, or establishes why the bounded candidate is not useful.

## Context

Task030 repaired changed scalar endpoints; task031 recognizes simple short-bounds results but still calls general set_interval. M024/M028 remain about 142 versus 78 XOR instructions per unit in task036. Read ../../../misc/compact-inline-word/task030/README.md, task031/README.md and task036/README.md. Begin at narrow_ranges/inter_ranges_nonword/minus_ranges_nonword in gecode/int/var-imp/int.hpp and set_interval in int.cpp. Wide bounds still take general writer paths for simple results.

## Boundaries

- Preserve iterator stopping, last-increment old-owner visibility, adjacent-range handling, outside-owner replacement and equal-cardinality replacement. Iterator tells use their existing unknown delta; do not substitute scalar lq/gq exact-delta notifications.
- No storage-layout, admission or capacity-policy change; no blanket inlining of notification or new public API. Apply the brief's mixed-result retention rule.

## Done when

- [x] Use a small narrow_r-only caller alongside the existing multifamily driver to determine whether task036's extra four instructions persist outside its driver layout. This contrast informs the experiment; inability to attribute those four instructions does not prevent testing a distinct source-supported finalization change.
- [x] Implement and measure a private known-bounds finalization path that updates endpoints/cardinality and computes NONE/VAL/BND without sparse freeing/reset work. Keep input consumption complete before publishing dependent results.
- [x] Cover one-interval results from short and wide bounds in the relevant range/value adapters without introducing speculative read-ahead or masking wide values. Separate interval recognition from finalization in the measurements where needed to attribute a regression.
- [x] Compare no-op, singleton, one interval, touching inputs, fragmented fallback and replacement cases, including negative/limit values. Inspect complete optimized callers, frames and executed work; report both the remaining XOR gap and any pair/word fallback cost.
- [x] Retain the correct useful component in experimental source or as a reproducible patch for screen-common-path-combination. A negative isolated timing alone does not discard it; a no-change conclusion explains the contradicted mechanism and preserves unresolved regressions.

## Validation

- Reuse Int::Basic/Int::Dom, task031's semantic matrix and existing delta/stopping/alias/replacement probes. Add a maintained case only for a demonstrated missing contract.
- Use assertion ASan/UBSan checks for changed transition paths and existing allocation-failure probes if ownership behavior changes.
- Run focused M024/M028 and neighboring six-family short/wide controls, plus complete radiotherapy/black-hole consumers. Keep semantic preflight and uninstrumented cost builds.

## Result

Retained private bounds finalization and short/wide interval recognition with measured local gains, preserved fallback regressions, and allocation-failure recovery

Validation:

- Independent whole-task verification passed at Wffa299afaf39dfa0; equal snapshot normalized ignored bytecode validation marker
- Basic/Dom, 660-row matrix, 2196 bounds cases, ASan/UBSan, 24 stock faults and 45 focused failure/retry cases pass
- zdev check, evidence formatting and matched component/consumer measurements pass; no qualification claim
