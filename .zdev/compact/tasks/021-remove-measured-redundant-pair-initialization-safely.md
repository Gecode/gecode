+++
schema_version = 1
id = "compact-021"
key = "audit-pair-initialization"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "normal"
blocked_by = ["compact-020"]
+++
# Remove measured redundant pair initialization safely

## Outcome

Pair allocation, growth and cloning do no avoidable initialization work that survives optimization, while every read remains initialized.

## Context

RangePair's default constructor writes min=0,max=-1; Space::alloc constructs all capacity entries and Space::realloc copies the old capacity then initializes the added slots. Constructors and clones subsequently overwrite live pairs. Source alone does not show which stores the optimizer removes. Removing the default writes alone is unsafe because growth can copy slack or partially emitted output.

## Boundaries

- Inspect optimized code and measure first. Keep the current implementation if redundant writes disappear or removing them does not produce a credible benefit.
- If warranted, replace growth with a private allocation/copy path whose copy extents contain exactly initialized elements, or keep initialization. Prove those extents for ordinary live pairs, partially emitted output, protected unread suffix and slack. Do not combine an uninitialized default constructor with typed Space::realloc copying old capacity, and do not assume _range_count describes every initialized element mid-tell.
- Keep Space allocation and ownership, the chosen capacity policies and public API. No allocator-wide changes, raw type-punning or permanent instrumentation.

## Done when

- [x] Record whether optimized construction, clone and growth actually initialize then overwrite the same slots, including slack; separate source-level suspicion from emitted work.
- [x] Retain a correction only when measured benefits justify it and all reads/copies are from initialized live or explicitly preserved elements. Otherwise record a checked no-change result.
- [x] Focused bounds/sparse construction, exact clone, first growth and iterator-growth checks pass; no private-capacity tests or experimental variants remain.

## Validation

- Inspect optimized code on the available target compiler and run disposable construction/clone/growth comparisons.
- For a retained change run assertion-enabled focused checks, available undefined/uninitialized-memory checking, complete integer tests and affected fault cases.

## Result

Removed avoidable RangePair default initialization and replaced typed pair-buffer reallocation with exact initialized-prefix allocation/copy, retaining the change after matched instruction measurements showed no regression and a 2.8% clone-path reduction.

Validation:

- Optimized ARM64 inspection confirmed the old constructor initialized capacity entries that live construction and clone paths overwrite; the final empty constructor removes those stores without typed RangePair reallocation.
- Matched fault-enabled parent/candidate campaign completed 9 alternating pairs per case with equal checksums: candidate/parent instruction medians 0.99609 construction, 0.97174 clone, and 0.99628 growth.
- Release full integer suite passed all 25,493 cases after the local-spill fix; final focused Nroot, Basic, Dom, Rel, Element, and GCC checks passed.
- Debug assertion-enabled focused Nroot, Basic, Dom, Rel, Element, and GCC groups passed.
- Dedicated PairBuffer fault test passed five iterations and the complete Fault suite passed after consolidating allocation failpoint checks.
- Independent verifier passed immutable snapshot W2707b80548579151 with no findings, and the final snapshot comparison was equal.
