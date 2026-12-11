+++
schema_version = 1
id = "compact-word-047"
key = "repair-range-list-copy-input"
area = "compact-word"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = ["compact-word-046"]
+++
# Remove the uninitialized input read from range-list copy

## Outcome

RangeList::copy builds a fresh range list without reading the previous output pointer; integer and set tracing retain their behavior.

## Context

The October 2 investigation reproduced task046's trace-posting sanitizer abort without DomEq: placement-constructing IntTraceView over 0x11-filled storage fails in both selected and prototype sources. RangeList::copy in gecode/kernel/range-list.hpp initializes its sentinel from r although r is output-only. IntTraceView construction/update and SetTraceView construction/update can supply uninitialized pointers. A disposable sentinel.next(nullptr) change passes the original failing fixture and all 16 task044 DomEq signatures under ASan/UBSan. Begin with those callers and test/int/basic.cpp's focused Test::Base pattern; reproduce the evidence rather than relying on the ignored investigation directory.

## Boundaries

- Make the smallest shared kernel correction; preserve RangeList::overwrite, allocation/ownership and empty/nonempty copy behavior. Parent integration is separate.
- Keep task044–046 evidence byte-identical. Do not adopt the two-word candidate or run task035 qualification.

## Done when

- [x] RangeList::copy does not evaluate the previous output pointer and preserves ordered values, termination and empty-list results.
- [x] One focused regression reproduces the actual copy/trace construction failure under UBSan before the fix and passes after it; cover empty and nonempty input without expanding the test framework.
- [x] Matching rebuilt code passes the original filled-heap trace-posting reproduction and all 16 task044 DomEq semantic signatures without sanitizer diagnostics; relevant integer/set trace initialization and clone-update checks pass.

## Validation

- Use assertions and ASan/UBSan with the investigation's 0x11 prefill/heap-fill reproduction. Keep headers and rebuilt libraries matched; do not reuse a trace implementation compiled from unfixed headers.
- Run existing Int::Basic/Int::Dom and focused set-domain checks plus a bounded trace clone/update check. Add only the demonstrated regression coverage. No new allocation/fault campaign is needed unless ownership changes.

## Result

Removed the output-pointer read in RangeList::copy with one kernel-line fix and one focused regression; overwrite and ownership unchanged.

Validation:

- Independent verification PASS at W9999fd7ce9493264; unchanged snapshot.
- UBSan before failure and clean after pass; 100 integer and 117 set executions; tracing constructor and clone updates; 32 matched DomEq signatures; original rebuilt prototype filled-heap fixture clean.
- Matching rebuilt sources/libraries and loaded paths checked; 1935 task044-046 evidence files byte-identical; git diff --check clean.
