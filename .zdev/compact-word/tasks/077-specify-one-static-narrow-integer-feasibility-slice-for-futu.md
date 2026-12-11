+++
schema_version = 1
id = "compact-word-077"
key = "specify-static-narrow-slice"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "low"
blocked_by = []
+++
# Specify one static narrow-integer feasibility slice for future work

## Outcome

A source-backed design proposal makes one future static16-bit experiment concrete, identifies its unresolved proof obligations, and keeps it separate from compact-word performance acceptance.

## Context

Read the brief's October20 reassessment and ../../compact/background/width-specialized-intvars.md relative to this task file, including compact-010's completed deferral. Do not redo that task's allocator arithmetic. The new questions are the smallest concrete static narrow path and how inline-domain coverage changes the marginal value of narrow external pairs. Use ../../_notes/compact-word-2026-10-20-review.md for the source/evidence map. Begin with gecode/int.hh (Limits, IntSet, IntVar), gecode/int/var-imp.hpp and var-imp/int.hpp/int.cpp, IntVarImpConf and its generated source/configuration, IntView/derived views, gecode/iter/ranges-values.hpp, linear/int-dom.hpp, integer branch choices/archive, and existing CMake/Autotools source inventories. Follow actual clone/forwarding and clone-failure recovery paths before proposing shared clone-slot use. Existing long-long DomEq is widened residual arithmetic over int-valued variables, not a64-bit variable implementation.

## Boundaries

- Design only. Return the focused proposal text to the coordinator, who stores it under .zdev/_notes and links it from the area brief. The worker does not edit .zdev, task state, the index or commits. No public type, source prototype, benchmark, build, new tests, new area, task import, or production/API decision in this task.
- Use one static16-bit feasibility slice with ordinary promoted arithmetic and ordinary IntVar unchanged as the proposed experiment. Separate tentative signatures from approved public API. Do not add runtime width tags, new kernel slots, a wider ordinary owner, pre-templating of existing propagators, automatic width choice or cross-width coercion.
- Explain8-bit and64-bit differences only where they constrain future decisions; do not design a four-width implementation family. Treat64-bit arithmetic/serialization/cardinality as a separate future undertaking.
- Retain compact-010's deferred outcome. A plausible design is not measured evidence of API/build/text/runtime neutrality and does not authorize its implementation.

## Done when

- [x] The note distinguishes stored endpoints, public values, cardinality/span, ranks/range counts, mask lanes and intermediate arithmetic. It names exact source assumptions and promotion/overflow checks for the proposed16-bit path.
- [x] One vertical slice has tentative signatures and an explicit call sequence covering construction, cached queries, scalar deletion, range replacement, delta delivery, cloning/forwarding, one homogeneous constraint, branch choice/archive and recomputation. Identify existing classes/functions/build entries to reuse and the minimum new ones; do not replace this with a generic module inventory.
- [x] Inspect whether a static narrow implementation could share the current event lattice and clone slot without unsafe concrete-copy dispatch, forwarding, subscriptions or clone-failure recovery. State what source establishes and what a later prototype must prove; do not assume matching event semantics proves heterogeneous copying.
- [x] Explain why narrow-pair savings apply only to residual external domains. Use existing saved populations and compact-010 capacity/rounding rules where relevant; do not extrapolate five models into a universal estimate or invent new counts. State the owner/cursor layout and code-instantiation questions that remain unmeasured.
- [x] Walk through signed limits, a contiguous narrow domain, a fragmented domain crossing an aligned block, a sparse small-span domain around a future large64-bit value, a sparse wide-span pair, cardinality/bitset sentinels, and a promoted linear product. Label future-width hazards separately from current defects.
- [x] End with either a concrete bounded future implementation proposal or a specific blocking design question, with the minimum useful correctness, default-path neutrality, runtime/memory and build/text-size evidence for that proposal. No measurements or hidden product decisions are performed.

## Validation

- Check every proposed seam against current definitions and callers and reconcile the proposal with compact-010's settled limits. Cite file/symbol locations for claims about clone dispatch, arithmetic and API.
- Review the note for a genuinely narrow implementable path, explicit unresolved choices, absence of duplicate memory assessment and unsupported speed/size claims. Check links and git diff --check. No builds or solver tests are expected.

## Result

Specified one private static16 feasibility slice with tentative typed interfaces, lifecycle and equality/branching path, numerical contracts, clone/recovery proof gates and a bounded separately authorized experiment; compact010 remains deferred.

Validation:

- Independent verifier PASS at Wf190ca3440ea2b75 checked all six conditions, source citations and typed/common-base copy, indexed/no-index and failure-recovery claims against current definitions.
- Numerical examples, saved population limits and build/generator boundaries reviewed; all50 note links and brief link resolve. Naming and responsibility boundaries are clear; git diff --check passed.
- Documentation only: no source prototype, builds, tests, timings, benchmarks, profiling or new counts. No public API, width policy or implementation approved.
