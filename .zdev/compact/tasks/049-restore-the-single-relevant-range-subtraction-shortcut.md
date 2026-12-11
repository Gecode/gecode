+++
schema_version = 1
id = "compact-049"
key = "minus-single-relevant-range"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Restore the single-relevant-range subtraction shortcut

## Outcome

Independent minus_r preserves XOR exact deltas and avoids needless pair allocation when only one removal range overlaps the domain.

## Context

In gecode/int/var-imp/int.hpp, minus_r only takes its scalar shortcut when the whole iterator is exhausted. On [0,10] with [0,2],[100,110], XOR reports [0,2] without allocation while current pairs use a generic delta and allocate. See [shared analysis](../background/compact-word-development-plan.md). This is a common pair fix and belongs here before the compact-word child refreshes.

## Boundaries

- Preserve input consumption, ordered range assumptions and dependent paths. Skip irrelevant prefixes as XOR does; do not alter pair capacity policy or word-only code.
- Keep historical completed tasks and acceptance waivers unchanged.

## Done when

- [x] The one-relevant-range shortcut recognizes an exhausted iterator or remaining ranges beyond the domain after skipping irrelevant prefixes.
- [x] Public domains, events, exact advisor deltas and iterator consumption match XOR for lower/upper clipping, full removal, irrelevant ranges and genuine multiple overlaps; the clipping example does not allocate pair storage.

## Validation

- Add focused advisor/consumption regressions for the missing case, including irrelevant prefixes and suffixes; run existing Int::Basic/Int::Dom and differential checks.
- Run the broader integer/integration/full-suite checks required by the compact brief; use allocation diagnostics on the reported clipping case and applicable fault checks.

## Result

Restored the independent minus_r single-relevant-range shortcut after irrelevant-prefix consumption, preserving exact clipping deltas and XOR iterator positioning without pair allocation.

Validation:

- Independent verification passed focused and complete integer checks, Set/Int integration, the differential corpus, all 24 fault tests, a dedicated zero-allocation probe, corrected clone/recomputation smoke, CMake/CTest, and the 54,196-case unfiltered suite; frozen snapshot comparison was equal.
