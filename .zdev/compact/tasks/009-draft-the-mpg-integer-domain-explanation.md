+++
schema_version = 1
id = "compact-009"
key = "mpg-domain-docs"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "normal"
blocked_by = ["compact-008"]
+++
# Draft the MPG integer-domain explanation

## Outcome

The separate MPG repository has an accurate, build-verified, uncommitted RST draft explaining Gecode integer domains and the accepted compact implementation.

## Context

The maintained book source is `/Users/zayenz/gecode/mpg/rst/content/variables/index.rst`. This task intentionally produces an uncommitted artifact in that separate repository, as settled in `brief.md`; the zdev task result records the exact MPG diff and verification, while the Gecode feature commit owns only its task completion record. Update the implementation-oriented “Programming variables” material only after representation terminology is stable.

## Boundaries

- Record the MPG repository's starting status and preserve all pre-existing edits and untracked files.
- Modify only the relevant MPG RST and any directly required MPG example or test source in `/Users/zayenz/gecode/mpg`.
- Do not commit, integrate, or publish the MPG changes; leave the intended draft uncommitted for its own repository workflow.
- Do not change Gecode production code or claim that width-specialized variables have been implemented.
- Match the existing MPG voice and level rather than adding a standalone design report.

## Done when

- [x] The programming-variables material accurately describes bounds mode, sparse canonical ranges, public iteration, tell behavior, and copying/recomputation implications at the book's appropriate level.
- [x] The text distinguishes the accepted compact representation from the old XOR list without documenting temporary instrumentation or provisional policies.
- [x] Any examples or cross-references remain valid against the candidate Gecode checkout.
- [x] The intended MPG diff is isolated from its recorded starting state, remains uncommitted, and the Gecode worktree changes only through the zdev completion record.

## Validation

- Run `make docs` in `/Users/zayenz/gecode/mpg`.
- Run the relevant MPG `make test` examples against the candidate Gecode checkout.
- Inspect the MPG diff for RST structure, terminology, generated-reference validity, and unrelated changes, and confirm no MPG commit was created.

## Result

Drafted the MPG explanation of compact integer-domain storage; the external MPG edit remains intentionally uncommitted.

Validation:

- Independent verification passed from snapshot W13abdf35ef7cd5c9. Strict make docs passed, all 73 generated examples passed against Gecode 39ba5e8e7adf9e3efd2c4441874d6c5a6300649a, git diff --check passed, Gecode stayed clean, and MPG stayed on main at b13a39d236ea9b3395d99689d2aa2e8f001ca4b3 with only rst/content/variables/index.rst added to its recorded pre-existing dirty state.
