# Testing and Build

Read this before adding or changing tests, source file lists, build definitions or CI.

## Test Code Style (C++14)

Tests use C++14 (`CMAKE_CXX_STANDARD 14`, Meson `cpp_std=c++14`, Makefile `-std=c++14`).

- Custom harness; no Google Test, Catch2 or similar
- One suite per component: `FooTests.h` + `FooTests.cpp`, class `FooTests` with a public `run()`
  and private `testXxx()` methods
- Namespace `SheenBidi`; header guard `_SHEENBIDI__FOO_TESTS_H`
- Assertions via `<cassert>`; progress output via `std::cout`
- Member prefix `m_` for injected dependencies (such as `m_bidiTest`)
- Include public API as `<SheenBidi/...>`; internal C headers go inside `extern "C" { ... }`
- C++14 features in use: `auto`, `constexpr`, `nullptr`, `u"..."` / `U"..."` literals,
  `std::thread`, `std::atomic`

```cpp
namespace SheenBidi {

class AlgorithmTests {
public:
    void run();
private:
    void testBidiAlgorithm();
    Parser::BidiTest &m_bidiTest;
};

}
```

## Building and Running

Tests require the Unicode data in `Tools/Unicode/`, passed as `argv[1]`.

### CMake (preferred for development)

```bash
cmake -S. -Bbuild -DCMAKE_BUILD_TYPE=Debug \
  -DSB_CONFIG_UNITY=OFF \
  -DSB_CONFIG_EXPERIMENTAL_TEXT_API=ON \
  -DCMAKE_C_STANDARD=90 -DCMAKE_C_EXTENSIONS=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

Run a single suite:

```bash
./build/AlgorithmTests Tools/Unicode
```

Add `-DENABLE_ASAN=ON -DENABLE_UBSAN=ON` for sanitizers (GCC and Clang).

### Makefile (monolithic test binary)

```bash
make debug && make tests && make check
```

`make check` runs `./Debug/Tests Tools/Unicode`. The Makefile always builds with the experimental
text API.

### Meson

```bash
meson setup builddir -Dunity_mode=disabled -Dtext_api=enabled
meson compile -C builddir
meson test -C builddir --print-errorlogs
```

### How Suites Are Built

CMake and Meson build **one executable per suite** (`AlgorithmTests`, `OnceTests`, …), each with a
`STANDALONE_TESTING` define that enables the `int main(...)` block at the bottom of the suite's
`.cpp` file.

The Makefile links every suite plus `Tests/main.cpp` into one `Debug/Tests` binary without that
define, so `main.cpp` runs all suites.

## Experimental Text API

The text object updates its paragraph, bidi, script and level analysis **incrementally** as it is
edited. The invariant: after any sequence of edits, the analysis is identical to that of a text
created with `SBTextCreate` over the same final code units.

- Test changes to editing or analysis against that invariant, comparing the edited text with a
  freshly created one. Include edits that merge or split paragraphs, delete all the text, or leave
  malformed multi-byte sequences, and run under ASan and UBSan.
- Visual runs apply rule L1, so a run's level can legitimately differ from
  `SBTextGetResolvedLevels`. Do not assert that they are equal.

## Build Flags

| Flag | Effect |
|------|--------|
| `SB_CONFIG_UNITY=ON` (default) | Single translation unit via `Source/SheenBidi.c`. CMake and Meson **build no test targets** in this mode |
| `SB_CONFIG_UNITY=OFF` | Per-file compilation; required for running tests |
| `SB_CONFIG_EXPERIMENTAL_TEXT_API` | Enables the text editing API and 3 more test suites |
| `SB_CONFIG_DLL_EXPORT` / `SB_CONFIG_DLL_IMPORT` | Windows shared library export/import |

## Compile-Time Configuration

Defined in `Headers/SheenBidi/SBConfig.h`:

| Macro | Purpose |
|-------|---------|
| `SB_CONFIG_UNITY` | Unity build (single `.c` aggregator) |
| `SB_CONFIG_EXPERIMENTAL_TEXT_API` | Text editing and analysis API |
| `SB_CONFIG_DLL_EXPORT` / `SB_CONFIG_DLL_IMPORT` | Windows DLL linkage |
| `SB_CONFIG_LOG` | Logging |
| `SB_CONFIG_DISABLE_SCRATCH_MEMORY` | Disable scratch memory in the default allocator |
| `SB_CONFIG_SCRATCH_BUFFER_SIZE` | Scratch buffer size (default 8192) |
| `SB_CONFIG_SCRATCH_POOL_SIZE` | Number of scratch buffers (default 3) |
| `SB_CONFIG_ALLOW_NON_ATOMIC_FALLBACK` | Allow a non-atomic fallback for threading primitives |

## Keeping Build Systems in Sync

Meson (`meson.build`) and Make (`Makefile`, `Tests/Makefile`, `Tools/Parser/Makefile`) list
library, test and parser sources explicitly. CMake (`CMakeLists.txt`) finds library, parser and
test utility sources with `file(GLOB ...)`, but lists public headers and test suites explicitly.

When you add, remove or rename a file:

- Under `Source/`, `Tests/` or `Tools/Parser/`, update the Meson and Make lists, and re-run CMake
  configure so its globs see the change.
- For a library `.c` file, also update the includes in `Source/SheenBidi.c`, or unity builds miss
  it.
- For a public header, also update the CMake header list.
- For a test suite, also update the CMake `TEST_TARGETS` and `set(<TestName> ...)` entries and
  the Meson `test_targets` dictionary.

## Continuous Integration

GitHub Actions (`.github/workflows/{linux,macos,windows}.yml`) run on pushes to `master` and
`develop` and on pull requests. Changes to top-level `*.md` files alone do not trigger them.

- **Linux and macOS:** CMake and Meson with GCC and Clang, each in Release (unity, allowed to fail)
  and Debug (non-unity, ASan and UBSan). Tests run in Debug.
- **Linux only:** a job builds with plain `make` and runs `Debug/Tests` under Valgrind
  (`--leak-check=full`, `--track-origins=yes`); that step is allowed to fail and uploads its log.
  GCC's CMake Debug build also collects coverage (`lcov`) for Coveralls.
- **Windows:** CMake and Meson with MSVC, `x64` and `Win32`. Meson Debug builds use
  `-Db_sanitize=address`. The CMake job passes `ENABLE_ASAN=ON` and `ENABLE_UBSAN=ON`, but
  `CMakeLists.txt` applies neither under MSVC.

All CI jobs build with the experimental text API **on** (the Makefile always does), so changes must
keep it compiling and passing even though it is off by default for library users.

## Tools

- `Tools/Parser/`: C++ library that parses the Unicode conformance data in `Tools/Unicode/`. Tests
  link it to load BidiTest, BidiCharacterTest and related data.
- `Tools/Generator/`: regenerates `Source/Data/*Lookup.c` from Unicode data. Run it when updating
  the Unicode version, not during routine feature work.
