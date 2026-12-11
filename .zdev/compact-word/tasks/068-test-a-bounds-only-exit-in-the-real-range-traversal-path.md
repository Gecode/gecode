+++
schema_version = 1
id = "compact-word-068"
key = "experiment-bounds-exit"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-059"]
+++
# Test a bounds-only exit in the real range traversal path

## Outcome

A bounded production-path variant tests whether single-range bounds can avoid generic pair iteration overhead without taxing external or inline paths.

## Context

Read task055/README.md and actual candidate range iterators/callers in int.hpp, plus task054's cursor attribution and the current brief. Bounds already bypass inline-bit decoding and cursor-copy costs: they materialize one local pair and traverse one range, not every value. The remaining mechanism is generic pair setup/end/exhaustion. Complete bounds DomEq has separate Region rank-bitset, arithmetic and tell work; a faster range helper alone does not explain that consumer. Task052's C-bounds-forward/XOR ratio~1.262 was historical and must not be reused as a fresh result.

## Boundaries

- Keep64-byte owner/24-byte cursor, bounds allocation-free, canonical iteration and pair-first external fast paths.
- One local single-range exit variant plus at most one focused correction. No benchmark-only shortcut, public API specialization or new framework.
- Keep this patch independently applicable from experiment-one-word-cursor; record overlapping source seams for later combination.

## Done when

- [x] Provide a minimal actual iterator/caller-path patch, or demonstrate why the compiler already performs the proposed exit and no change is justified.
- [x] Compare generated complete forward/backward and real consumer code for removed setup/exhaustion work and any added dispatch cost on non-bounds modes.
- [x] Prove a wide bounds domain is still one range with the correct width/cardinality, singleton behavior and exhausted state; value iteration still visits values when the API requires them.
- [x] Retain commands/semantic evidence and describe what later comparison must measure separately: bounds range traversal, complete bounds DomEq and unaffected external/word controls.

## Validation

- Reuse task055's untimed fixture and existing cursor/consumer checks on both directions and all modes.
- Run assertion/UBSan and relevant dependent-input probes; add a small semantic regression only for a newly exposed gap.
- No timing collection or claim that this fixes complete bounds propagation by itself.

## Result

Retained one independent task052-relative bounds-exit variant after exactly one focused correction. Bounds reduce to endpoint load/add/return while external vector loops and borrowed-storage/value semantics remain intact. Complete code generation is mixed; no runtime benefit or adoption established.

Validation:

- Independent verifier PASS on Wc1dbd9f5e296f0b8; final canonical comparison equal. Independent 1297-file reconstruction/replay and 60 untimed semantic executions passed, with 30 equal before/after outputs and clean halting assertion/ASan/UBSan diagnostics, serial at verified nice 15.
- Checked signed/wide/singleton bounds, per-value enumeration, borrowed narrowing, all-mode cursor lifetime/copy/reinitialization, dependent inputs/events, 64/24/32-byte contracts, fresh local trace production and direct/scheduled complete DomEq ABI/library bindings.
- Complete current-binary callers/callees inspected: external vector loops/remainders/tails preserved; int DomEq grows 28792 to 29320 bytes with frame 576 to 528; long-long grows 5268 to 6348 with frame 176 to 192; enclosing DomEq main frame grows 16 bytes. Ruff/ty/format/tidy checks pass; dormant-main warnings and Apple-arm64/Darwin-leak limitations retained. No timings, profiling, model campaigns or broad builds; task052/task058 remain NOT READY.
