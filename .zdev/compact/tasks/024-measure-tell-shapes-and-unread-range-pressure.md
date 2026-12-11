+++
schema_version = 1
id = "compact-024"
key = "measure-tell-shapes"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-014"]
+++
# Measure tell shapes and unread-range pressure

## Outcome

Measured tell shapes identify the common mutation paths and the required practical rescue-buffer size without assuming splits are rare.

## Context

The algorithm audit found unnecessary endpoint work and a two-pair rescue buffer followed by detached result copying in gecode/int/var-imp/int.hpp. An early source range can produce many fragments before later source ranges are consumed. Final range-count change alone does not describe this overwrite pressure. Use the production result of compact-014, existing model controls, and the integer-domain test seams; compact-016 owns acceptance protocol repair.

## Boundaries

- Keep counters and probes disposable. Do not change production behavior, introduce a benchmark framework, or commit instrumentation. Record the concise findings and exact revision/build/workload identity in the task Result.
- Measure calls and actual work separately. A frequent cheap shape and a rare expensive shape must not be conflated. Timing with instrumentation is diagnostic only.
- Use sorted, nonempty, disjoint, nonadjacent ranges throughout. The unordered swap-to-prefix technique from Compact-Table is outside this representation.

## Done when

- [x] Report counts by tell family and depends flag for no-op, endpoint-only, range deletion, and split cases; report the maximum positive emitted-output versus consumed-source lead and rescue FIFO occupancy, including overflow frequency.
- [x] Report processed pairs, actual pair stores, moved/copied bytes, allocation reasons, live count/capacity, and clone/first-update/recomputation context. Distinguish the external iterator being exhausted from all unread domain ranges being consumed.
- [x] Use the five existing model controls at their three restoration settings plus bounded probes for endpoint trims, hole-only removal, one/two splits, and many early cuts followed by more unread ranges than the rescue capacity. Record any unavailable or uninformative cases explicitly.
- [x] Recommend a small automatic rescue capacity and rank the mutation work using the measured distributions. No fixed capacity is claimed sufficient for all inputs. If the current capacity already covers the common shapes, retain it as the default recommendation.
- [x] All temporary source instrumentation and probes are removed; no new permanent tests are expected.

## Validation

- Cross-check counts against hand-computable small domains and one adversarial early-split input.
- Confirm instrumented and uninstrumented runs have identical semantic results. Use existing tests after removing instrumentation; this task does not repeat the final acceptance campaign.

## Measurement evidence

Measured clean revision `0f4e53e8ca171778089daa367c14158c37924c91` on
Darwin 25.6 arm64 with Apple clang 21.0.0. The disposable CMake Release build
used `-O3 -DNDEBUG`, shared libraries, MPFR/Qt/Gist disabled, one thread, seed
1, one solution, and a 5 s search cutoff. Each manifest-A model ran at
`(c_d,a_d)=(1,1),(8,2),(32,33)`. The 12 completed rows retained identical
solutions/nodes/failures/propagations/peak depth after instrumentation was
removed. All three `black-hole 2` rows reached the cutoff both ways, so their
counts are five-second window profiles, not completed-search totals.

Across the 15 runs there were 25,711,934 iterator tells: 5,019,643 (19.52262%)
did work, 20,692,119 (80.47671%) were true no-ops, and 172 (0.000669%)
failed. Work classified as 2,528,117
endpoint edits, 1,601,141 range deletions, and 890,385 splits. Counters below
are `calls/work/no-op/failure/endpoint/deletion/split`; a zero row is an observed
uninformative family/depends combination, not an estimate.

| family | depends | counts |
| --- | ---: | --- |
| `narrow_r` | 0 / 1 | `0/0/0/0/0/0/0` / `0/0/0/0/0/0/0` |
| `inter_r` | 0 / 1 | `306/0/306/0/0/0/0` / `0/0/0/0/0/0/0` |
| `minus_r` | 0 / 1 | `89066/6989/82068/9/3267/1326/2396` / `0/0/0/0/0/0/0` |
| `narrow_v` | 0 / 1 | `2772205/1241237/1530968/0/672310/440326/128601` / `0/0/0/0/0/0/0` |
| `inter_v` | 0 / 1 | `972/0/972/0/0/0/0` / `0/0/0/0/0/0/0` |
| `minus_v` | 0 / 1 | `22434633/3750031/18684602/0/1840237/1156346/753448` / `414752/21386/393203/163/12303/3143/5940` |

The five-model totals by restoration setting were:

| model | setting | calls/work/no-op/failure | endpoint/deletion/split | max lead/FIFO | rescue overflow |
| --- | --- | ---: | ---: | ---: | ---: |
| job-shop | 1/1; 8/2; 32/33 | `29573/2298/27272/3`; `29650/2322/27325/3`; `29843/2369/27471/3` | `1081/437/780`; `1082/441/799`; `1104/448/817` | `1/0`; `1/0`; `1/0` | 0; 0; 0 |
| qcp | 1/1; 8/2; 32/33 | `270639/6704/263935/0`; `335038/7034/328004/0`; `850955/19338/831617/0` | `4765/1896/43`; `5081/1930/23`; `12974/6321/43` | `0/1`; `0/1`; `0/1` | 0; 0; 0 |
| sports-league | 1/1; 8/2; 32/33 | `1134873/164184/970689/0`; `1484918/229872/1255046/0`; `6454184/930421/5523763/0` | `113789/43639/6756`; `157816/62521/9535`; `481828/335593/113000` | `1/1`; `1/1`; `1/1` | 0; 0; 0 |
| multi-bin-packing | 1/1; 8/2; 32/33 | `105680/4064/101559/57`; `141905/5723/136130/52`; `167167/11599/155514/54` | `2550/750/764`; `3181/1110/1432`; `6572/1283/3744` | `0/0`; `0/0`; `0/0` | 0; 0; 0 |
| black-hole (5 s) | 1/1; 8/2; 32/33 | `5116871/1204948/3911923/0`; `5604144/1253275/4350869/0`; `3956494/1175492/2781002/0` | `628979/417111/158858`; `604316/448733/200226`; `502999/278928/393565` | `23/3`; `23/3`; `23/3` | 5603; 6606; 138702 |

The streaming counters recorded 37,822,989 processed domain pairs and 720,103
external-input pairs, 3,126,759 actual pair stores, and 26,629,088 moved/copied
bytes. Allocations requested 6,282,392 pair bytes: 150,911 independent rescue
overflows, 20,393 dependent initial-capacity allocations, and 1,408 dependent
growth allocations. External subtraction input was exhausted 2,394,063 times;
only 1,265,502 of those had also consumed every unread domain pair, leaving
1,128,561 distinct suffix-preservation cases. Maximum observed live/capacity
was 24/33 pairs. The runs made 23,515,912 variable clones; clone totals fell
from 10,148,923 at 1/1 to 8,384,237 at 8/2 and 4,982,752 at 32/33. Iterator
tells were the first measured update on 5,349,768 clones. These context counts
show the expected restoration-policy shift; they are not timings.

The first counter pass called an unchanged post-call domain a no-op, which
incorrectly included failed tells because iterator failure preserves the
variable's storage. A second explicit-event pass instrumented every iterator
`fail(home)` return and the failing `minus_v` scalar shortcut. It reproduced
all completed-row call totals exactly and found the 172 failures above; the
black-hole windows had zero failures. The corrected tables subtract failures
from the earlier post-state-unchanged count. The bounded public-seam probe covered all six families with both depends
values, plus no-op, endpoint trim, hole/deletion, one split, two splits, and an
adversarial subtraction. The adversarial domain
`[0,20],[30,40],[50,60],[70,80],[90,100]` minus odd singleton cuts 1 through
19 emitted 11 fragments from the first source range while four source ranges
remained unread: positive lead 10, FIFO overflow at occupancy 3, final 15
ranges. Its exact result was identical for depends false/true. Hand totals
included one failure and five working `minus_r` calls per depends value, with
zero true no-ops and `endpoint/deletion/split=1/1/3`. Its `minus_v` case likewise
had two working calls, one failure, and zero true no-ops per depends value.

Recommendation: retain the current automatic rescue capacity of two as the
small default. It covered every completed non-black-hole control and all but
150,911 of 25.7 million aggregate calls (0.59%); separating the 172 failures
does not change that conclusion. The exceptional allocation
path remains necessary, and neither two nor any other finite capacity is
universally sufficient. Rank follow-up mutation work as independent
`minus_v`, independent `narrow_v`, dependent `minus_v`, then independent
`minus_r`; the observed intersections are overwhelmingly cheap no-ops and do
not justify priority from this sample.

Counter definitions, exact field headers, instrumentation locations, commands,
and the correction rule are retained at
`/private/tmp/compact024-counter-definitions.md` (SHA-256
`4358878f80135667a089f99e5f653a255151c2b8a3db703ef5d70337214645c7`).
Disposable artifacts are `/private/tmp/compact024-{model}-{c_d}-{a_d}.txt`
(instrumented rows), `/private/tmp/compact024-clean-{model}-{c_d}-{a_d}.txt`,
and `/private/tmp/compact024-probe.{cpp,out}`. Representative SHA-256 values:
probe source `e8aa053db2f1c23f21e633286398e0e37ba10aa151cc6bafadf696071f7e3b84`,
probe output `db4daf962b7a23de8bea01f263bb5451e1921cc9206e11a0d1381734b419fd9b`,
instrumented job-shop 1/1
`6b62e343f03c20ffcf6911a39cb42aba4bc533898419c5ead632f66a1e7cf8b4`,
instrumented black-hole 32/33
`6190ce7199919be7c6aba73da24fcdd15f6366829c691ad6e2c2951ec994e04c`,
and clean job-shop 1/1
`7c8ba2aaa3d9b8f3cd079c1a038933f7f4db794d67ec2775c28fd9682c0f6b15`.
The explicit-failure probe is `/private/tmp/compact024-fail-probe.out`
(`b6318658d71ea77cf0c5f7156ff81766e01df3f6e6c55ce997bc7437773bacf1`);
representative correction rows are
`/private/tmp/compact024-fail-job-shop-1-1.txt`
(`2d2b4b446c5342faa748fed786f6e492a9c8849e8afdc27a91b35a502b5408c6`)
and `/private/tmp/compact024-fail-multi-bin-packing-1-1.txt`
(`47f451e5f2f7a10f20659af0c453d7dad1cbdd9ccbde2c86d3ec7bf5c555c852`).
After the correction instrumentation was removed, all 12 completed semantic
comparisons were rerun and again matched the full-pass statistics; the rework
job-shop 1/1 output is `/private/tmp/compact024-rework-clean-job-shop-1-1.txt`
(`403c46178f3d866a75ae83246c13181132f888958cc7b449711abc4e0f0dd53b`).
After removing every counter/probe from the repository, the clean integer test
binary SHA-256 was
`f94c6c11febfb86ac768dfa573e8dec6d9b83b3d3bad7567c5f8aeaf5d22c0cc`;
`Int::Basic` and `Int::Dom` passed at three iterations. The clean source tree
has no production or test change from this study.

## Result

Measured iterator-tell shapes, work, failures, pair traffic, allocation reasons, unread-range pressure, and restoration context across the 15 core configurations and bounded probes; retained a two-pair common rescue buffer with exceptional adoptable storage.

Validation:

- Independent verifier passed corrected snapshot W8f28bd42dcd59db2; coordinator comparison returned equal=true.
- Raw artifacts recomputed to 25,711,934 calls: 5,019,643 work, 20,692,119 true no-ops, and 172 failures; category and per-row totals agree.
- Maximum observed lead was 23 and 150,911 rescue overflows occurred (0.58693% of aggregate calls); adversarial lead 10 proved no finite rescue capacity is universal.
- All 12 completed clean semantic reruns matched instrumented statistics; Int::Basic and Int::Dom passed three iterations after all instrumentation was removed.
