+++
schema_version = 1
id = "compact-040"
key = "optimize-no-allocation-word-domains"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-039"]
+++
# Re-engineer the allocation-free one-word domain mode

## Outcome

A current-source, carefully separated one-word IntVar domain implementation determines whether inclusive spans up to 64 can remain allocation-free and repair compact-domain hot paths without imposing the previous bitmap prototype's overhead on bounds, external ranges, or representative models.

## Context

compact-037 proved that a one-word bitmap plus base can preserve the 64-byte IntVarImp footprint, 16-byte range iterators, ordered iteration, exact deltas, clone independence, and Space ownership. Its attractive 16-run clone used 61% fewer instructions, but 16-run construction used 236% more, ordered extraction 287% more, external construction 424% and 846% more at 64 and 512 ranges, dependent external inter/minus paths roughly 20–53% more, and reified black-hole 14–17% more instructions and 6–13% more runtime. Revisit that result against the current compact source and its later streaming, accounting, nq/clone, and aligned-intersection work. Current IntVarImp keeps inline bounds in dom, a nullable external _pairs pointer, _range_count, _capacity, and cached _size within 64 bytes; preserve those direct hot checks. Use [the compact-037 investigation](../background/compact-037-investigation-report.md) as a source of cases and failed organization, not code to transplant. The immediate representation is a fixed std::uint64_t plus signed base, so fragmented domains with inclusive span at most 64 remain allocation-free on every supported target. Generic Support::BitSetData is algorithmic Gecode-native prior art but its word width is platform-dependent; Int::Extensional::TinyBitSet is actor-specific and must not become IntVar storage. The current pair array remains the fallback and control. A larger multiword bitset remains a separate follow-up direction: preserve a documented extension seam and cost model, but do not implement or reject it here. The paused compact-015 campaign supplies current evidence, including short-range iteration/front-movement failures and credible A15 black-hole and B1 all-interval slowdowns near 1.06; an adopted source change invalidates that campaign.

## Boundaries

- Keep bounds-only domains inline and allocation-free. Store word domains in exactly one std::uint64_t and use the mode only for non-contiguous domains whose inclusive span is at most 64; wider sparse domains use the existing ordered range-pair storage. Do not substitute two 32-bit support words on platforms where Support::BitSetData::bpb is 32.
- Preserve the 64-byte IntVarImp and current public iterator footprints, ordered forward/backward range and value iteration, cached cardinality, exact events and deltas, signed and Int::Limits arithmetic, Space-local cloning and recomputation, dependent-iterator old-domain visibility, and the brief's allocation-failure contract.
- Keep range(), bounds membership/regret, external membership/regret, iterator initialization, and writer entry on direct mode-specific checks. Do not turn them into one shared generic three-mode dispatch. Keep fixed-width storage and scans in small IntVar-local helpers informed by Support::BitSetData algorithms; do not depend on platform-sized Support::BitSetData storage, Extensional::TinyBitSet, or a new general container.
- Perform at least one measured profile→reorganize→remeasure cycle for each previous overhead source: zero-cost bounds/external dispatch, one-pass eligible construction without an extra wide-domain eligibility walk, word run iteration/extraction, and isolation of dependent external inter/minus paths. A negative result must identify every attempted organization and its residual measurements; reproducing compact-037 or reducing allocation alone is not completion.
- Give word queries, scalar tells, cloning, ordered iteration, and all six range/value iterator tells direct paths. Preserve one-pass streaming and bounded local scratch; do not materialize domains or add another external representation mode.
- Use current compact and pinned XOR as fresh matched controls. Disposable profiling may guide iterations, but only a production-shaped finalist runs the named model gate. Do not rerun the entire 303-row compact-015 campaign here.
- Do not implement multiword storage. Retain and index .zdev/compact/background/compact-040-word-and-multiword-bitset-design.md from brief.md in either outcome. It must record the chosen discriminator/base/iterator/helper seam and the expected allocation, clone, scan, conversion, word-width, and Space-ownership costs of extending to multiple Support::BitSetData words, without a prototype or retain/reject verdict.
- Keep runners, counters, variants, and disassembly disposable. If retained, remove instrumentation and add only tests that protect non-obvious semantics. If rejected, leave production byte-identical and retain only the concise indexed design/investigation note.

## Done when

- [x] A current-source prototype represents eligible fragmented domains in one in-object support word plus a signed base, performs no pair-buffer allocation for construction, cloning, or ordinary in-word tells, and falls back to bounds or external pairs under a deterministic non-oscillating conversion policy.
- [x] The four required profile→reorganize→remeasure cycles show the old overhead and the effect of each new organization. Generated-code comparisons delimit direct range(), bounds/external membership and regret, iterator initialization, writer entry, eligible construction, word run extraction, and dependent external inter/minus entry points.
- [x] Fixed-work comparisons cover construction, clone and first update, membership/size/median/regret queries, both directions of ordered range/value iteration, scalar lq/gq/eq/nq, and all six range/value iterator tells with both dependency settings across spans 1/63/64/65, negative and Int::Limits bases, and representative one-, two-, eight-, sixteen-, 64- and high-fragment shapes.
- [x] For retention, at least two targeted fixed-work families improve retired instructions by at least 10% against current compact with credible paired wall time no worse than 1.05, and at least one must repair a currently failing XOR control in short iteration, first split, or front deletion/movement rather than counting clone alone. Bounds and unchanged external controls have no systematic credible ratio above 1.05 against current compact.
- [x] A production-shaped finalist passes fresh Alpha and reified black-hole comparisons at all three restoration settings and the paused gate's A15 black-hole and B1 all-interval rows using the brief's 9→15 credibility and near-boundary rules. Every row must be at most 1.05 against current compact, A15 and B1 must each be at most 1.05 against pinned XOR, and semantic/search tuples must match exactly.
- [x] Differential and fault validation covers widths 1/63/64/65, negative and integer-limit bases, empty/failure/assigned/bounds/word/external states, every conversion direction, clone independence, self-derived aliases, iterator position, exact deltas, allocation-before-publish spill, assertion/sanitizer builds, and compile/layout probes proving that the stored word is exactly eight bytes without depending on unsigned long or Support::BitSetData::bpb.
- [x] The task integrates the production word mode only if every numerical retention gate passes. Otherwise it restores production byte-for-byte and the indexed compact-040 note records the attempted organizations, raw-result identities, residual blockers, and what a materially different future approach would need; an easy replay of compact-037 is not an acceptable negative result.
- [x] The indexed compact-040 note records the one-word implementation seam and a concrete multiword extension cost model without implementing, abstracting, retaining, or rejecting the larger-domain design.
- [x] compact-015 remains paused until this task records retain or reject. If production changes, all compact-015 acceptance samples are invalid and its full frozen campaign restarts from row 1 on fresh binaries. If production is byte-identical on rejection, compact-015 may resume from its sealed pause state, excluding the incomplete B7 session.

## Validation

- During optimization, run disposable fixed-work profiling and generated-code inspection with fresh current-compact/candidate builds; for the production-shaped finalist, repeat qualified controls against current compact and pinned XOR with alternating order, checksums, retired instructions, runtime, RSS, variance/CV, and loaded-library identity.
- Run focused optimized Int::Basic, Int::Dom, iterator ordering/delta, branching/support, extensional, linear, and Set::Int consumers plus repository checks proportionate to touched shared paths.
- Run assertion-enabled and ASan/UBSan differential cases, official clone/pair-buffer fault tests, disposable failpoint probes for word-to-external conversion and independent/dependent iterator tells, and fixed-width compile/layout checks on every available compiler target.
- Run only the named Alpha, black-hole, A15, B1, and profile-selected representative model rows for a production-shaped finalist under the brief's credibility rules; leave the full 303-row acceptance campaign to compact-015.
- Independently review invariants, direct-path organization, generated code, raw measurements, numerical retain/reject decision, indexed note, and the preserved larger-domain direction before completion.

## Result

Re-examined the allocation-free one-word domain through four distinct current-source optimization cycles and rejected production retention after decisive construction, iteration, unchanged-path, and XOR-repair failures; preserved the multiword extension seam without deciding it.

Validation:

- Fresh nine-pair current/final/pinned-XOR fixed-work controls and generated-code inspection verified the numerical rejection gates.
- Differential, focused Int consumers, assertion, ASan/UBSan, fault-injection, clone/ownership, conversion, and fixed-width layout checks passed.
- Independent verifier confirmed production and maintained tests are byte-identical, the retained note is complete, and no required one-word organization remains untried.
