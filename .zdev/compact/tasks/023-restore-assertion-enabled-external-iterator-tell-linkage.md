+++
schema_version = 1
id = "compact-023"
key = "export-domain-invariant-check"
area = "compact"
status = "done"
complexity = "standard"
afk = true
priority = "high"
blocked_by = []
+++
# Restore assertion-enabled external iterator-tell linkage

## Outcome

External programs can instantiate compact integer iterator tells with assertions enabled and link against Gecode shared libraries.

## Context

IntVarImp::consistent is defined out of line in int.cpp and declared without GECODE_INT_EXPORT in var-imp.hpp. Assertion-enabled inline narrow_ranges calls it. A small external program using IntView::inter_r with an IntVarRanges input fails to link against the compact shared library with undefined IntVarImp::consistent. Disabling assertions hides the reference, so the existing Release test binary does not cover this integration defect.

## Boundaries

- Apply the existing member-export convention to the invariant checker or an equally small visibility correction; retain assertion checks and hidden visibility for unrelated internals.
- Do not expose pair storage publicly, change ABI layout, disable assertions or change compiler visibility globally.
- Use a disposable external compile/link probe instead of adding a new maintained example or test framework.

## Done when

- [x] An external program using public IntView iterator-tell interfaces, without private subclasses or library-build export macros, compiles, links and runs with assertions enabled.
- [x] The corrected library exports the referenced checker as required by its inline consumers, while ordinary NDEBUG consumers still link and run.
- [x] Validate against assertion-enabled and Release shared-library configurations using the repository visibility settings. The external check uses the matched generated headers and appropriate runtime library path.

## Validation

- Demonstrate the pre-fix assertion-enabled link failure and corrected success with the same consumer and toolchain.
- Build the affected shared library and focused integer tests; run the external assertion-enabled and NDEBUG probes.

## Result

Exported IntVarImp::consistent through the existing integer member-export convention so assertion-enabled inline iterator tells link for external shared-library consumers without changing storage, layout, assertions, or global visibility.

Validation:

- Independent verifier passed snapshot W5cff9714f5251582; coordinator comparison returned equal=true.
- The identical public IntView::inter_r consumer reproduced the pre-fix undefined symbol and linked and ran after the correction.
- Assertion-enabled Debug and NDEBUG Release shared builds passed with matched generated headers and runtime library paths; nm confirmed the checker is exported.
- Focused Debug IteratorTellDelta and IteratorTellOrdering tests passed.
