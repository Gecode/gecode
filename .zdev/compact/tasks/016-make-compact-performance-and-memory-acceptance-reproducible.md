+++
schema_version = 1
id = "compact-016"
key = "repair-measurement-contract"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Make compact performance and memory acceptance reproducible

## Outcome

The final compact gate has an exact, repeatable comparison protocol and reports valid runtime, CPU-work, and peak-memory quantities.

## Context

Compact-001 freezes five models at three restoration points; compact-015 instead refers to a nonexistent compact-001 all-examples protocol. The disposable all-examples runner at /private/tmp/compact-all-examples-profile.py divides peak RSS and footprint by repetitions and does not implement the frozen credibility rule. Compact-008 and compact-011 Result sections omit the numerical rows and build details needed by later work. Use the baseline infrastructure at commit 802ef9eb3f and the contracts in brief.md and compact-001; disposable files are hints, not prerequisites.

## Boundaries

- Keep measurement code disposable or on the baseline infrastructure; add no maintained benchmark framework or production counters.
- Preserve the five-model manifest, restoration settings, semantic comparisons and existing 5% rule. Specify the broad example expansion and short-run batching before examining new candidate results.
- Keep source unchanged. Have coordination record the agreed protocol in brief.md and clarify compact-015; do not rewrite historical completed results as passes.

## Done when

- [x] Define reporting columns for the compact-024 tell-shape study: no-op/endpoint/deletion/split counts, depends flag, maximum output lead/FIFO occupancy, pair stores, moved bytes and allocation reasons. Keep that disposable source-instrumentation work in compact-024; this task freezes methodology. Distinguish fresh/rebuilt and exact-clone structural measurements from retained working capacity under the brief's low-occupancy contraction policy.

- [x] Freeze two explicitly named manifests before examining new candidate results: (A) the unchanged five compact-001 models at its three restoration settings; (B) the expanded example/variant list already required by compact-015, with each input, restoration setting, batching rule, exclusion and timeout treatment enumerated. Record builds, revisions, commands, warm-up, pairing and the frozen 9-to-15-pair credibility rule; missing, timed-out or inconclusive rows cannot count as passing comparisons.
- [x] Peak RSS and footprint stay in process bytes and are never divided by iterations. Normalize only additive work such as instructions when searches are repeated; identify startup overhead and validate solution contents separately from counts.
- [x] Run a fresh disposable same-revision comparison to check batching, semantic parsing, units and credibility classification, plus one deliberate mismatch. The old broad runner's normalized peak-memory numbers and unchecked classifications cannot establish a baseline or gate; generate fresh acceptance evidence with the corrected runner. No permanent tests are expected.
- [x] Retain a concise protocol and baseline numerical summary in the area brief/task Result, including hardware, compiler/flags, all 15 designated rows or explicit missing results, variance and restoration settings. Old experimental reports are clearly dated and not attributed to current HEAD.
- [x] Specify final locality measurements over bounded sparse iteration/clone workloads below and above measured cache capacity, plus representative real-model controls. Use hardware cache counters when supported; otherwise label timing/working-set evidence as indirect and do not claim a measured cache-miss reduction.
- [x] Use the available Apple Silicon target for the initial measurements and qualify conclusions accordingly. Before any claim covering another CPU family, remeasure its layout/alignment, allocation sizes and performance; record x86-64 as unvalidated if no target is available. Compact-015 refers to this task's two named manifests and protocol, not a nonexistent all-examples protocol in compact-001.

## Validation

- Run the disposable same-revision and mismatched-input checks.
- Check raw process memory against the reported byte values and manually recompute one runtime classification.
- Review the complete final-gate manifest and concise durable protocol for reproducibility without /tmp artifacts.

## Measurement evidence

Recorded the two named final-gate manifests and a reproducible protocol in the
area brief, and corrected compact-015 to refer to them. The protocol fixes
build identity, warm-up, alternating order, short-run batching, content-level
semantic validation, additive-work normalization, raw process-memory units,
the 9-to-15 credibility rule, timeout/missing-row treatment, structural versus
retained-capacity memory, locality qualification, Apple-Silicon scope, and the
compact-024 reporting columns. No production source, permanent runner, or
counter changed.

### Disposable same-revision check

This is protocol evidence, not a baseline-versus-candidate acceptance result.
Both sides used the same existing diagnostics-free binary set from revision
`1255a5c935de1630020638b11348236904422356` (the `job-shop` binary SHA-256 was
`c9babeabb61e944d40202714620f3688eaa9f57e80695f562e7440ed0962110c`).
The host was `MacBookPro18,4`, Darwin 25.6 arm64, with 64 GiB memory and a
128-byte cache line. The build used Apple clang 21.0.0, CMake Release, and
`-O3 -DNDEBUG`. Hardware cache-event collection and a last-level-cache size
were not available in this run, so it supports no cache-miss claim. x86-64 was
not measured and remains unvalidated. These binaries predate current HEAD
`4b846f8bff70efe90d8ac1b51b29307003849a51`; the numbers below must not be
attributed to current HEAD.

The disposable runner used the 15 manifest-A rows, one warm-up, then 15
alternating same-binary pairs for measurable rows. It used precise external
process elapsed time and normalized elapsed time and retired instructions by
the requested internal iteration count. Maximum RSS and peak footprint are
the raw process byte observations. All 12 completed rows had identical parsed
output digests and semantic tuples. None met the frozen 15-pair credibility
rule because direction agreement was below 12/15, runtime CV exceeded 3%, or
both; this is the expected safe classification for a deliberately identical,
noisy comparison. The three `black-hole 2` warm-ups exceeded the disposable
20-second limit and are explicitly timed out, not passing.

| Model/input | `(c_d,a_d)` | Iterations | Median ms/search L/R | Ratio R/L | R slower | Variance L/R | CV L/R | Instructions/search L/R | Raw max RSS bytes L/R | Raw footprint bytes L/R |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| job-shop ft06 | (1,1) | 17 | 3.0900 / 3.0725 | 0.994356 | 8/15 | 0.12037 / 0.051639 | 0.1115 / 0.0745 | 13302408.6 / 13305120.2 | 4128768 / 4096000 | 2048360 / 2015592 |
| job-shop ft06 | (8,2) | 15 | 3.1352 / 3.1460 | 1.003432 | 6/15 | 0.10389 / 0.092943 | 0.1011 / 0.0959 | 15063430.9 / 15064913.1 | 4046848 / 4063232 | 1966440 / 1982824 |
| job-shop ft06 | (32,33) | 22 | 2.0023 / 2.0870 | 1.042308 | 9/15 | 0.68957 / 0.33742 | 0.3654 / 0.2480 | 10273834.4 / 10274097.4 | 4046848 / 4063232 | 1966440 / 1982824 |
| qcp 20-187-0 | (1,1) | 8 | 10.9942 / 10.9045 | 0.991842 | 8/15 | 0.68660 / 0.76101 | 0.0755 / 0.0793 | 41143762.5 / 41103257.9 | 4030464 / 4046848 | 2425216 / 2425216 |
| qcp 20-187-0 | (8,2) | 8 | 10.6860 / 11.1179 | 1.040419 | 8/15 | 1.0391 / 2.1099 | 0.0946 / 0.1286 | 41057041.6 / 41063096.4 | 4046848 / 4046848 | 2441600 / 2441600 |
| qcp 20-187-0 | (32,33) | 7 | 12.3492 / 12.6423 | 1.023737 | 8/15 | 1.2890 / 0.76664 | 0.0900 / 0.0696 | 46912812.7 / 46925714.7 | 4030464 / 4030464 | 2408832 / 2425216 |
| sports-league 18 | (1,1) | 2 | 187.5784 / 185.3602 | 0.988175 | 9/15 | 255.08 / 385.56 | 0.0850 / 0.1034 | 1039432829.0 / 1039470794.0 | 8044544 / 8060928 | 6160792 / 6177176 |
| sports-league 18 | (8,2) | 2 | 163.3709 / 163.4818 | 1.000678 | 8/15 | 2.7896 / 5.7968 | 0.0102 / 0.0147 | 1038977064.5 / 1038967550.0 | 8060928 / 8060928 | 6160768 / 6160768 |
| sports-league 18 | (32,33) | 2 | 195.8396 / 179.4516 | 0.916319 | 7/15 | 2888.2 / 2082.0 | 0.2513 / 0.2243 | 1041552629.5 / 1041747745.0 | 8060928 / 8060928 | 6177176 / 6193536 |
| multi-bin-packing 6-18-6-24_1 | (1,1) | 2 | 85.0443 / 88.1068 | 1.036010 | 12/15 | 15.406 / 212.10 | 0.0459 / 0.1559 | 698719999.5 / 698960678.0 | 3375104 / 3375104 | 1884544 / 1884544 |
| multi-bin-packing 6-18-6-24_1 | (8,2) | 4 | 40.6386 / 40.6364 | 0.999946 | 4/15 | 81.429 / 2.7955 | 0.2074 / 0.0406 | 349546193.2 / 349420209.8 | 3375104 / 3391488 | 1884544 / 1900928 |
| multi-bin-packing 6-18-6-24_1 | (32,33) | 3 | 54.6790 / 54.9488 | 1.004934 | 5/15 | 12.605 / 2.7904 | 0.0626 / 0.0301 | 465659994.3 / 465692770.7 | 3391488 / 3375104 | 1884544 / 1884544 |
| black-hole 2 | (1,1) | - | timed out | - | - | - | - | - | - | - |
| black-hole 2 | (8,2) | - | timed out | - | - | - | - | - | - | - |
| black-hole 2 | (32,33) | - | timed out | - | - | - | - | - | - | - |

The check also exposed a batching constraint: several examples' `-mode time
-iterations N` paths did not make the observed process batch reach the 500 ms
target. The final runner must measure the calibrated external batch and reject
or use an explicitly implemented disposable in-process repeat path when that
minimum is missed; it must not assume the option was honored. Those rows remain
useful here only for checking units, semantic parsing, and conservative
credibility classification.

Raw memory was checked directly against `/usr/bin/time -lp`; for example,
`job-shop ft06` at `(1,1)` reported medians 4,128,768 and 4,096,000 bytes even
though `iterations=17`, rather than the invalid divided values 242,868.7 and
240,941.2 bytes. A manual runtime calculation for the same row gives
`3.0725 / 3.0900 = 0.99434` (the unrounded samples produce the reported
0.994356), so it is within 5%; it remains inconclusive because 8/15 direction
agreement and both CVs fail the credibility rule.

A deliberate valid-input mismatch compared `qcp 20-187-0` with `qcp
20-187-1`. Both exited successfully, but the parser rejected the pair: the
semantic tuples were respectively `(solutions,nodes,failures,propagations) =
(1,1887,934,103939)` and `(1,13,0,586)`, and their normalized output SHA-256
digests also differed.

## Result

Froze the 15-row core and 288-row expanded acceptance manifests, documented reproducible batching, semantic, CPU-work, raw-memory, credibility, locality, and architecture rules, and corrected compact-015 to use this protocol.

Validation:

- Independent verifier passed snapshot W86b2f387fe63ada7; coordinator comparison returned equal=true.
- Manifest B has 96 unique inputs covering all 57 example executables, with sampled variant mappings checked against source.
- Disposable same-revision runs exercised all 15 core rows, preserved 12 completed semantic digests, explicitly timed out three rows, and conservatively classified every noisy comparison as inconclusive.
- Raw RSS/footprint values and a representative runtime ratio were independently recomputed; deliberate qcp input mismatch was rejected by tuples and output digests.
