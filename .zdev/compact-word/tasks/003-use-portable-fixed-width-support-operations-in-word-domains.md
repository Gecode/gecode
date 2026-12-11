+++
schema_version = 1
id = "compact-word-003"
key = "support-word-primitives"
area = "compact-word"
status = "done"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = []
+++
# Use portable fixed-width Support operations in word domains

## Outcome

Word domains use small reusable bit utilities with efficient native code and defined portable behavior.

## Context

The seed embeds GNU builtins. feature/word-vectors introduced count_leading_zeros_64/count_trailing_zeros_64 in gecode/support/int-type.hpp (helper commit 11cb7d990329ab28e8ff6662be796460e664e1c2), with zero returning 64. Inspect current definitions before reuse; migrate actual seed call sites, including population count where needed. See [development plan](../../compact/background/compact-word-development-plan.md).

## Boundaries

- No whole-branch import, utility framework or runtime CPU dispatcher. Add only operations used by this implementation; do not duplicate word-vectors APIs.

## Done when

- [x] Reuse or port only the needed helper definitions, coordinating names/contracts with word-vectors; domain code has no private compiler-selection machinery.
- [x] Zero counts, fixed-64-bit popcount and any needed masks have explicit zero/full-width contracts without invalid shifts; existing platform configuration and fallback conventions are followed.

## Validation

- Add focused helper-contract checks only where existing tests lack zero, high bit, full word and fallback coverage; compare native and forced portable results.
- Inspect optimized arm64 callers and available x86 cross-compilation; state unavailable compiler/runtime coverage honestly. Run existing Support and affected integer tests.

## Result

Added portable fixed-width Support bit operations, migrated word-domain callers, and registered focused helper-contract coverage.

Validation:

- Release and ASan/UBSan Support, Int::Basic, and Int::Dom checks passed.
- Retained differential and cursor checks passed.
- Arm64 optimized callers and x86-64 cross-compilation showed native bit operations.
- MSVC, 32-bit, and x86 runtime coverage were unavailable and not inferred.
