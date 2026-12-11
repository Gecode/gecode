# Bitset domain selection result

Integration decision, 2026-09-14: retain the current compact nullable pair
array. Neither complete bitset candidate passes the adoption gate, and their
results do not justify a combined mode. Production source and maintained tests
remain unchanged.

The selected production source baseline is
`6e3624eafef05467aa03428bdbfe5aab03b13355`. At admitted task HEAD
`35f9951e3685e9ab8618995907d6d336eb9c81cd`,
`git diff --exit-code 6e3624eafef05467aa03428bdbfe5aab03b13355 -- . ':(exclude).zdev'`
exited successfully with no output. The final tree is therefore byte-identical
to the selected baseline outside `.zdev`.

## Comparison

| concern | current compact pairs | allocated aligned W1--W4 | aligned inline W1 |
| --- | --- | --- | --- |
| Layout and mode cost | 64-byte domain; null pair pointer is the bounds discriminator; 16-byte range cursors and existing 24-byte value cursor | 64-byte domain and null-pointer bounds; a non-null mode/count discriminator and 8--32-byte word allocation add sparse dispatch | 64-byte domain and zero auxiliary bytes in word mode, but range count/tag selects among bounds, word and pairs; cursors remain 16/24 bytes |
| Demand and admission | Directly represents the observed canonical runs without a span cutoff | W1--W4 covers at most 256 aligned values; demand included eligible fragmented shapes, but retained interior zero words and span-based admission | Same-aligned-word admission covers a strict subset of the allocated region; arbitrary-base admission was not demanded |
| Queries, tells and iterators | Direct bounds/cardinality, binary sparse lookup and pointer range traversal; current control remains strongest for pair iteration | Indexed membership and interior deletion are cheap, but construction and run extraction dominate: R16 used 5.56x construction and 15.77x iteration instructions versus current | Interior R2 deletion qualified at 0.559 instructions/0.542 wall and several bulk tells improved, but endpoint and unchanged wide-pair operations regressed; R16 values and consumers were materially slower |
| Construction and conversion | One indexed pair-copy path; pruning stays in pairs until bounds | Masks input directly into words and converts pairs before publication, but eligible construction did not meet the required instruction saving; pair fallback remains necessary | Direct masks and direct first split remove allocation locally, but R16 construction still cost 3.415x instructions and 1.508x wall; fallback-mode paths also regressed |
| Clone and storage | Independent Space-owned pair buffers, exact-live clones, capacity-two/1.5x working growth and clone-first compaction | Independent exact word clones copy the full first-to-last live interval including zero words; requested payload is 8--32 bytes, with W4 equal to the minimum two-node XOR payload; some clone timings improved but not enough to offset complete costs | Inline clones allocate nothing for W1 and pair clones retain current contracts; the qualifying clone-first R16 result did not isolate the interior fast path or overcome construction/model losses |
| Faults and semantics | Production control with established allocation/failure contracts | Byte-identical 545-line differential; focused consumers, ASan/UBSan and allocation/clone fault checks passed | The same differential digest; focused integer tests, ASan/UBSan and pair-buffer/clone fault checks passed |
| Targeted models | Required control | Reified black-hole was 2.03--2.53x current wall at all restoration settings; A15 was 1.60x; Alpha reached a repeatable 4.9% loss and B1 3.3% | Alpha improved, but reified black-hole 1/1 and 8/2 lost 10.8% and 12.1%; B1 lost 2.5%, and diagnostic A15 was 5.1% slower |

The allocated candidate is structurally credible but fails the material-work
and targeted-model gates. The inline candidate removes allocation and proves
useful isolated updates, but it fails the construction gate, regresses shared
pair paths, and exceeds the 5% targeted-model limit. Exact semantics and fault
safety are necessary but do not compensate for those failures.

## Why there is no combined candidate

The inline W1 region is contained in allocated W1--W4; the experiments do not
show two distinct useful regions. Combining them would add the inline tag and
dispatch to the allocated mode and retain the allocated candidate's W2--W4
construction/run-decoding costs. Neither single candidate qualifies, and
there is no matched evidence that a combination beats the better single
candidate without new control regressions. The task's combination gate is
therefore not reached. Creating and measuring another candidate would change
the approved experiment rather than integrate the completed evidence.

Useful isolated mechanisms remain possible future ideas, not adopted source:
metadata-only admission during construction, direct first-split entry,
known-present interior deletion with a cached-size decrement, and the
candidate bulk-tell specializations. They need a separately justified design
that does not reintroduce the rejected representation costs.

## Residual debt

Current pairs retain concrete deficits against pinned XOR
`802ef9eb3f9047dab50c9960079e0ceb69ded227`: the matched primitive controls put
current tell-entry membership at about 1.97x XOR, construction plus exact clone
copy at about 2.80x, and first split at about 13.8x, while current native pair
iteration is about 30.6x faster. The complete candidates did not resolve this
trade-off: both still lost targeted rows to XOR, especially reified
black-hole. Compact-046 must run the frozen 303-row current-versus-XOR campaign
and decide the remaining release debt; this task neither runs that campaign
nor reuses compact-015's waiver as a pass.
