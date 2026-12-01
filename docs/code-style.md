# Code style

Use clang-format **22** for first-party C and C++ sources. `.clang-format`
defines the exact formatting; `.editorconfig` supplies the matching editor
defaults.

## Formatting

C++ uses four-space indentation and a 120-column limit. Braces stay on the
opening line, namespace bodies remain indented, and pointer and reference
markers bind to the type. Function definitions retain a separate
return-type line. Include order and comment wrapping are preserved. Comment
indentation follows the surrounding code, including copyright notices and
Doxygen text.

Four spaces distinguish nested control flow. The 120-column limit leaves room
for namespace-qualified calls, templates, and generated scheduling expressions.
A comparison across six representative files produced 9,411 lines at 100 columns
and 9,299 at 120, versus 9,665 at 80. Only 146 additional lines exceeded 100
columns at 120, so the wider limit mainly avoids awkward wrapping. Continuation
indentation stays at four spaces; comments retain their existing wrapping.

Python uses four spaces; CMake and YAML use two. Editor settings belong in
`.editorconfig` rather than per-file indentation headers.

## Generated files

The variable-header generator formats its output with clang-format 22. Set
`CLANG_FORMAT` to its executable, or put `clang-format-22` or `clang-format`
on `PATH`. Builds using the checked-in headers do not require this tool.
Apply changes to the generator or its inputs, regenerate the outputs, and
check freshness. Formatting the checked-in outputs alone would make the next
regeneration undo the change.

The generated FlatZinc parser and lexer retain Bison and Flex formatting;
their upstream scaffolding is excluded from clang-format. Regenerate these
files from `.yxx` and `.lxx` inputs rather than editing the output by hand.

## Naming

Functions, variables, and members use `snake_case`. Types retain `PascalCase`
and macros `UPPER_CASE`. Enum constants use `UPPER_CASE` or `PascalCase`:
existing constants keep their case, and a new enum uses `PascalCase`, as in
`EndReason::Limit`, unless `UPPER_CASE` suits it better. Existing private-member
leading or trailing underscores are accepted when the name itself is snake_case.

Constants may use `UPPER_CASE`, and so may functions that stand for constant
values. Modification events and propagation conditions (`ME_INT_VAL`,
`PC_INT_DOM`), propagator status helpers (`ES_SUBSUMED`, `ES_FIX_PARTIAL`),
and branching selectors (`INT_VAR_SIZE_MIN()`, `INT_VAL_MIN()`) belong to the
same vocabulary as the enum constants they appear with, such as `ES_FIX` and
`IRT_EQ`, and keep their spelling.
Names should separate words and describe their purpose. A casing check cannot
identify word boundaries in names such as `dfsengine` and `modeventdelta`;
those require explicit review.

Representative API changes include:

| Previous spelling | Current spelling |
|---|---|
| `IRT_LE`, `FRT_LE`, `SRT_LE` | `IRT_LT`, `FRT_LT`, `SRT_LT` |
| `RM_NONE`, `RM_CONSTANT`, `RM_LINEAR`, `RM_LUBY`, `RM_GEOMETRIC` | `RESTART_NONE`, `RESTART_CONSTANT`, `RESTART_LINEAR`, `RESTART_LUBY`, `RESTART_GEOMETRIC` |
| `RM_PMI` | `RM_RIMP` |
| `TT_FIXP`, `TT_FIXS`, `TT_FIXE` | `TT_FIXED_PROCESSING`, `TT_FIXED_START`, `TT_FIXED_END` |
| `SRT_DISJ`, `SRT_CMPL` | `SRT_DISJOINT`, `SRT_COMPLEMENT` |
| `SOT_DUNION`, `SOT_INTER` | `SOT_DISJOINT_UNION`, `SOT_INTERSECTION` |
| `SM_STAT` | `SM_STATISTICS` |
| `RR_NO`, `RR_SOL`, `RR_CMPL`, `RR_LIM` | `RR_NONE`, `RR_SOLUTION`, `RR_COMPLETE`, `RR_LIMIT` |
| `SearchTracer::AOE` | `SearchTracer::OTHER` |
| `CPLT_ASSIGNMENT` | `COMPLETE_ASSIGNMENT` |
| `MT_ANY`, `MT_NOT`, `MT_FIRST` | `MATCH_ANY`, `MATCH_NOT`, `MATCH_FIRST` |
| `EF_MRKLB`, `EF_MRKUB`, `EF_LM`, `EF_UM`, `EF_DEL` | `EF_MARKED_LBC`, `EF_MARKED_UBC`, `EF_MATCHED_LBC`, `EF_MATCHED_UBC`, `EF_DELETED` |
| `RET_FST`, `RET_LST` | `RET_START`, `RET_FINISH` |
| `IT_SHRT` | `IT_SHORT` |
| `BT_COMP` | `BT_COMPLEMENT` |
| `EVENT_CHCK`, `EVENT_PRUN` | `EVENT_CHECK`, `EVENT_PRUNE` |
| `nooverlap(...)` | `no_overlap(...)` |
| `binpacking(...)` | `bin_packing(...)` |
| `modeventdelta(...)` | `modevent_delta(...)` |
| `dfsengine(...)` | `make_dfs_engine(...)` |
| `clearall(value)` | `clear_all(value)` |
| `arg2intvarargs(...)` | `to_int_var_args(...)` |

Strict-less relation constants use `_LT`; `_LQ` continues to mean less-or-equal.
The former `_LE` names have no compatibility aliases, and neither do the other
former constant spellings in the table.

Qt overrides and other external interfaces retain the spellings their APIs
require. Parser tokens and protocol strings remain unchanged.

## Enums

New enums are `enum class`. Use a plain `enum` only where an existing API
requires it, or where the values are bits or bit positions held in an `int`,
as with `TraceEvent`.

A public enum converted from a plain enum keeps its `UPPER_CASE` constants
usable without qualification through `using enum`, on the line after the enum
and at the same scope:

```cpp
enum class IntRelType { IRT_EQ, IRT_NQ, ... };
using enum IntRelType;
```

`using enum` cannot name a dependent type, so an enum in a class template
declares one `static constexpr` alias per constant instead, as
`CompactStatus<Advisor>::StatusType` does.

A new enum names its constants in `PascalCase` and is always used qualified,
as in `MetaEvent::Solution`, so it has no `using enum`.

Give an enum operators only if its values form a real bit set. `IntPropLevel`
is the one such enum, with `operator|`, `operator&`, and `operator|=`. Test a
bit with `(ipl & IPL_BASIC) != IPL_DEF`. Its underlying type is unsigned
because `IntPropLevels` stores levels in bit-fields, where a signed type would
change their values.

All other conversions are explicit: `std::to_underlying` or `static_cast` for
an array index, a bit position, or a packed field, and `static_cast` back to
the enum. A command-line option that chooses an enum value is a
`Driver::EnumOption`, which needs no casts.

## Parameter lists and forceinline

An empty parameter list is `()`, also in function pointer types and
`std::function` signatures. `(void)` is a C spelling and stays only in C
sources, where it means something different.
`modernize-redundant-void-arg` enforces the rule. A cast to `void` that discards
a value, such as `(void)new (p) T()`, is a different construct and stays.

`forceinline` stays lowercase, although it is a macro, so that it reads like
`inline`.

## Checking changes

Put LLVM 22 tools on `PATH`, or set `CLANG_FORMAT` and `CLANG_TIDY` to their
executables. The checker rejects other major versions. Use:

```sh
uv run misc/check.py format
uv run misc/check.py format-check
uv run misc/check.py lint --build-dir build/local
uv run misc/check.py all --build-dir build/local --jobs 4
```

CMake provides `format`, `check-format`, `check-lint`, and `check-extended`
targets for the same commands. Formatting checks need no configured build.
Lint requires a Ninja or Makefiles compilation database configured with
`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`; it checks compiled sources and their
maintained headers. The command reports sources outside that build so optional
modules cannot silently disappear from the coverage report.
Bison/Flex grammar syntax is reviewed manually; clang-tidy checks the owned C++
action ranges in their generated translation units.

The extended command also checks the changelog and generated-source freshness,
builds the configured targets, runs CTest integrity and enabled fault suites,
installs into `check-install` under the build directory, and builds, tests, and lints the
allocator and public-test-component package consumers. It also builds the
documentation (Doxygen 1.18.0 or newer). The full `check-standard` and
`check-sweep` suites remain separate targets: the standard suite alone contains
over 54,000 cases and defaults to five iterations per case.
Besides LLVM 22, the extended check requires uv, Bison 3.8.2, Flex 2.6.4, Ninja,
and Doxygen 1.18.0 or newer. Configure with `BUILD_TESTING`, `GECODE_INSTALL`,
`GECODE_ENABLE_ALLOCATOR`, search, integer variables, minimodel, and driver
enabled. Lint always analyzes assertions by undefining `NDEBUG`, regardless of
the selected build type. Ordinary compilation and runtime tests retain the
configured build settings.
Enable optional and experimental modules in the build when checking them;
platform-specific code also needs its corresponding CI toolchain. Normal
builds use checked-in generated sources and do not require LLVM tools.

Performance checks cover hidden loop copies, associative-container lookup,
vector growth, string operations, and missed moves as well as unnecessary
copies. Use `'\n'` inside a formatted record. Flush explicitly when publishing
a solution, progress update, protocol response, or complete diagnostic; a
printer should not flush each row of a multi-line solution.
The unused-return-value check accepts explicit `(void)` discards for reviewed
operations such as ownership handoff after successful engine construction.

`performance-unnecessary-value-param` reports parameters that are copied but
only read. Take such a parameter by `const&`. When the callee keeps the value
and the type has a real move constructor, such as `std::function`,
`std::string`, `std::vector`, or a branching configuration, take it by value
and `std::move` it into place instead.

Gecode's shallow handles are trivially copyable, so the check never reports
them: `Home`, the groups, `Pos`, `Reify`, the variables (`IntVar` and so
on), the variable arrays and `ViewArray`, the open variable and view lists,
`LocalHandle`, `AFC`, and the views. Copying one copies a few pointers or ids,
with no reference count or allocation, and Gecode code relies on their value
semantics. Keep them so: define no copy member, move member, or destructor
for a handle that only copies its members, or default it on its first
declaration. `test/array.cpp` asserts the property. Owned and reference-counted
types are not exempt: `SharedHandle` types such as `IntSet`, `TupleSet`,
`DFA`, `Rnd`, `Action`, and `CHB`, `SharedArray`, the `*Args` arrays, `REG`,
strings, and callbacks. Their copies touch a reference count or allocate, so
they follow the rule above. `FloatVal` is trivially copyable, so the check
does not report it, but it is two doubles, not a handle: pass it by `const&`.

Special members follow the rule of zero: a class whose members copy, move,
and destroy themselves declares no copy member, move member, or destructor.
Where a special member must be declared, for example a default constructor
beside other constructors or a virtual destructor, write `= default` instead
of an empty body or a member-wise copy, on the member's first declaration in
the class. A member defaulted out of line is user-provided and keeps the
class non-trivial. Virtual destructors may stay out of line: their class is
never trivial, and one defined in a .cpp file decides where the vtable is
emitted. A member that must not be called is a public `= delete`, not a
private member without a definition. `modernize-use-equals-default` and
`modernize-use-equals-delete` enforce these rules.

Some hand-written members stay, each after a
`// NOLINTNEXTLINE(modernize-use-equals-default)` line. Cloning constructors
such as `Space(Space&)` are copy constructors despite their non-const
parameter, so the compiler declares no implicit copy or move constructor beside
them. They take their source by non-const reference because cloning writes
forwarding pointers into it, and they update their variables with `update()`.
An empty default constructor stays where defaulting it would change what
value-initialization does: `T()`, `T{}`, and the `alloc<T>(n)` functions of
spaces, regions, and the heap zero a class whose default constructor is not
user-provided, while the empty constructor leaves fields without an initializer
untouched. A constructor whose body is empty only in some configurations stays
as well.

Comparisons use the C++20 forms. A class whose equality compares every field
declares `bool operator==(const T&) const = default;`. A class ordered
lexicographically by its fields in declaration order declares
`auto operator<=>(const T&) const = default;` instead, which also provides
`==`; its header includes `<compare>`. Declare no `operator!=` and no `<`,
`<=`, `>`, or `>=` beside them: the compiler rewrites `a != b` as
`!(a == b)` and the relational operators through `operator<=>`, in either
argument order. A hand-written `operator==` stays where equality is not
field-wise, for example a deep comparison of a shared object or a comparison
of the address an allocator refers to, and it gets no `operator!=` either. A
hand-written `operator<` stays where the order is not the field order, such
as a sort key. Operators that build modelling expressions, such as
`IntVar < IntVar`, keep all their operators, and so do the possibly/certainly
interval comparisons of `FloatVal`. The kernel's heterogeneous `ConstView`,
`VarImpView`, and `DerivedView` templates keep `operator!=`: without it, their
reversed `operator==` candidates would join every view comparison. A class
with both an implicit converting constructor and an implicit conversion
operator keeps `operator!=` as well. `TupleSet` is one: without its
`operator!=`, `true != t` is ambiguous between its `int` constructor and its
`bool` conversion. Rewriting
covers only operator expressions, so write `a != b`, not `operator!=(a, b)` or
`a.operator<(b)`. No clang-tidy check enforces this rule.

A const/non-const overload pair stays a pair unless one member with an
explicit object parameter, `template <class Self> auto& f(this Self&& self)`,
removes a duplicated body of more than one statement, not counting `assert`,
or a `const_cast` forwarding idiom. A pair whose bodies are one statement each
stays: the merged template is not shorter. Merge only when the merged member
returns the same type and accepts the same receivers as the pair, including
rvalues and calls through derived classes. A member reached through `self`
is looked up in the receiver's class, so a derived class can hide it, and a
class that inherits privately and re-exports the member with `using` makes
the base inaccessible, so the call no longer compiles. Storage reached
through a pointer does not inherit const from `self`; return it through
`std::forward_like<Self&>`. An explicit-object member cannot be virtual or
static, takes no trailing cv or ref qualifier, and its address is a plain
function pointer rather than a member pointer. The merged member is a
template over `Self`, so its definition must be visible to callers: a pair
defined in a .cpp file moves to a header. `Matrix::operator()` keeps its pair
for the derived-class reason: its two bodies duplicate a range check, but a
merged member would reject a privately derived matrix. No clang-tidy check
enforces this rule.

Never add `noexcept` to a potentially throwing operation just to satisfy a
diagnostic. Review `noexcept` guarantees, destructor triviality, and math
promotion against allocation-failure handling and interval-rounding semantics.

## Clang-tidy check selection

`.clang-tidy` enables the `bugprone`, `concurrency`, `misc`, `modernize`,
`performance`, `portability`, and `readability` groups as a whole, and the
analyzer groups `core`, `cplusplus`, `deadcode`, `nullability`, `optin`,
`security`, `unix`, and `valist`. Checks from `cert`, `cppcoreguidelines`,
`google`, and `hicpp` are named one by one. When a new diagnostic appears, fix
the code. Use a `NOLINT` naming the check and the reason only for a false
positive or a deliberate exception. Add an exclusion only for a reason like
those below.

Review fix-its before committing them, and build the tests with them.
`modernize-use-using` drops `const` from aliases such as `const_iterator`.
`modernize-use-integer-sign-comparison` turns `x != static_cast<size_t>(-1)`
into a comparison that is always true. `readability-simplify-boolean-expr`
rewrites tests that exercise the comparison operators themselves.
`modernize-loop-convert` calls the element of every loop `i`; give it a name
that fits.

These checks are excluded because the code is deliberately written the way they
reject:

- `bugprone-derived-method-shadowing-base-method`: static polymorphism.
- `bugprone-multi-level-implicit-pointer-conversion`: allocator templates.
- `bugprone-signed-char-misuse`: `signed char` is a small integer here.
- `bugprone-throwing-static-initialization`: tests register through statics.
- `concurrency-mt-unsafe`: `exit` and `getenv` run before threads start.
- `misc-confusable-identifiers`: `I` as a template parameter next to `l`.
- `misc-multiple-inheritance`, `misc-no-recursion`,
  `misc-non-private-member-variables-in-classes`: common and intended.
- `misc-new-delete-overloads`: delete-only overloads are intended.
- `misc-use-anonymous-namespace`: `static` is allowed.
- `modernize-avoid-c-arrays`: fixed tables and space-allocated arrays.
- `modernize-use-std-numbers`: rounded or specification-defined constants, such
  as the TSPLIB value of pi.
- `performance-enum-size`: would change layouts and ABI.
- `performance-no-int-to-ptr`: pointer tagging.
- `portability-template-virtual-member-function`: reports every virtual member
  that a translation unit leaves uninstantiated, and the MSVC builds compile
  them anyway.
- `readability-convert-member-functions-to-static`,
  `readability-make-member-function-const`: views implement a shared interface
  whose members mutate in some views only.
- `readability-implicit-bool-conversion`: `if (p)` is the local idiom.

These checks are excluded because following them makes the code worse or their
reports are mostly noise:

- `bugprone-branch-clone`: parallel cases read better, and none of its reports
  was a bug.
- `bugprone-easily-swappable-parameters`: nearly every posting function.
- `bugprone-implicit-widening-of-multiplication-result`: values are int-sized by
  design.
- `bugprone-inc-dec-in-conditions`: reports sequenced `&&` conditions.
- `bugprone-macro-parentheses`: macro arguments are names or types.
- `bugprone-narrowing-conversions`: casts would silence the reports, not verify
  them.
- `bugprone-switch-missing-default-case`: option values and tests.
- `bugprone-unchecked-string-to-number-conversion`: command-line parsing, where
  a change would alter behaviour.
- `misc-const-correctness`: `const` on shallow handles misleads.
- `misc-header-include-cycle`, `misc-include-cleaner`: umbrella headers and
  `.hpp` files that are not self-contained by design.
- `misc-static-assert`: only reports `GECODE_NEVER`, which is `assert(false)`.
- `modernize-pass-by-value`: most parameters are handles and views with no
  cheaper move, and the rest are strings on setup paths.
- `modernize-return-braced-init-list`, `modernize-use-auto`,
  `modernize-use-designated-initializers`,
  `modernize-use-trailing-return-type`: the written types and forms are useful
  at the declaration.
- `modernize-use-default-member-init`: constructor lists keep all of an actor's
  state in one place, and a default initializer adds stores to clone
  constructors that leave members unset on purpose.
- `modernize-use-nodiscard`: applies to nearly every accessor.
- `readability-avoid-nested-conditional-operator`: compact view code.
- `readability-braces-around-statements`, `readability-identifier-length`,
  `readability-isolate-declaration`, `readability-magic-numbers`,
  `readability-math-missing-parentheses`, `readability-named-parameter`: these
  contradict the existing style.
- `readability-function-cognitive-complexity`, `readability-function-size`:
  propagators are long by nature.
- `readability-redundant-declaration`: documented repeats, and its fix-it breaks
  templates.
- `readability-use-anyofallof`: the loops are clearer.

These analyzer checks are excluded after review of their reports:

- `clang-analyzer-cplusplus.NewDeleteLeaks`: tests register self-owning objects
  with `(void)new`.
- `clang-analyzer-optin.core.EnumCastOutOfRange`: flag combinations.
- `clang-analyzer-optin.cplusplus.UninitializedObject`: `Delta` and similar
  types leave fields unset on purpose.
- `clang-analyzer-optin.performance.Padding`: its one report is a small static
  table whose field order follows the table's columns.
- `clang-analyzer-security.ArrayBound`: cannot see loop invariants or trailing
  arrays.
- `clang-analyzer-unix.Malloc`: cannot see reference counts.

`cppcoreguidelines-prefer-member-initializer` is not enabled: it moves
statements across side effects, such as `e >> n` before an allocation of size
`n`, and into initializer lists guarded by `#ifdef`. The other checks of
`cppcoreguidelines`, `cert`, `google`, and `hicpp` are not enabled because they
are aliases of enabled checks, restate a rejected check, or forbid techniques
that the kernel depends on, such as raw memory and pointer arithmetic. The
`abseil`, `altera`, `android`, `boost`, `darwin`, `fuchsia`, `linuxkernel`,
`llvm`, `llvmlibc`, `mpi`, `objc`, `openmp`, and `zircon` groups target other
projects and platforms.
