+++
schema_version = 1
id = "compact-word-059"
key = "recover-followup-start"
area = "compact-word"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Make the retained candidate and follow-up instructions reproducible

## Outcome

A fresh worker can reconstruct the actual two-word candidate, find the usable evidence, and distinguish experimental source from checked-in source without relying on deleted temporary plans.

## Context

Read the brief's Current follow-up — October 17 section first. The branch contains the one-word implementation; build/task052/src-candidate is the retained two-word experiment. task058/README.md gives the ordered reconstruction, but its checker still expects an approved plan under /private/tmp/compact-word-followups.341ZUs/. That file can disappear. misc/compact-inline-word/development.md also needs reconciliation with the current worktree and aligned admission. Start with task052/run.py, reconstruction.json and identity.json, plus task058/check.py and checks.json, the retained patches, and the actual existing build libraries. Patch and helper names in this context are under misc/compact-inline-word unless otherwise stated. The quiet-run replay.py is a collection launcher that writes records and invokes freeze()/run(); inspect it as source only, never execute it during this untimed recovery task.

## Boundaries

- Preserve historical checks, raw measurements, approved outcomes and rejected variants; do not fabricate a missing approved plan, substitute guessed bytes, or claim an old checker passed when it did not.
- Use one short durable reconstruction/check entry point in the existing experiment tree, reusing existing helpers where useful. No new artifact registry, source-hash database, broad archival copy, or build framework.
- Do not modify production domain algorithms, numerical policy, parent source, or installed libraries.

## Done when

- [x] Reconstruction from tracked inputs alone reproduces the relevant task052 candidate sources, including task047's kernel fix, or identifies a concrete missing tracked input and stops rather than guessing.
- [x] Current development instructions distinguish branch HEAD, retained candidate, historical controls, source roots, matching build configuration and actual library loading; stale arbitrary-base/current-worktree claims are corrected.
- [x] A prospective read-only replay/check can inspect the new follow-up inputs without the missing /private/tmp plan. It states exactly which historical checks are unavailable and does not rewrite task058 history.
- [x] If the quiet October16 raw results still exist, preserve only the small necessary admission/analysis/session inputs and replay command for the next policy task; otherwise explicitly record their absence. Keep raw outputs immutable and do not invent a rerun.
- [x] Provide exact commands and expected semantic/check summaries for the fresh worker, with the minimum durable files required.

## Validation

- Run the reconstruction/read-only check from a fresh temporary source directory and compare the changed source files against the existing retained candidate where available.
- Run one existing untimed domain/traversal check with matching libraries and show the loaded paths. Do not collect timings.
- No new permanent tests are expected; check documentation paths and command arguments and run zdev check.

## Result

Added tracked reconstruction and read-only follow-up checks, reconciled development instructions, and retained minimal quiet October16 inputs; historical NOT READY outcomes remain unchanged.

Validation:

- Independent verification PASS at Wb559083fd4667b8a; fresh reconstruction matches all 1297 task052 and retained candidate files including task047.
- Six existing untimed traversal cases pass with documented task050 libraries actually loaded; no builds, timing collection or profiling.
- Six quiet files byte-identical; offline checks, documentation links and arguments, Ruff, ty, git diff --check and zdev check pass. Historical missing plan and checkout-specific checks explicitly disclosed.
