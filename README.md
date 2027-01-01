# WorkoutEditor

[![CI](https://github.com/petrus82/WorkoutEditor/actions/workflows/ci.yml/badge.svg)](https://github.com/petrus82/WorkoutEditor/actions/workflows/ci.yml)
[![Coverage](https://github.com/petrus82/WorkoutEditor/actions/workflows/coverage.yml/badge.svg)](https://github.com/petrus82/WorkoutEditor/actions/workflows/coverage.yml)
[![Sanitizers](https://github.com/petrus82/WorkoutEditor/actions/workflows/sanitizers.yml/badge.svg)](https://github.com/petrus82/WorkoutEditor/actions/workflows/sanitizers.yml)

WorkoutEditor is a desktop application for creating and editing cycling
training sessions ("workouts"). It reads and writes the file formats used by
Garmin and Wahoo training tools — FIT, PLAN, ERG and MRC — and shows every
workout as an interactive power chart with power-zone bands.

## Get the app

Pre-built packages are attached to the
[GitHub releases](https://github.com/petrus82/WorkoutEditor/releases):

- **Windows** — `workouteditor-…-Windows.msi`: a self-contained installer
  (the app bundles everything it needs) with clean install, uninstall and
  upgrade.
- **Linux** — `workouteditor-…-Linux.tar.gz`: extract the archive and run
  `bin/workouteditor`. The tarball is not self-contained; the machine needs a
  Qt 6 runtime (for example `qt6-base` on Debian/Ubuntu and Arch).

## Features

### Building workouts

- Every workout is built around your **FTP** (functional threshold power) in
  watts — the reference value that all intensities are set against.
- Interval targets can be entered as **absolute watts**, as **%FTP**, or as
  **power zones (P1–P7)**. Durations can be entered in seconds or minutes.
- Workouts are built from **intervals**, each with its own low and high
  target. Intervals can be **nested** inside one another to any depth (for
  example, a set of repeats inside a warm-up), and **repeat blocks** run a
  configurable number of times.
- The statistics panel shows the workout's **total duration**, **Bike Stress
  Score** (its overall training load) and **Bike Intensity** (how hard it is
  relative to your FTP). Both scores show "—" until the workout can be
  evaluated.
- Unsaved changes are tracked: the save actions are enabled exactly when
  there is something to save.

### File formats

- Open and save `.fit`, `.plan`, `.erg` and `.mrc` files.
- The save dialog offers exactly the formats the workout's content can be
  written to: FIT and PLAN always; ERG only when all targets are plain watts;
  MRC only when all targets are plain %FTP. Workouts that mix both target
  kinds or use power zones are limited to FIT and PLAN.
- A typed file name is completed with the selected format's extension when it
  carries none; replacing an existing file is confirmed before it is
  overwritten.
- ERG and MRC files cannot store differing low and high targets: saving to one
  of them asks whether to switch the file format, keep the low values, keep
  the high values, or cancel.

### Interface

- Three-panel layout: the workout's structure on the left, an interactive
  power chart in the middle, and the workout and interval property panels on
  the right.
- Power-zone colors are clickable and remembered; the window's size and state
  are restored the next time the app starts.

Everything below is technical: building from source, running tests, and the
toolchain details behind the Windows build.

## Building from source

The codebase is written in C++23 with C++20 modules (`import std` included),
built with CMake and Ninja.

Requirements:

- CMake ≥ 4.4 and Ninja
- Clang ≥ 22 (tested with 23) or GCC 16 — on Windows, clang targeting
  MinGW-w64/UCRT from the MSYS2 UCRT64 environment (see "Windows toolchain"
  below)
- Qt 6 (Core, Gui, Widgets)
- Garmin FIT C++ SDK (headers; required by workoutlib)
- The workoutlib submodule (`external/WorkoutLib`, remote:
  `github.com/petrus82/workoutlib`) is built from source via
  `add_subdirectory` — no install step. A system-installed `workoutlib`
  package is only a fallback for checkouts without the submodule.

workoutlib's own test suite additionally needs gtest, libmd and Java with the
SDK's `FitCSVTool.jar`; those are not needed to build the editor.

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

The Sanitizers workflow (badge above) additionally runs the suite on every
push to `master` with ASan/UBSan/LSan enabled (`ENABLE_SANITIZERS`, Clang
only); any detected issue fails the run.

## Coverage

Clang builds only (and not in sanitizer builds): the `Tests` binary is instrumented with `-fprofile-instr-generate -fcoverage-mapping`.

```bash
ninja -C build coverage_target
```

This runs the test binary, merges the profiles and exports `build/lcov.info` (plus a production-only report) via `llvm-cov`. `ctest` does not depend on this target — run it explicitly to refresh the coverage data. For the VS Code Coverage Gutters extension: base dir `build`, report file `lcov.info`.

The Coverage workflow (badge above) runs the same target on every push to
`master` and reports the coverage percentages in the job summary.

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

## Development environment

The repository carries a `.vscode/` setup for Visual Studio Code: the CMake Tools extension, the clangd extension (reads `.clangd` and the `build/` compilation database), the LLDB DAP extension for debugging (`launch.json`) and Coverage Gutters for coverage analysis.

## Troubleshooting

### Error: Experimental `import std` support not enabled

CMake hides `import std` behind an experimental gate whose UUID changes between versions. Run `python extract_uuid.py` and update `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` in `cmake/stdlib-modules.cmake` for your CMake version.

### Toolchain paths

The clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `/usr/lib/libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing the compiler version may require patching those paths.
