# AGENTS.md

Qt6 workout editor in C++23 modules. CMake ≥ 4.0 + Ninja, clang or gcc. One executable (`workouteditor`) plus two test binaries: `Tests` (gtest) and `UiTests` (custom macro-free registry, no gtest).

## Build & test

- Configure: `cmake --preset "Clang Debug Build"` (or `"GCC Debug Build"`) — writes to `build/`.
- Build: `ninja -C build`
- Run tests: `./build/Tests` and `./build/UiTests -platform offscreen` (UiTests needs offscreen for headless runs). ctest targets: `LibraryTests` (Tests) and `UiTests` — `ctest -R LibraryTests` / `ctest -R UiTests` in `build/`.
- Single test: gtest uses `./build/Tests --gtest_filter=WorkoutViewTests.CalculateBlockEnds`; UiTests uses positional substring filters, e.g. `./build/UiTests -platform offscreen intensityUnitConversion`.

## Modules & code layout

- App C++ lives in C++ module units (`src/*.cppm`); `src/main.cpp` is the app's only non-module TU. Entry point: `MainWindowUI` in `src/mainwindow.cppm`. The test binaries have their own non-module entry points (`src/tests/main_tests.cpp`, `src/tests/ui_tests_main.cpp`) and module units under `src/tests/`.
- Modules: `mainwindow`, `workoutmodel`, `workoutview`, `workoutcommon`, `qobjectptr`, `Qt` (`src/qtadapter.cppm`), `signal`; test modules `testregistry` and `ui_tests`.
- Tests reach into private members via `friend class` declarations in the module under test — `WorkoutViewTests` (in `workoutview`) and `MainWindowUITests` (in `mainwindow`). Test classes must keep these exact names.

## Static analysis

- The clang-tidy check set lives in `.clang-tidy` (`clang-analyzer-*`, `cppcoreguidelines-*`, `performance-*`, `readability-*`, minus `readability-redundant-access-specifiers`; variable names must be at least 2 characters). clangd reads `.clang-tidy` too, so the checks stay a single source of truth; `.clangd` keeps only the compile-flag and editor settings that clang-tidy cannot use.
- Run checks from the CLI against the build compilation database: `clang-tidy -p build <files>` (one invocation per file). `clangd --check` can crash on hover for module units (a CommentLexer bug), so clang-tidy is the reliable way to get diagnostics.
- Conventions the checks enforce — follow them so the tree stays warning-free:
  - No magic numbers: give every meaningful literal a named constant. In tests reuse `PowerValues`, `HeartRateValues` and `StatisticsValues` from `src/tests/ui_test_fixtures.cppm`; for test-local values add a constant to the anonymous-namespace constant block at the top of the file.
  - `std::span::at()` only exists in C++26 — index spans with `Workouts::spanAt` (exported by WorkoutLib's `common` module; it carries the single justified NOLINT) rather than `operator[]` or new suppressions.
  - Reach static members through a qualified call (`Workouts::Workout::setFtp(x)`), never through an instance (`workout->setFtp(x)`).

## External dependencies

- `workoutlib` is a git submodule at `external/WorkoutLib` (remote: github.com/petrus82/workoutlib, depends on GarminFit; its own `AGENTS.md` applies there). The editor builds it from source via `add_subdirectory` — no install step; change library behavior there, then commit, push the submodule, and update the parent's gitlink. The system-installed copy (`/usr/lib/cmake/workoutlib`) is only a fallback when the submodule checkout is missing.
- gtest is linked as a plain system library (`-lgtest`, headers in `/usr/include/gtest`) — there is no `find_package(gtest)`; don't add one.
- `import std` works only with the experimental gate set in `cmake/stdlib-modules.cmake`. If CMake updates and you get "Experimental `import std` support not enabled", run `python extract_uuid.py` and update the `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` UUID for your CMake version in that file.

## Toolchain quirks

- Clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing compiler version may require patching those paths.
- C++ standard is C++23 (`CMAKE_CXX_STANDARD 23`); `.clangd` uses the `build/` compilation database and forces `-std=c++23`.
- LTO is only enabled for Release builds.
- Qt AUTOMOC runs on `.cppm` files; Qt < 6.13 cannot moc module units, so a fresh configure can fail with an AutoMoc error if the installed Qt is too old.

## Coverage

- Clang-only (and not in sanitizer builds): `Tests` and `UiTests` are built with `-fprofile-instr-generate -fcoverage-mapping`.
- Coverage data: build the custom target `coverage_target` (`ninja -C build coverage_target`) — it runs both test binaries (profile files `default.profraw` for Tests, `ui_tests.profraw` for UiTests), merges with `llvm-profdata`, and exports `lcov.info` via `llvm-cov` in `build/`. `ctest` does not depend on this target — run it explicitly to refresh `lcov.info`.
