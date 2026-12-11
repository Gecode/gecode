+++
schema_version = 1
id = "compact-word-023"
key = "restore-stock-fault-suite"
area = "compact-word"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Make permanent allocation-recovery tests valid for inline-word domains

## Outcome

The unmodified checkout's check-fault target tests real pair-allocation failures and passes with inline-word storage enabled.

## Context

test/fault.cpp constructs IntVarPairSpace from {0,1,2,5}, then expects clone allocation and post-clone deletion to throw at IntVarPairBuffer. The domain now stays inline and neither operation reaches that failpoint. Prior successful task017 fault runs apply misc/compact-inline-word/task017/fault-overlay.patch to temporary archives. Read that evidence for useful missing cases, not as a patch to import wholesale.

## Boundaries

- Keep production allocation and capacity policy unchanged. Preserve meaningful clone/growth failure and retry checks; do not disable the test, weaken exception assertions or promote the whole experimental overlay.

## Done when

- [x] Reproduce the stock failure, then use an external-domain fixture that really allocates on clone and grows on the intended deletion.
- [x] Retain checks that source/clone remain usable after failure and retry succeeds; add only a small word-specific allocation/recovery case if existing permanent coverage lacks it.
- [x] A fresh fault-injection build passes stock check-fault without source or test overlays; document which retained experimental checks remain diagnostic only.

## Validation

- Run stock check-fault in its isolated single-threaded configuration and applicable Int::Basic tests. Confirm the armed failure is reached at the intended operation rather than setup; no benchmarks are required.

## Result

Updated the permanent pair-buffer fault fixture to use external storage so clone and growth failure recovery remain genuinely exercised under inline-word domains.

Validation:

- Independent verification reproduced the stock failure, passed fresh single-threaded check-fault and applicable Int::Basic tests, confirmed both intended allocation points and successful retries, and found the frozen snapshot unchanged.
