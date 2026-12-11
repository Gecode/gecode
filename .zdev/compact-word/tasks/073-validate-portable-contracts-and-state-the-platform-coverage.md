+++
schema_version = 1
id = "compact-word-073"
key = "audit-followup-portability"
area = "compact-word"
status = "open"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-072"]
+++
# Validate portable contracts and state the platform coverage honestly

## Outcome

The selected candidate has verified local portability contracts and a precise list of untested platform/toolchain obligations for later qualification.

## Context

Read the selected combination, task003's portable operations and gecode/support/int-type.hpp, plus the current brief and existing compiler/test setup. The retained timing evidence is Apple arm64; Darwin leak detection and other platforms remain unvalidated. Portable clz/ctz/popcount and low-mask helpers must preserve zero and64-bit boundary contracts; two-word decoding adds63/64 and127 boundaries and negative aligned bases. Compile-path coverage is not runtime performance coverage.

## Boundaries

- Use available supported local compilers/configurations and existing build/test machinery; do not provision remote hosts, install toolchains, change CI services or claim MSVC/Linux/x86 execution without actual access.
- No new portability abstraction or exhaustive new test matrix. Missing platforms remain explicitly unvalidated and are a late human-dependent qualification concern.
- If a genuine defect needs a source repair, retain it as a new candidate patch and invalidate/repeat affected comparison evidence; do not label stale timing as covering repaired bytes.

## Done when

- [ ] Verify the chosen candidate uses the portable helper contracts rather than unguarded compiler-only builtins or undefined zero/full-width shifts.
- [ ] Run supported available local release/assertion/sanitizer checks and document compiler, target and exercised fallback paths. Use existing focused helper fixtures where present.
- [ ] Record actual sizes/alignment for the owner, general cursors and affected support iterators, and identify code relying on64-bit pointers or compiler layout assumptions.
- [ ] Provide an explicit coverage table distinguishing executed, compile-only and untested platforms/configurations, including any leak-sanitizer limitation.
- [ ] Specify the minimum outstanding nonlocal checks for task035 and the concrete external prerequisite; no inaccessible platform is silently waived or turned into a false pass.

## Validation

- Run existing bit-operation, domain/iterator, support/tell and fault tests relevant to the changed seams; add a focused case only for a real uncovered portability defect.
- Check the final source against the selected comparison inputs; if changed, record which measurements are invalid and must be repeated.
- No new timing collection in this task unless separately authorized under the existing approved contract.
