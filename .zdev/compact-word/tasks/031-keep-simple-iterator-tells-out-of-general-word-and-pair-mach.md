+++
schema_version = 1
id = "compact-word-031"
key = "simple-bounds-iterator-tells"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-word-029"]
+++
# Keep simple iterator tells out of general word and pair machinery

## Outcome

Common one-range/no-change iterator results use a small path while fragmented results safely fall back to existing word or pair processing.

## Context

Task028 M024/M028/M032/M036/M048/M052/M056/M060 show roughly 1.95–2.71x costs on one-range fixtures. Inspect the actual driver input and selected storage before attributing them to bounds. Current inter_ranges_nonword and minus_ranges_nonword can construct a mask for a bounds result; dependent paths compose adapters and narrowing. Read the diagnosis, compact-035 terminal-one shortcut result (zero hits in its six old models), and compact-word-022 stopping repairs.

## Boundaries

- Do not repeat the old terminal-one shortcut unchanged without a new measured hit population. Do not assume all iterator families can delegate to scalar tells with identical deltas.

## Done when

- [x] Choose the simple-result seams that actually occur in the current failing fixtures and model profiles. Keep endpoints/local scalar state while the result is one range; promote only on real fragmentation. Establish no-change and subset facts only from each caller contract, not from equal cardinality.
- [x] Handle all six range/value tell families through the smallest shared paths that need changes. Preserve narrow_r replacement, narrow_v intersection, each family's exact deltas and input stopping position, and old-domain visibility for dependent inputs. Avoid eager lookahead, input replay or owner writes while a dependent iterator still needs the old domain.
- [x] Demonstrate that the covered common path avoids unnecessary mask encode/decode, temporary pair allocation and general writer setup. Preserve single-pass linear fallback, bounded rescue and word-native fragmented results. Show complete-consumer hit rates and retain the correct candidate for combination, even if its isolated result is mixed.

## Validation

- Run the affected existing iterator/alias/replacement/event/stopping checks and disposable differential cases for bounds, word and external inputs, both dependence flags, empty/unchanged/one-/two-/many-range results and replacements outside old bounds. Promote only missing semantic cases.
- Measure the six-family small-domain panel plus large fallback controls and diagnosed consumers. Inspect the real instantiated loops and frame sizes, not only a helper benchmark.

## Result

Kept common one-interval iterator results in scalar endpoint state at three existing seams, promoting only on fragmentation and documenting mixed performance.

Validation:

- All affected Int::Basic and Int::Dom registrations passed; retained differential, stopping, alias, and replacement probes matched baseline
- 660-case Release and assertion-enabled ASan/UBSan matrix matched baseline across six families, dependence flags, owner modes, and result shapes
- 48-row matched panel checksums passed across baseline, candidate, pair, and XOR; codegen, allocations, hit rates, and model timings recorded
- Complete black-hole search reproduced 6659/7483 independent bounds narrow_r simple-result hits
- Independent verifier passed unchanged snapshot W6fbc1c65dfe09bf2 with no findings
