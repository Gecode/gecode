+++
schema_version = 1
id = "compact-010"
key = "width-specialization-decision"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "low"
blocked_by = ["compact-008"]
+++
# Reassess width-specialized integer variables

## Outcome

The compact area records a current, evidence-based decision on whether width-specialized integer variables remain worth fresh investigation after compact-domain sign-off.

## Context

[The retained width-specialization proposal](../background/width-specialized-intvars.md) was written against old prototype branches and assumes a different inline-pointer representation, exact clone sizing, and broad future templating. Reassess it against current Gecode 7 source, the accepted null-pointer pair buffer, measured allocator-rounded layouts, and the completed clone/recomputation matrix. Classify the idea as rejected, deferred, or worth a separately approved investigation under the explicit criteria below; this task records no implementation commitment.

## Boundaries

- Call the idea worth fresh investigation only if projected narrower endpoints reduce allocator-rounded pair or clone bytes by at least 25% beyond the accepted 32-bit compact representation for both medium and highly fragmented measured shapes, and a plausible design can preserve ordinary `IntVar` object size and hot paths without runtime width tags, new kernel slots, or pre-templating the accepted implementation.
- Call it deferred when savings are nonzero but below that 25% threshold, or when arithmetic, API, code-size, build-time, or propagator-instantiation costs cannot be bounded from current evidence; reject it when alignment or allocator rounding erases the target savings or a default-`IntVar` tax appears unavoidable.
- Do not template or generalize the accepted compact implementation, add a new integer type, convert propagators, create a follow-up task bundle, or decide pull-request placement.
- Treat the old proposal as directional input and separate endpoint-width savings from clone policy, arithmetic, API, text-size, build-time, and maintenance costs.

## Done when

- [x] The evaluation checks current `IntVarImp`, `IntVarImpConf`, views, iterators, branching, clone behavior, build/export structure, and accepted compact measurements rather than relying on old prototype facts.
- [x] The retained proposal states which assumptions are invalidated, which ideas still apply, and applies the explicit rejected/deferred/worth-investigating criteria to one recorded recommendation.
- [x] The compact brief's width-specialization question is replaced by that recommendation and its explicit non-commitment to implementation or pull-request placement.
- [x] No Gecode production implementation, speculative abstraction, derived task, or pull-request placement decision is added.

## Validation

- Check every current-layout and API claim against the accepted source and compiler-reported layouts.
- Compare the evaluation with the compact structural-memory and clone/recomputation results and with the older proposal's stated prerequisites.
- Inspect the final diff to confirm it changes only the compact brief/reference material and contains no width-specialization implementation.

## Result

Reassessed width-specialized integer variables against the accepted compact implementation and classified them as deferred: narrow pair storage clears the 25% memory threshold, but API, arithmetic, code-size, build-time, and propagator-instantiation costs remain unbounded.

Validation:

- Independent re-verification passed at snapshot Wdd9ad4480364975c. The verifier confirmed the allocator-rounded 32/16/8-bit byte table for the accepted 6/8 and 64/93 working shapes and exact-live clones, current arm64 Apple Clang layouts and source claims, consistent deferred wording, explicit non-commitment, exactly two documentation changes, and git diff --check.
