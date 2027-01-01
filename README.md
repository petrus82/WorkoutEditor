# WorkoutEditor

[![CI](https://github.com/petrus82/WorkoutEditor/actions/workflows/ci.yml/badge.svg)](https://github.com/petrus82/WorkoutEditor/actions/workflows/ci.yml)

A Qt 6 desktop application for creating and editing cycling training sessions ("workouts"). It reads and writes Garmin FIT, Wahoo PLAN, ERG and MRC files through the [workoutlib](external/WorkoutLib) library and visualizes a workout as an interactive power chart with power-zone bands.

The codebase is written in C++23 with C++20 modules (`import std` included), built with CMake and Ninja.

## Features

### Workout editing

- Workout-wide **power or heart-rate basis** with a capacity value: FTP in watts, or maximum heart rate in bpm.
- Intensity units: absolute watts, %FTP and power zones (P1–P7) in power mode; bpm, %max HR and heart-rate zones (H1–H5) in heart-rate mode. Duration is entered in seconds or minutes (display-only conversion; the model stores seconds).
- **Top-level intervals** with independent low and high intensity targets, **nested sub-intervals** at any depth, and **repeats** with begin/end anchors and a repeat count.
- Workout statistics: duration, Bike Stress Score and Bike Intensity (the latter two stay placeholders while the library cannot compute them).
- Every data mutation marks the workout dirty; the save actions are enabled exactly when unsaved changes exist on top of workout input.

### File handling

- Open and save `.fit`, `.plan`, `.erg` and `.mrc` files.
- The save dialog offers exactly the formats the current workout content can be written to: FIT and PLAN always; ERG only for power-only workouts without %FTP entries; MRC only for power-only workouts without absolute watts. Heart-rate, power-zone and mixed-power workouts are limited to FIT and PLAN.
- Save targets are completed with the selected format's file extension when the typed name carries none; replacing an existing file is confirmed before it is overwritten.
- ERG and MRC cannot store differing low and high intensity targets: a save to one of those formats asks whether to change the file format, save with the low values, save with the high values, or cancel.

### Interface and persistence

- Three-panel layout: workout tree (left), interactive power chart (center), workout and interval property panels (right).
- Power-zone colors are clickable and persisted; window geometry and state are restored on the next start. Both persist through `QSettings` (INI format, user scope).

## Requirements

- CMake ≥ 4.4 and Ninja
- Clang ≥ 22 (tested with 23) or GCC 16 — on Windows, clang targeting
  MinGW-w64/UCRT from the MSYS2 UCRT64 environment (see "Windows toolchain"
  under Building)
- Qt 6 (Core, Gui, Widgets)
- Garmin FIT C++ SDK (headers; required by workoutlib)
- The workoutlib submodule (`external/WorkoutLib`, remote: `github.com/petrus82/workoutlib`) is built from source via `add_subdirectory` — no install step. A system-installed `workoutlib` package is only a fallback for checkouts without the submodule.

workoutlib's own test suite additionally needs gtest, libmd and Java with the SDK's `FitCSVTool.jar`; those are not needed to build the editor.

## Building

```bash
git submodule update --init          # fresh clone without the submodule
cmake --preset "Clang Debug Build"   # Linux; or "GCC Debug Build"
ninja -C build
```

On Windows use `cmake --preset "Clang MinGW Debug Build"` (see below). The
executable is `build/workouteditor` (Windows: `build/workouteditor.exe`).

Presets:

| Preset | Build dir | Notes |
| --- | --- | --- |
| `Clang Debug Build` | `build/` | Linux; clang++, `-stdlib=libstdc++` |
| `GCC Debug Build` | `build/` | Linux; g++ 16 |
| `Clang Release Build` | `build-release/` | Linux; Release — the build type CI ships |
| `Clang MinGW Debug Build` | `build/` | Windows; MSYS2 UCRT64 clang++ (see below) |
| `Clang MinGW Release Build` | `build-release/` | Windows; Release — the build type CI ships |
| `Clang Debug Sanitizers` | `build-asan/` | ASan/UBSan/LSan for the test binary; coverage disabled |
| `MSVC Debug Build` | `build/` | reference only — MSVC hits the modules ICE below |

LTO is only enabled for Release builds.

### Windows toolchain: LLVM-MinGW clang

Windows builds use **clang targeting MinGW-w64/UCRT** from the MSYS2
**UCRT64** environment (clang++ plus GCC's libstdc++ plus ninja), wired up by
the toolchain file `cmake/clang-mingw-toolchain.cmake` and the `Clang MinGW
Debug Build` / `Clang MinGW Release Build` presets.
`import std` works because MSYS2's GCC libstdc++ ships a working
`libstdc++.modules.json` module manifest (verified with GCC 16.2 + Clang 23 on
the CI runner).

CI installs Qt's **`win64_mingw`** binaries (GCC-built, libstdc++ ABI), not
`win64_llvm_mingw`: the latter is built with **libc++**, so its std-crossing
exports (`QString::toStdString`, `QMetaType::registerConverterFunction`, ...)
are mangled with `std::__1` / an untagged `std::string` and cannot link
against a libstdc++ build. `win64_mingw` exports the libstdc++ manglings
(`B5cxx11`-tagged `toStdString`, plain `std::function`), which match this
toolchain exactly.

**Why not MSVC?** Both MSVC toolsets available on the CI runner crash with an
internal compiler error while compiling the module interface units that import
the Qt module:

```
fatal error C1001: internal compiler error: ... in function-signature.cpp, line 213
```

The crash is triggered when MSVC instantiates `QFlags` templates inside a
translation unit that imports the Qt module interface — observed at
`src/color.cppm` (`const QColor defaultZone1{ Qt::gray };` and similar
globals) and `src/settings.cpp`. It reproduces on toolset 14.44 (v143, the
ABI-natural choice for Qt's MSVC binaries) and on the runner's default 14.52
(Visual Studio 2026), compiled with `-std:c++latest` (14.44 predates
`/std:c++23`); disabling LTO did not help. No workaround was found, so the
project builds with clang on Windows — in CI and locally.

## Tests

A single `Tests` binary with a custom macro-free test registry (no gtest). Run it offscreen for headless UI tests:

```bash
./build/Tests -platform offscreen                    # all tests
./build/Tests -platform offscreen -- intensityUnitConversion   # substring filter
ctest -R Tests                                       # via ctest
```

The suites cover the test registry and fixtures themselves, the workout library bindings, the UI flow (open/save/new, dirty tracking, save filters), low/high target editing and the save guard, repeats, axis rendering, workout-type changes and settings.

## Coverage

Clang builds only (and not in sanitizer builds): the `Tests` binary is instrumented with `-fprofile-instr-generate -fcoverage-mapping`.

```bash
ninja -C build coverage_target
```

This runs the test binary, merges the profiles and exports `build/lcov.info` (plus a production-only report) via `llvm-cov`. `ctest` does not depend on this target — run it explicitly to refresh the coverage data. For the VS Code Coverage Gutters extension: base dir `build`, report file `lcov.info`.

## Project structure

```
src/                      app module interface units (*.cppm) and implementation units (*.cpp)
  main.cpp                the app's only non-module translation unit
  mainwindow*.cpp         concern-based implementation units (file, editing, units, repeat, selection, zone colors)
  workoutmodel            tree model and view data
  workoutview             the power chart view
  color, settings         zone colors and persisted settings wrappers
  qobjectptr, qtadapter   Qt ownership and module adapter helpers
  signal, workoutcommon   shared enums and utilities
src/tests/                test module units, fixtures and the test entry point (tests_main.cpp)
external/WorkoutLib/      workoutlib submodule
cmake/                    toolchains, std-module gate and coverage helpers
```

Module conventions:

- `.cppm` interface units hold declarations and data; `.cpp` implementation units (first line `module X;`) hold the function definitions, each with a Doxygen comment.
- An implementation unit cannot `import` its own module; it re-imports everything its bodies use (imports are not transitive). Templates, concepts, constexpr data and enums stay in the `.cppm`.
- CMake wiring: app implementation units go in `SOURCE_FILES`, test implementation units in `TEST_SOURCE_FILES` (which also pulls in `SOURCE_FILES`, because `Tests` compiles the app module interfaces).
- Tests reach into private members via `friend class` declarations — `WorkoutViewTests` (in `workoutview`) and `MainWindowUITests` (in `mainwindow`). Test classes keep these exact names.

## Code style and static analysis

- `.clang-format` is the authoritative formatting configuration; format modified C++ files before committing: `clang-format -i <files>`.
- `.clang-tidy` defines the check set (`clang-analyzer-*`, `cppcoreguidelines-*`, `performance-*`, `readability-*`); clangd reads the same file, so the checks stay a single source of truth. Run `clang-tidy -p build <file>` (one invocation per file) against the build compilation database — `clangd --check` can crash on module units.
- Conventions the checks enforce: no magic numbers (named constants; tests reuse `PowerValues`, `HeartRateValues` and `StatisticsValues` from the fixtures), `std::expected` for fallible operations, and span indexing via `Workouts::spanAt` (C++26's `std::span::at()` is unavailable).

## Development environment

The repository carries a `.vscode/` setup for Visual Studio Code: the CMake Tools extension, the clangd extension (reads `.clangd` and the `build/` compilation database), the LLDB DAP extension for debugging (`launch.json`) and Coverage Gutters for coverage analysis.

## Troubleshooting

### Error: Experimental `import std` support not enabled

CMake hides `import std` behind an experimental gate whose UUID changes between versions. Run `python extract_uuid.py` and update `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` in `cmake/stdlib-modules.cmake` for your CMake version.

### Toolchain paths

The clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `/usr/lib/libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing the compiler version may require patching those paths.