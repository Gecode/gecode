+++
schema_version = 1
id = "compact-050"
key = "close-refresh-semantic-gaps"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Close refreshed compact-word qualification gaps

## Outcome

Parent compact-domain range tells preserve replacement semantics and XOR-compatible iterator consumption required by the refreshed compact-word qualification.

## Context

The refreshed compact-word qualification found two parent control failures. Replacing {1,3,5} with {1,2,5} through narrow_r changes values but independent mode reports ME_INT_NONE without advisor notification, while dependent mode retains the old values. It also found six independent minus_r cursor mismatches against pinned XOR when one interior removal is followed by an irrelevant suffix, for example [0,4] minus [2,2],[100,110]. Repair these parent semantics before refreshing the child again.

## Boundaries

- Keep this work in the common compact-domain implementation and focused parent tests; do not edit compact-word production code or historical experiment evidence.
- Preserve exact deltas, allocation behavior, ordered-range assumptions, dependent-input safety, and the single-relevant-range subtraction shortcut. Unsupported XOR replacement remains excluded as an oracle.

## Done when

- [x] Equal-cardinality narrow_r replacement publishes the new canonical values, returns ME_INT_DOM, and notifies advisors in independent and dependent modes across representative low, word-boundary, and external-domain bases.
- [x] Independent minus_r consumes iterators exactly like pinned XOR for interior removal followed by irrelevant suffixes, as well as the existing clipping, prefix, endpoint-tie, full-removal, no-op, and multiple-overlap cases, without regressing exact deltas or the zero-allocation clipping shortcut.
- [x] Focused sanitizer, differential, replacement, fault-injection, complete integer, set/integration, and unfiltered repository checks pass on the repaired parent.

## Validation

- Add focused permanent regressions only for these reproduced semantic gaps and run the compact brief's current correctness commands.
- Compare supported range-tell domains, events, advisor deltas, notifications, and iterator positions against the pinned XOR baseline; separately verify replacement with an independent oracle.

## Result

Repaired equal-cardinality range replacement and XOR-compatible independent subtraction read-ahead.

Validation:

- Independent verification passed focused replacement and cursor probes, fresh XOR differential checks, sanitizer and fault checks, complete integer and integration suites, CMake/CTest, and the 54,220-case unfiltered suite; frozen snapshot comparison was equal.
