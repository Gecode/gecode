+++
schema_version = 1
id = "compact-047"
key = "rebuild-two-inline-word-variants"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = []
+++
# Rebuild aligned and arbitrary-base inline-word domains with native paths

## Outcome

Two complete, buildable inline-word IntVar domain candidates share one recorded compact baseline while preserving representation-native bounds, pair, and word paths.

## Context

The compact-044 direct word operations improved, but its shared tagged cursor severely regressed range iteration and even the ineligible R512 pair path. Rebuild rather than transplant that candidate. Use the September 14 inline-word retry in brief.md, the retained compact-040/044 reports, bitset-hot-path findings, gecode/int/var-imp.hpp, gecode/int/var-imp/int.hpp, and gecode/int/var-imp/int.cpp. The deleted compact-037/044 drivers and raw evidence are unavailable, so rebuild a minimal driver corpus from their retained written operation and semantic specifications without claiming byte continuity. The aligned candidate admits one aligned machine word; the arbitrary-base candidate admits every fragmented inclusive span of at most 64. Both must be reconstructible from the same current compact source baseline.

## Boundaries

- Keep production unchanged during the experiment. Preserve the two candidates as exact tracked patches plus common-baseline identity and build instructions; do not add a permanent production compile-time selector.
- Keep IntVarImp at 64 bytes, bounds allocation-free, external pairs Space-owned and independently cloned, and every existing event, delta, ordering, alias, fault, and recomputation contract.
- Domain queries and tells dispatch once at entry. Cursor construction selects a 24-byte forward/backward state with cur, end-or-state, and one local RangePair: pair mode keeps the current cur/end pointers, word mode points cur at the local pair and stores shifted remaining bits in the other word, endpoint accessors always dereference cur without a mode test, and increment alone tests cursor mode. Supply copy operations that rebase the word cursor's self-pointer. Do not reuse compact-044's shared packed/tagged cursor or materialize a range array.
- For word domains, use direct masks and cached cardinality, direct scalar updates, in-place bulk mask updates, and run iterators that decode once at initialization or increment. Do not implement an allocated multiword representation.
- Retain a bounded tracked experiment under misc/compact-inline-word/: an index, common-baseline manifest, two independent patches, rebuilt driver sources, raw TSV or JSON results, selected code-generation extracts, summaries, and a SHA manifest. Exclude build trees, binaries, full compiler output, and routine passing logs. Do not delete or replace evidence without explicit user approval.

## Done when

- [x] A common-baseline manifest records the clean commit and the baseline hashes of all three IntVar implementation files. Two complete, independent candidate-only patches apply separately to that baseline: aligned-word eligibility and arbitrary-base span-at-most-64 eligibility.
- [x] Both candidates implement constructors, cloning, queries, scalar tells, all six range/value tell families, and ordered forward/backward range/value iteration without allocating for eligible word domains.
- [x] Bounds and ineligible pair paths use their existing representation-native algorithms after one entry dispatch. Pair cursor accessors remain direct pointer loads; increment pays only the explicit pair-versus-word test. Generated-code comparison identifies and explains every material difference from current compact, including dependent inter_ranges and minus_ranges use of known pair cursors.
- [x] Word iterators cache each decoded run once, and their endpoint accessors neither rescan bits nor reload the owning domain mode.
- [x] Focused integer tests, the rebuilt retained differential corpus conforming to the written compact-037/044 operation and semantic specifications, assertion builds, ASan/UBSan, allocation failpoints, and clone/recomputation checks pass for both candidates.
- [x] misc/compact-inline-word/ contains an index, exact independent source patches, common baseline, rebuilt driver sources, build commands, hashes, compact semantic outputs, selected disassembly extracts, and reproduction instructions, and brief.md indexes that root.

## Validation

- Build current compact, aligned-word, and arbitrary-base candidates from the recorded common baseline with identical Release and sanitizer configurations.
- Run focused Int::Basic and Int::Dom tests, the rebuilt retained differential driver against the written compact-037/044 operation and semantic specifications, assertion checks, ASan/UBSan, and applicable CMake fault-injection clone/allocation suites on both candidates.
- Inspect optimized generated code for bounds queries, pair-only queries/tells/iteration, word construction, direct scalar tells, and word iteration; verify domain and public iterator sizes.
- For each independent patch, run git apply --check and apply it alone in a fresh checkout of the common baseline, build the candidate, and confirm the recorded resulting source hashes.

## Result

Rebuilt and retained independently applicable aligned and arbitrary-base inline-word candidates with native bounds, pair, and word paths while leaving production unchanged.

Validation:

- Independent verifier reconstructed both patches from the recorded baseline and confirmed source hashes and builds.
- Exact-final focused suites, rebuilt semantic differential, assertions, ASan/UBSan, fault injection, clone/recomputation, layout, and code-generation checks passed.
- Snapshot W18efda7c9108ec56 remained equal through verification; retained evidence is indexed and SHA-verified under misc/compact-inline-word/.
