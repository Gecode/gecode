+++
schema_version = 1
id = "compact-038"
key = "compare-live-range-window"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-033"]
+++
# Evaluate a movable live window for ordered range buffers

## Outcome

Measured mutation histories establish whether a head offset removes meaningful packed-array movement without sacrificing small-domain or clone performance.

## Context

Current gq_full moves every retained range after a prefix cut; nq singleton deletion moves the following suffix. Repeated front deletions can move Theta(R squared) pairs, while old XOR unlinks first nodes locally. compact-031 removed duplicate split copying but deliberately excluded offsets. A live window at base+head would preserve contiguous ordered iteration and allow clone-time compaction. Its apparent four-byte metadata fit needs compiler proof, and large synthetic deletion ratios do not establish model importance.

## Boundaries

- First use measured position/lifetime counts to estimate the model contribution. If negligible, complete with a quantified rejection and no prototype; otherwise implement one disposable head-offset variant.
- Keep allocation base separate from live beginning; define head/tail capacity, rebasing when growth needs space, contraction and exact-live clone reset. Bounds remain inline. Count all rebase/copy traffic across mixed histories.
- Preserve ordered packed live ranges, independent clones and bounded alias-safe writer rescue. Do not claim arbitrary middle deletion becomes constant-time.
- Do not introduce gap trees, chunked containers or packed-memory-array machinery without a demonstrated large-domain need. Leave production adoption to integration.

## Done when

- [x] Report whether repeated front operations have enough weight to justify the extra metadata/indexing; distinguish lookup, discarded-width accounting and survivor movement.
- [x] If prototyped, verify layout and compare alternating front-delete/split, middle/tail edits, collapse, dependent writers, first post-clone growth, scans and clone-born/split-evolved histories.
- [x] Measure parent/XOR model controls and restoration points, including stranded head capacity, rebases, allocation/high-water and instructions. Preserve useful read/clone gains.
- [x] Record a supported retain/reject conclusion and complete head-aware access/free/clone rules; leave production unchanged.

## Validation

- Reuse existing public domain/order/event/delta/clone and affected fault checks plus disposable stateful comparison. No maintained private-layout tests.
- Use worst-case scaling probes to verify the claimed improvement and measured model histories to establish relevance.

## Result

Rejected a movable live window after measured histories bounded all packed-pair movement below 0.4 pair per tell; retained the full hypothetical head-aware design rules without changing production.

Validation:

- Independent verifier passed the report arithmetic, source claims, ownership rules, and rejection decision.
- Report retained byte-exact at SHA-256 64d840e5834341bdd6ada842063a62341fc331384369d120d1934c4e5df93e11.
- Work-context snapshot W18360d32c212bbda compared equal before retention; production and maintained tests were unchanged.
