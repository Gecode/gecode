+++
schema_version = 1
id = "compact-037"
key = "compare-small-span-bitmap"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-033"]
+++
# Compare a one-word domain mode with ordered range storage

## Outcome

A bounded-span prototype determines whether allocation-free bit operations improve small fragmented domains while preserving ordered public iteration.

## Context

Alpha declares letter values 1..26 in examples/alpha.cpp; black-hole x/y use 0..51 in examples/black-hole.cpp. A 64-bit word can represent these spans even when splitting is common, while arbitrary integer spans still need ranges. Ordered set-bit/run extraction is compatible with sorted public domains and differs from unordered Compact-Table swapping. The OR-Tools original CP solver SmallBitSet in https://raw.githubusercontent.com/google/or-tools/stable/ortools/constraint_solver/expressions.cc is algorithmic inspiration only; Gecode restores state by copying/recomputation, not trailing.

## Boundaries

- Prototype one inline word plus an explicit base/span rule and existing arbitrary-span range fallback. This is independent of narrow-width IntVar types and does not authorize that deferred project.
- Preserve allocation-free bounds, current object footprint if feasible, exact events/deltas and ordered forward/backward ranges and values. Define a simple entry policy and avoid repeated representation conversion on ordinary tells.
- Handle signed offsets, empty/assigned/full-word states, boundary shifts and bit-scan preconditions without undefined behavior. Dependent iterators must continue to observe the required old domain.
- Do not combine other new modes or transplant trails/reversible metadata. Keep this a disposable comparison; production adoption belongs to integration.

## Done when

- [x] Validate layout and all query, scalar, six iterator-tell, clone and iteration paths, including span 1/63/64/65, negative bases and integer-limit endpoints.
- [x] Measure actual eligible-domain lifetimes, word mutation versus run-extraction cost, metadata/dispatch work, conversions, cloning and recomputation; retain wide-range and bounds-heavy controls.
- [x] Report results against current compact and XOR and provide a design-level comparison with inline pairs using the shared histories; do not infer overall wins from Alpha alone.
- [x] Record a retain/reject recommendation and sufficient arithmetic, ownership, iterator and conversion details for reproduction; leave production unchanged.

## Validation

- Use existing domain/iterator/advisor/consumer/clone checks and disposable differential cases; no new maintained tests before adoption.
- Inspect generated bit operations and iterator code on the measured architecture. Do not claim x86-64 or cache wins without corresponding evidence.

## Result

Rejected the ABI-neutral one-word domain mode after complete disposable semantic, boundary, fault, code-generation, fixed-work, iterator, model, and memory comparisons showed decisive hot-path and reified black-hole regressions.

Validation:

- Independent verifier extracted and replayed all 15 embedded patches, harnesses, counters, and analyzers against clean HEAD.
- The candidate preserved 64/8 IntVarImp and iterator footprints and matched a 242443-byte differential corpus across limit arithmetic, queries, scalars, conversions, clones, deltas, aliases, and all six iterator families.
- Focused Release, proportional ASan/UBSan, and candidate-specific PairBuffer/Advisor/Propagator/Brancher fault checks passed.
- Reified black-hole regressed retired instructions by 13.986% to 17.119% and wall time by 6.069% to 12.783%; fixed-work also exposed construction, extraction, dependent-path, and code-size costs.
- Verified report .zdev/compact/background/compact-037-investigation-report.md has SHA-256 ae4e2c3531bb28010baf5e2575678812a2fb913eb72dafcc16c978a9bcb6c110 and is indexed from the area brief.
