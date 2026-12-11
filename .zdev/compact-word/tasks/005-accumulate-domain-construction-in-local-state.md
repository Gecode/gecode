+++
schema_version = 1
id = "compact-word-005"
key = "local-construction"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Accumulate domain construction in local state

## Outcome

Standalone IntSet construction avoids repeated partial publication and alias-driven reloads.

## Context

targeted-review/local-constructor.patch reduced diagnostic instructions for word R16 and pair R64. IntVarImp construction currently publishes partial bits and reloads IntSet/output state. Accumulate count/base/bits locally, publish once, and keep the pair destination pointer local. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- Keep the child brief’s representation and ownership constraints; preserve the pair-only branch and historical evidence.

## Done when

- [x] Word and external-pair constructors use local encoding/copy state without changing admission, representation size or failure behavior.
- [x] Mask simplifications are justified by fragmented one-word preconditions and remain defined at negative bases, width 64 and integer limits.

## Validation

- Run existing constructor/domain tests and retained constructor differential/checksum probe; inspect optimized whole constructors for repeated metadata reloads/stores.
- Use matched short standalone-construction instruction measurements, assertions/sanitizers and applicable allocation fault checks. No new broad test suite.

## Result

Accumulate IntSet word encoding and pair copies in local constructor state while preserving admission, layout, and failure behavior.

Validation:

- Independent verifier passed snapshot Wd7c6f6851e56a1ed.
- 17 Int::Basic and Int::Dom tests plus retained differential and boundary/clone checks passed.
- ASan/UBSan, 23 applicable fault tests, focused failpoint checks, codegen inspection, and matched instruction diagnostics passed.
