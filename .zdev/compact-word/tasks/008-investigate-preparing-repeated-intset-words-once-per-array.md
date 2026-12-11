+++
schema_version = 1
id = "compact-word-008"
key = "prepared-array-experiment"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-005"]
+++
# Investigate preparing repeated IntSet words once per array

## Outcome

Determine whether a small private prepare-once path reduces array construction cost enough to retain.

## Context

gecode/int/array.cpp repeats _init(home,s) for each IntVarArray/IntVarArgs element. After local construction improvements, eligible word encoding could be O(ranges + variables) instead of O(ranges * variables). This opportunity is unmeasured and absent from initial R16 populations in reviewed Alpha/black-hole runs. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- No global cache, shared mutable domains or public prepared-domain framework. A negative finding completes this investigation; do not force production adoption.

## Done when

- [x] Prototype a private per-construction prepared word used by both array forms, with independent variables and unchanged empty-input/error behavior.
- [x] Compare against the improved standalone constructor over small and larger array lengths, bounds, fragmented words and external pairs; report encoding work, elapsed uncertainty and code/API cost.
- [x] Retain a simple measured improvement or keep the failed prototype as an experiment artifact with a clear rejection; update the brief with the decision.

## Validation

- Check array equality, independent mutation and cloning using existing tests plus focused missing coverage only; inspect setup work and use isolated sequential construction measurements.

## Result

Measure and reject a private prepare-once IntSet array prototype, retaining reproducible experiment evidence while restoring production to baseline.

Validation:

- Independent verifier passed snapshot Wd7dc2c9d5ddceb4d after documentation correction.
- 22 Array/Basic/Dom tests, differential comparison, focused semantics, ASan/UBSan, and pair-buffer failure/retry checks passed.
- 10,584 matched primary samples and 504 matched long-repeat samples were audited; prototype patch applies cleanly to baseline.
