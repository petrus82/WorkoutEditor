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

### File formats

- Open and save Garmin `.fit`, Wahoo `.plan`, `.erg` and `.mrc` workout files.
- ERG can only store watts, MRC files can only store percent FTP values.

## Building from source

The codebase is written in C++23 with C++20 modules (`import std` included),
built with CMake and Ninja.

Requirements:

- CMake ≥ 4.4 and Ninja
- Clang ≥ 22 (tested with 23) or GCC 16 — on Windows, clang targeting
  MinGW-w64/UCRT from the MSYS2 UCRT64 environment (see "Windows toolchain"
  below)
- Qt 6 (Core, Gui, Widgets)
- [Garmin FIT C++ SDK](https://github.com/garmin/fit-cpp-sdk)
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
`import std` needs a working `libstdc++.modules.json` module manifest (verified with GCC 16.2 + Clang 23 on the CI runner).

CI installs Qt's **`win64_mingw`** binaries (GCC-built, libstdc++ ABI), not
`win64_llvm_mingw`: the latter is built with **libc++**, so its std-crossing
exports (`QString::toStdString`, `QMetaType::registerConverterFunction`, ...)
are mangled with `std::__1` / an untagged `std::string` and cannot link
against a libstdc++ build. `win64_mingw` exports the libstdc++ manglings
(`B5cxx11`-tagged `toStdString`, plain `std::function`), which match this
toolchain exactly.

**Why not MSVC?** Both MSVC toolsets available on the CI runner crash with an
internal compiler error while compiling the module interface units that import
the Qt module.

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

This runs the test binary, merges the profiles and exports `build/lcov.info` (plus a production-only report) via `llvm-cov`. On llvm-cov < 23 — which lacks `--include-filename-regex`, added in LLVM 23 — the production-only artifacts are filtered from the full export via `cmake/lcov-production.awk` instead; both paths produce the same data. `ctest` does not depend on this target — run it explicitly to refresh the coverage data. For the VS Code Coverage Gutters extension: base dir `build`, report file `lcov.info`.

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

## Troubleshooting

### Error: Experimental `import std` support not enabled

CMake hides `import std` behind an experimental gate whose UUID changes between versions. Run `python extract_uuid.py` and update `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` in `cmake/stdlib-modules.cmake` for your CMake version.

### Toolchain paths

The clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `/usr/lib/libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing the compiler version may require patching those paths.
