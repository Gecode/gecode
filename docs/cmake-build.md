# CMake build and package reference

This document covers building, testing, and installing Gecode with CMake, and
consuming the installed package from downstream projects. For modelling and
search, see *Modeling and Programming with Gecode* (MPG) and the API reference
linked from the [README](../README.md).

## Requirements

- CMake 3.21 or newer
- A C++23 compiler with explicit object parameters (deducing `this`): GCC 14,
  Clang 18, AppleClang 17, or MSVC 19.32 (Visual Studio 2022 17.2) or newer.
  Stay within the C++23 library subset supported across these toolchains.
- Optional, depending on enabled features:
  - MPFR for float variables with MPFR support
  - Qt 6 Core for Qt-backed FlatZinc plugins, plus Gui, Widgets, and
    PrintSupport for Gist
  - `uv` and Python 3.11 or newer for building documentation, running
    `misc/check.py`, or regenerating variable headers (ordinary builds use the
    checked-in headers and need neither)
  - Bash, GNU Bison 3.8.2, and Flex 2.6.4 to regenerate the FlatZinc parser
    and lexer
  - Doxygen 1.18.0 or newer (and optionally Graphviz `dot`) for the `doc` target

## Building and installing

Single-config generators (Ninja, Unix Makefiles):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --build build --target check
cmake --install build --prefix /path/to/install
```

Multi-config generators (Visual Studio, Xcode) select the configuration at
build and install time with `--config` instead of `CMAKE_BUILD_TYPE`:

```bash
cmake -S . -B build
cmake --build build --config Release
cmake --build build --config Release --target check
cmake --install build --config Release --prefix /path/to/install
```

### Visual Studio with vcpkg

The repository includes a vcpkg manifest (`vcpkg.json`) and CMake presets
(`CMakePresets.json`) for x64 Visual Studio 2022 builds with MPFR. With
`VCPKG_ROOT` pointing to a vcpkg checkout:

```powershell
cmake --preset vs2022-vcpkg
cmake --build --preset vs2022-vcpkg-release
cmake --build --preset vs2022-vcpkg-check
```

Without presets, pass the vcpkg toolchain directly:

```powershell
cmake -S . -B build/vs2022-vcpkg -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DGECODE_ENABLE_MPFR=ON -DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF
cmake --build build/vs2022-vcpkg --config Release
cmake --install build/vs2022-vcpkg --config Release --prefix C:/path/to/install
```

## Configuration options

`BUILD_SHARED_LIBS` selects the default library kind (`ON` sets
`GECODE_BUILD_SHARED=ON`, `OFF` sets `GECODE_BUILD_STATIC=ON`); setting either
`GECODE_BUILD_*` variable directly overrides it.

Three defaults depend on whether Gecode is built standalone or added as a
subproject via `add_subdirectory` or `FetchContent`:

| Option | Top-level | Subproject | Notes |
|---|---|---|---|
| `GECODE_ENABLE_EXAMPLES` | `ON` | `OFF` | Build example models |
| `BUILD_TESTING` | `ON` | `OFF` | Build `gecode-test`; when `OFF`, `check` still exists and reports skipped |
| `GECODE_INSTALL` | `ON` | `OFF` | Enable install and package export rules |

Other configuration options:

| Option | Default | Notes |
|---|---|---|
| `GECODE_BUILD_SHARED` | `ON` | Build shared libraries |
| `GECODE_BUILD_STATIC` | `OFF` | Build static libraries |
| `GECODE_ENABLE_SEARCH` | `ON` | Search engines |
| `GECODE_ENABLE_INT_VARS` | `ON` | Integer and Boolean variables |
| `GECODE_ENABLE_SET_VARS` | `ON` | Finite integer set variables |
| `GECODE_ENABLE_FLOAT_VARS` | `ON` | Floating-point variables |
| `GECODE_ENABLE_MINIMODEL` | `ON` | Direct modelling support |
| `GECODE_ENABLE_INSTANCE` | `ON` | Instance file reader (enabled with driver) |
| `GECODE_ENABLE_DRIVER` | `ON` | Command-line script driver |
| `GECODE_ENABLE_MODEL` | `ON` | Model component (CMake-only); requires search and int |
| `GECODE_ENABLE_FLATZINC` | `ON` | FlatZinc interpreter and MiniZinc library; requires Model |
| `GECODE_ENABLE_MPFR` | `ON` | MPFR backend for float constraints (`find_package(MPFR)`) |
| `GECODE_ENABLE_QT` | `AUTO` | Qt 6 support (`AUTO`, `ON`, or `OFF`) |
| `GECODE_ENABLE_GIST` | `AUTO` (`OFF` on macOS) | Gist graphical search tool (`AUTO`, `ON`, or `OFF`) |
| `GECODE_ENABLE_THREAD` | `ON` | Multithreaded search |
| `GECODE_ENABLE_OSX_UNFAIR_MUTEX` | `ON` | Use `os_unfair_lock` on macOS |
| `GECODE_ENABLE_CPPROFILER` | `ON` | CPProfiler support |
| `GECODE_ENABLE_CBS` | `OFF` | Counting-based search |
| `GECODE_ENABLE_EXPERIMENTAL` | `OFF` | Preview APIs (`AStar`, `CABS`); may change or be removed |
| `GECODE_ENABLE_ALLOCATOR` | `ON` | Gecode's heap allocator |
| `GECODE_ENABLE_MIMALLOC` | `OFF` | Private embedded mimalloc backend |
| `GECODE_ENABLE_AUDIT` | `OFF` | Internal consistency audits |
| `GECODE_ENABLE_FAULT_INJECTION` | `OFF` | Test-only failpoints (`check-fault`) |
| `GECODE_SANITIZER` | empty | `address`, `undefined`, `address-undefined`, or `thread` |
| `GECODE_ENABLE_GCC_VISIBILITY` | `ON` | Symbol visibility attributes |
| `GECODE_FREELIST32_SIZE_MAX` | empty | Override 32-bit freelist cap |
| `GECODE_FREELIST64_SIZE_MAX` | empty | Override 64-bit freelist cap |
| `GECODE_REGENERATE_VARIMP` | `OFF` | Regenerate `var-type.hpp` and `var-imp.hpp` during build |
| `GECODE_WITH_VIS` | empty | Comma-separated `.vis` files (relative to source dir); implies `GECODE_REGENERATE_VARIMP=ON` |
| `GECODE_LIB_PREFIX` / `_SUFFIX` | empty | Prefix or suffix for generated library basenames |
| `GECODE_DOC_DOT` / `_SEARCH` / `_TAGFILE` | `ON` / `OFF` / `ON` | Doxygen `doc` switches: Graphviz graphs, search engine, and `doc/gecode-doc.tag` |

Higher-level modules automatically enable the lower-level modules they need
(minimodel enables int and search; examples and FlatZinc enable the core
modelling modules). Configuration prints a summary of enabled and disabled
features after dependency discovery.

Notes on specific options:

- **Qt and Gist**: `ON` fails configuration if Qt 6 is missing; `AUTO` enables
  support when found. Enabling Qt-backed FlatZinc plugins adds a public Qt 6
  Core dependency to `Gecode::gecodeflatzinc`. On macOS, Gist defaults to `OFF`
  because older Qt packages can reference removed system frameworks; enable it
  explicitly with a current Qt 6 build.
- **mimalloc (`GECODE_ENABLE_MIMALLOC=ON`)**: downloads and embeds mimalloc
  3.5.3 for Gecode heap and space storage in both shared and static libraries
  without affecting application `malloc` or `new`. Embedded symbols carry a
  `gecode_` prefix and stay hidden in shared libraries. Requires
  `GECODE_ENABLE_ALLOCATOR=ON`, is incompatible with `GECODE_SANITIZER` and
  `GECODE_PEAKHEAP`, and requires rebuilding downstream consumers when toggled.
- **Model (`GECODE_ENABLE_MODEL`)**: Model uses set and float support when
  those components are enabled. FlatZinc requires Model, so a lean build
  without Model disables both explicitly:
  `-DGECODE_ENABLE_MODEL=OFF -DGECODE_ENABLE_FLATZINC=OFF`.
- **Examples**: the examples are Model programs, so a build with
  `GECODE_ENABLE_MODEL=OFF` builds no examples. The `examples` target builds
  every example the configuration supports; each example also has its own
  target, such as `queens`. Installing Gecode with Model copies the example
  sources and a standalone `CMakeLists.txt` to `share/doc/gecode/examples`.
  Its `model/` subdirectory holds the Model quickstarts, a separate standalone
  project.
- **Deprecated aliases**: `ENABLE_THREADS`, `ENABLE_GIST`, `BUILD_EXAMPLES`,
  and `ENABLE_CPPROFILER` still work with a warning; use the `GECODE_*` names
  above.

## Regenerating checked-in sources

Ordinary builds use the checked-in variable headers (`gecode/kernel/var-type.hpp`,
`gecode/kernel/var-imp.hpp`) and FlatZinc parser sources. After changing a
generator input, regenerate and verify freshness:

```bash
cmake --build build --target regenerate
bash .github/ci/generated-source-freshness.sh --check
```

Pass `--update` to the freshness script to regenerate without a configured
CMake build directory.

## Testing and sanitizers

When `BUILD_TESTING=ON`, CMake provides three tag-based test targets backed by
`gecode-test`:

```bash
cmake --build build --target check          # fast integrity suite
cmake --build build --target check-standard # full standard suite
cmake --build build --target check-sweep    # heavy sweep suite
```

Run `gecode-test -help` for runner options and `gecode-test -list-with-tags` to
inspect tag assignments. The FlatZinc blackbox tests run only when the
`GECODE_TEST_BLACKBOX_EXEC`, `_DLL`, and `_LOG` variables set by `check` are
present.

### Fault injection

`GECODE_ENABLE_FAULT_INJECTION=ON` enables deterministic allocation and copy
failpoints for the `Fault::*` suite. Because the failpoints are process-global,
their tests run in a separate single-threaded executable (`-threads 1`) and are
serialized by CTest; the failpoint mechanism is test-only and not a public API:

```bash
cmake -S . -B build/fault -DGECODE_ENABLE_FAULT_INJECTION=ON
cmake --build build/fault --target check-fault
```

When fault injection is enabled, `check` also runs `check-fault`.

### Sanitizers

`GECODE_SANITIZER` currently requires a compiler accepting GCC/Clang sanitizer
flags. Configure a dedicated build directory:

```bash
cmake -S . -B build/asan-ubsan -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DGECODE_SANITIZER=address-undefined
cmake --build build/asan-ubsan --target check
```

On macOS, `std::thread` stacks are 512 KiB (versus 8 MiB on the main thread).
In an unoptimized Debug AddressSanitizer build, forced inlining pushes some
propagator frames near 400 KiB and can overflow a worker thread stack. Use an
optimized sanitizer build as above, or run the `check` selection on the main
thread:

```bash
build/asan-ubsan/bin/gecode-test -iter 2 -threads 1 -fixprob 1 -tag check
```

## Using Gecode from other CMake projects

Point CMake at an installation with `-DCMAKE_PREFIX_PATH=/path/to/install` or
`-DGecode_ROOT=/path/to/install`, then link the aggregate target
`Gecode::gecode`:

```cmake
find_package(Gecode CONFIG REQUIRED)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Gecode::gecode)
```

For explicit module linkage, request components from `support`, `kernel`,
`search`, `int`, `set`, `float`, `minimodel`, `model`, `instance`, `driver`,
`flatzinc`, `gist`, and `test` (legacy `gecode*` component names such as
`gecodedriver` are also accepted). `model` exists when Gecode was built with
`GECODE_ENABLE_MODEL=ON`, the default:

```cmake
find_package(Gecode CONFIG REQUIRED COMPONENTS driver)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Gecode::gecodedriver)
```

The installed package resolves dependencies from the requested component
closure. `COMPONENTS model` always imports model, search, int, kernel, and
support. It also imports set and float when those were enabled for the
installed build, and MPFR when the installed float component uses it. Model
does not import MiniModel. Link it as `Gecode::gecodemodel` (`gecodemodel`
inside the build tree). The variant targets `gecodemodel_shared` and
`gecodemodel_static` are only for building that library artifact explicitly.

Check the installed version via `Gecode_VERSION` from `find_package(Gecode)`
rather than parsing `gecode/support/config.hpp`. Packagers wanting no Qt
dependency in the exported package should configure with
`-DGECODE_ENABLE_QT=OFF -DGECODE_ENABLE_GIST=OFF`.

### Test component for custom propagators

An installation built with `BUILD_TESTING=ON` exports the `test` component so
downstream projects can test custom propagators with Gecode's test harness:

```cmake
find_package(Gecode CONFIG REQUIRED COMPONENTS test)
add_executable(custom-propagator-test custom-propagator-test.cpp)
target_link_libraries(custom-propagator-test PRIVATE Gecode::gecodetestint)
```

Exported test targets and headers follow the enabled variable modules:
`Gecode::gecodetest` and `Gecode::gecodetestint` (`test/test.*`, `test/int.*`),
plus `Gecode::gecodetestset` (`test/set.*`) and `Gecode::gecodetestfloat`
(`test/float.*`) when built. When both shared and static variants are installed,
select one explicitly with `_shared` or `_static` suffixes across the whole test
executable so test registration and execution share one registry. See
[`test/int.hh`](../test/int.hh) and [`test/test.hh`](../test/test.hh) for the
test API and `Test::run_registered_tests`.

## Troubleshooting

- **`Gecode::gecode` not found**: check that `CMAKE_PREFIX_PATH` or
  `Gecode_ROOT` points to an installation built with CMake.
- **`find_package(Gecode COMPONENTS ...)` fails**: confirm the requested module
  was enabled when Gecode was built (and `BUILD_TESTING=ON` for `test`).
- **MPFR not found**: pass `CMAKE_PREFIX_PATH` or `MPFR_ROOT` so
  `find_package(MPFR)` finds MPFR and GMP. Exported packages built with MPFR try
  config-mode MPFR discovery first, then the installed `FindMPFR.cmake`; vcpkg
  consumers can rely on their active vcpkg toolchain or
  `VCPKG_ROOT`/`VCPKG_TARGET_TRIPLET`.
