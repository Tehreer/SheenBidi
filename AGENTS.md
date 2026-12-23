# SheenBidi — Agent Guide

SheenBidi is a lightweight, fast, thread-safe C implementation of the
[Unicode Bidirectional Algorithm](https://unicode.org/reports/tr9/), with an object-based,
reference-counted API. Licensed under Apache 2.0. The version is in
`Headers/SheenBidi/SBVersion.h`; user documentation is in [README.md](README.md).

Typical API data flow: `SBCodepointSequence → SBAlgorithm → SBParagraph → SBLine → SBRun`

## Read Before You Work

| Before you... | Read |
|---------------|------|
| Write or change C code | [Documentation/CodeStyle.md](Documentation/CodeStyle.md) |
| Change tests, file lists, build files or CI | [Documentation/BuildAndTest.md](Documentation/BuildAndTest.md) |

## Repository Layout

| Path | Role |
|------|------|
| `Headers/SheenBidi/` | Public, installable API headers |
| `Source/API/` | Public API implementations and internal API headers |
| `Source/Core/` | Memory, objects, lists, atomics, TLS |
| `Source/UBA/` | Bidirectional algorithm engine |
| `Source/Data/` | **Generated** Unicode lookup tables |
| `Source/Text/` | Experimental text API internals |
| `Source/Script/` | Script resolution |
| `Source/SheenBidi.c` | Unity-build aggregator |
| `Tests/` | C++14 test harness |
| `Tools/` | Unicode data parser and lookup table generator |

## Hard Rules

- Library code is **strict C89**: `/* */` comments only, no C99+ features.
- Use only the C standard headers listed in [Documentation/CodeStyle.md](Documentation/CodeStyle.md). No third-party
  runtime dependencies or test frameworks.
- Never hand-edit the files in `Source/Data/`; regenerate them with `Tools/Generator`.
- Never expose internal struct layouts in public headers.
- Document new public API in `Headers/SheenBidi/` with Doxygen.
- State invariants with `SBAssert`, preceded by a `/* ... MUST ... */` comment.
- When files are added, removed or renamed, update CMake, Meson **and** Make together.
- Keep changes minimal and focused on the task.

## Build and Test

Run tests with unity mode **off** after any substantive library change:

```bash
cmake -S. -Bbuild -DCMAKE_BUILD_TYPE=Debug \
  -DSB_CONFIG_UNITY=OFF \
  -DSB_CONFIG_EXPERIMENTAL_TEXT_API=ON \
  -DCMAKE_C_STANDARD=90 -DCMAKE_C_EXTENSIONS=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

## Commits and Branches

- `master` is the stable branch; `develop` is the integration branch. Base new work on `develop`
  unless told otherwise.
- Write an imperative subject. Add a scope tag (`[lib]`, `[test]`, `[cmake]`, `[ci]`, …) only when
  the commit touches that one area. A commit spanning several, such as library and tests, gets no
  tag.
