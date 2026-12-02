# Code style

First-party C and C++ sources are formatted with clang-format **22** according
to `.clang-format`; `.editorconfig` supplies the matching editor defaults.

## Formatting

C++ uses four-space indentation and a 120-column line limit, with opening
braces on the same line, indented namespace bodies, pointer and reference
markers bound to the type, and a separate return-type line on function
definitions. Include order and comment wrapping are preserved; comment
indentation follows the surrounding code, including copyright headers and
Doxygen blocks. Four-space indentation separates nested control flow, and 120
columns leaves room for namespace-qualified calls, templates, and scheduling
expressions without awkward wrapping.

Python uses four spaces; CMake and YAML use two. Keep editor settings in
`.editorconfig` rather than per-file indentation comments.

### Generated files

The variable-header generator formats its output with clang-format 22 (via
`CLANG_FORMAT`, `clang-format-22`, or `clang-format` on `PATH`); ordinary builds
use the checked-in headers and need no LLVM tools. Edit generator inputs and
regenerate rather than editing checked-in outputs by hand.

The generated FlatZinc parser and lexer keep Bison and Flex formatting and are
excluded from clang-format; edit their `.yxx` and `.lxx` inputs instead.

## Naming

- Functions, variables, parameters, and members use `snake_case`. Existing
  leading or trailing underscores on private members are fine when the stem is
  `snake_case`.
- Types use `PascalCase`; macros use `UPPER_CASE`. `forceinline` stays
  lowercase so it reads like `inline`.
- Constants and functions that stand for constant values (`ME_INT_VAL`,
  `PC_INT_DOM`, `ES_SUBSUMED`, `INT_VAR_SIZE_MIN()`) may use `UPPER_CASE`.
- Enum constants use `PascalCase` in new scoped enums (e.g.,
  `EndReason::Limit`), or `UPPER_CASE` in converted legacy enums.
- Separate words clearly; a casing linter cannot catch run-together names such
  as `dfsengine` or `modeventdelta`.
- External interfaces (Qt overrides, parser tokens, protocol strings) keep the
  spellings their APIs require.

For the Gecode 6 to 7 API renames, see
[Gecode 7 migration notes](gecode-7-migration.md).

## C++ conventions

### Enums

New enums are `enum class` with `PascalCase` constants used qualified (such as
`MetaEvent::Solution`). Use a plain `enum` only when an existing API requires
it or when values are bit masks stored in an `int` (such as `TraceEvent`).

Legacy public enums converted to `enum class` keep their unqualified
`UPPER_CASE` constants available via `using enum` on the following line at the
same scope:

```cpp
enum class IntRelType { IRT_EQ, IRT_NQ, ... };
using enum IntRelType;
```

In a class template, where `using enum` cannot name a dependent type, declare
`static constexpr` aliases instead (as in `CompactStatus<Advisor>::StatusType`).

Give an enum bitwise operators only when it models a bit set (`IntPropLevel`,
with an unsigned underlying type because `IntPropLevels` stores it in
bit-fields; test bits with `(ipl & IPL_BASIC) != IPL_DEF`). All other integer
conversions use `std::to_underlying` or `static_cast`; command-line options
selecting an enum value use `Driver::EnumOption`, which needs no casts.

### Parameter lists and value passing

Empty parameter lists are `()`, never `(void)`, including in function pointer
types and `std::function` signatures. `(void)` stays only in C sources; casts
such as `(void)new (p) T()` are value discards, not parameter lists.

Pass non-trivial read-only parameters by `const&`. When the callee takes
ownership and the type has a cheap move (`std::function`, `std::string`,
`std::vector`, branching configurations), take it by value and `std::move` it
into place.

Gecode's shallow handles are trivially copyable and passed by value: `Home`,
propagator/brancher groups, `Pos`, `Reify`, variables, variable arrays,
`ViewArray`, open variable/view lists, `LocalHandle`, `AFC`, and views. Keep
them trivial by declaring no copy/move members or destructor (or defaulting
them on their first declaration); `test/array.cpp` checks this property.
Owned and reference-counted types (`SharedHandle` subclasses such as `IntSet`,
`TupleSet`, `DFA`, `Rnd`, `Action`, `CHB`; `SharedArray`, `*Args`, `REG`,
strings, callbacks) and `FloatVal` follow the `const&` / move rule above.

### Special members

Follow the rule of zero when members already copy, move, and destroy
themselves. When a special member must be declared, write `= default` on its
first declaration (an out-of-line `= default` is user-provided and breaks
triviality; virtual destructors may stay out of line to anchor the vtable).
Forbid operations with a public `= delete`, not an undefined private member.

Hand-written bodies with `// NOLINTNEXTLINE(modernize-use-equals-default)` stay
only where defaulting changes semantics: cloning constructors (`Space(Space&)`,
which write forwarding pointers into their source), empty default constructors
that intentionally avoid zero-initialization under `T()` or `alloc<T>(n)`, and
constructors that are empty only in some build configurations.

### Comparisons

Use C++20 defaulted `bool operator==(const T&) const = default;` for
field-wise equality and `auto operator<=>(const T&) const = default;` (with
`<compare>`) for lexicographical field-order comparison, without declaring
`operator!=` or redundant relational operators. Write expressions (`a != b`),
not explicit calls (`operator!=(a, b)`).

Keep hand-written `operator==`/`operator<` for non-field-wise equality or
custom sort keys, modelling-expression operators (`IntVar < IntVar`), and
`FloatVal` interval comparisons. Keep `operator!=` only where C++20's reversed
candidates would cause ambiguity: `ConstView`, `VarImpView`, `DerivedView`,
and `TupleSet` (where `true != t` would otherwise be ambiguous between its
`int` constructor and `bool` conversion).

### Explicit object parameters (deducing `this`)

Keep a const/non-const overload pair unless merging with
`template <class Self> auto& f(this Self&& self)` eliminates a multi-statement
duplicated body (beyond `assert`) or a `const_cast` forwarding idiom without
changing accepted receivers or return types. Note four constraints:

- Member lookup through `self` happens in the receiver's class, which breaks
  private inheritance that re-exports a member via `using` (this is why
  `Matrix::operator()` keeps its overload pair).
- Storage reached through a pointer does not inherit `const` from `self`; use
  `std::forward_like<Self&>`.
- Explicit-object members cannot be `virtual` or `static`, and their address is
  a plain function pointer rather than a pointer to member.
- Because the merged member is a template, its definition must live in a header.

### Streams and `noexcept`

Use `'\n'` inside formatted records; flush explicitly only for complete
solutions, progress updates, protocol responses, or diagnostics. Explicit
`(void)` casts are accepted for reviewed unused return values such as ownership
handoffs. Never add `noexcept` to a potentially throwing operation just to
silence a diagnostic; check allocation-failure and interval-rounding semantics
first.

## Checking changes

Put LLVM 22 tools on `PATH` (or set `CLANG_FORMAT` and `CLANG_TIDY`; other
major versions are rejected):

```sh
uv run misc/check.py format
uv run misc/check.py format-check
uv run misc/check.py lint --build-dir build/local
uv run misc/check.py lint --build-dir build/local --changed-from origin/main
uv run misc/check.py all --build-dir build/local --jobs 4
```

CMake exposes the same steps as `format`, `check-format`, `check-lint`, and
`check-extended`.

`lint` requires a Ninja or Makefiles build configured with
`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`; it checks compiled sources, maintained
headers, and the owned C++ action ranges inside the generated FlatZinc parser
and lexer, and lists any sources outside the build so disabled modules are
visible. Lint undefines `NDEBUG` so assertions are always analyzed.

With `--changed-from`, lint checks only the sources that differ from the given
commit, and each changed header through one source that includes it; this needs
`clang-scan-deps` 22 (or `CLANG_SCAN_DEPS`). A change to `.clang-tidy` or the
checker lints everything. Per-PR CI lints this way; the release matrix lints
every source.

`all` / `check-extended` runs formatting, lint, changelog and generated-source
freshness checks, build, CTest integrity and enabled fault suites, package
installation and downstream consumer tests, and Doxygen (`1.18.0+`). It needs
LLVM 22, `uv`, Bison 3.8.2, Flex 2.6.4, Ninja, Doxygen 1.18.0+, and a build
with `BUILD_TESTING`, `GECODE_INSTALL`, `GECODE_ENABLE_ALLOCATOR`, search, int,
minimodel, and driver enabled. `--skip-lint` leaves linting the build to a
separate lint run. The full `check-standard` and `check-sweep`
suites remain separate targets.

## Clang-tidy check selection

`.clang-tidy` enables `bugprone`, `concurrency`, `misc`, `modernize`,
`performance`, `portability`, `readability`, and the analyzer groups `core`,
`cplusplus`, `deadcode`, `nullability`, `optin`, `security`, `unix`, and
`valist`, plus individual checks from `cert`, `cppcoreguidelines`, `google`,
and `hicpp`. Fix new diagnostics in code; use `NOLINT(check)` with a reason
only for false positives or deliberate exceptions.

Review fix-its before committing and rebuild the tests:
`modernize-use-using` can drop `const` from aliases such as `const_iterator`;
`modernize-use-integer-sign-comparison` can turn
`x != static_cast<size_t>(-1)` into an always-true comparison;
`readability-simplify-boolean-expr` rewrites tests that directly exercise
comparison operators; and `modernize-loop-convert` names every loop variable
`i`.

### Excluded checks

Excluded because Gecode deliberately relies on the pattern:

| Check(s) | Reason |
|---|---|
| `bugprone-derived-method-shadowing-base-method` | Static polymorphism |
| `bugprone-multi-level-implicit-pointer-conversion` | Allocator templates |
| `bugprone-signed-char-misuse` | `signed char` used as a small integer |
| `bugprone-throwing-static-initialization` | Static test registration |
| `concurrency-mt-unsafe` | `exit` and `getenv` run before threads start |
| `misc-confusable-identifiers` | Template parameter `I` next to `l` |
| `misc-multiple-inheritance`, `misc-no-recursion`, `misc-non-private-member-variables-in-classes` | Intended across kernel and propagators |
| `misc-new-delete-overloads` | Delete-only overloads are intended |
| `misc-use-anonymous-namespace` | File-local `static` is allowed |
| `modernize-avoid-c-arrays` | Fixed tables and space-allocated arrays |
| `modernize-use-std-numbers` | Spec-defined constants (e.g., TSPLIB pi) |
| `performance-enum-size` | Changing underlying sizes alters ABI and layouts |
| `performance-no-int-to-ptr` | Pointer tagging |
| `portability-template-virtual-member-function` | Reports uninstantiated virtuals that MSVC compiles |
| `readability-convert-member-functions-to-static`, `readability-make-member-function-const` | Views share an interface that mutates only in some views |
| `readability-implicit-bool-conversion` | `if (p)` is the local idiom |

Excluded because the reports are mostly noise or worsen readability:

| Check(s) | Reason |
|---|---|
| `bugprone-branch-clone` | Parallel cases read better |
| `bugprone-easily-swappable-parameters` | Flags nearly every constraint posting function |
| `bugprone-implicit-widening-of-multiplication-result` | Values are `int`-sized by design |
| `bugprone-inc-dec-in-conditions` | Flags sequenced `&&` conditions |
| `bugprone-macro-parentheses` | Macro arguments are names or types |
| `bugprone-narrowing-conversions` | Silencing casts would not verify bounds |
| `bugprone-switch-missing-default-case` | Option values and tests |
| `bugprone-unchecked-string-to-number-conversion` | Changing command-line parsing alters behavior |
| `misc-const-correctness` | `const` on shallow handles is misleading |
| `misc-header-include-cycle`, `misc-include-cleaner` | Umbrella headers and non-self-contained `.hpp` files |
| `misc-static-assert` | Only flags `GECODE_NEVER` (`assert(false)`) |
| `modernize-pass-by-value` | Most parameters are handles/views or cold setup strings |
| `modernize-return-braced-init-list`, `modernize-use-auto`, `modernize-use-designated-initializers`, `modernize-use-trailing-return-type` | Explicit types and forms are clearer at declarations |
| `modernize-use-default-member-init` | Keeps actor state together and avoids extra stores in clone constructors |
| `modernize-use-nodiscard` | Applies to nearly every accessor |
| `readability-avoid-nested-conditional-operator`, `readability-use-anyofallof` | Existing forms are clearer |
| `readability-braces-around-statements`, `readability-identifier-length`, `readability-isolate-declaration`, `readability-magic-numbers`, `readability-math-missing-parentheses`, `readability-named-parameter` | Contradict Gecode style |
| `readability-function-cognitive-complexity`, `readability-function-size` | Propagators are long by nature |
| `readability-redundant-declaration` | Documented repeats; fix-it breaks templates |

Excluded analyzer checks:

| Check | Reason |
|---|---|
| `clang-analyzer-cplusplus.NewDeleteLeaks` | Tests register self-owning objects with `(void)new` |
| `clang-analyzer-optin.core.EnumCastOutOfRange` | Flag combinations |
| `clang-analyzer-optin.cplusplus.UninitializedObject` | `Delta` and similar types leave fields unset deliberately |
| `clang-analyzer-optin.performance.Padding` | One small static table ordered by columns |
| `clang-analyzer-security.ArrayBound` | Cannot track loop invariants or trailing arrays |
| `clang-analyzer-unix.Malloc` | Cannot track reference counts |

`cppcoreguidelines-prefer-member-initializer` is left off because it moves
statements across side effects (such as `e >> n` before allocating `n`
elements) and into `#ifdef`-guarded initializer lists. The remaining checks in
`cppcoreguidelines`, `cert`, `google`, and `hicpp` duplicate enabled checks or
forbid raw memory and pointer arithmetic that the kernel relies on; groups such
as `abseil`, `boost`, `llvm`, and `objc` target other projects or platforms.
