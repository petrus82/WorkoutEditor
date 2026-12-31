# AGENTS.md

Qt6 workout editor in C++23 modules. CMake ≥ 4.0 + Ninja, clang or gcc. One executable (`workouteditor`) plus one test binary: `Tests` (custom macro-free registry, no gtest).

## Build & test

- Configure: `cmake --preset "Clang Debug Build"` (or `"GCC Debug Build"`) — writes to `build/`.
- Build: `ninja -C build`
- Run tests: `./build/Tests -platform offscreen` (offscreen for headless UI runs). ctest target: `Tests` — `ctest -R Tests` in `build/`.
- Single test: substring filters via `--filter <name>` or positional arguments after `--`, e.g. `./build/Tests -platform offscreen -- intensityUnitConversion`.

## Modules & code layout

- App C++ lives in C++20 module units: `.cppm` interface units (`src/*.cppm`) hold declarations, and `.cpp` implementation units (`src/*.cpp`, first line `module X;`) hold the function definitions, each with a Doxygen comment. `src/main.cpp` is the app's only non-module TU. Entry point: `MainWindowUI` in `src/mainwindow.cppm`. The test binary has its own non-module entry point (`src/tests/tests_main.cpp`) and module units under `src/tests/` with the same interface/implementation split.
- Implementation-unit rules: an impl unit cannot `import` its own module (it implicitly sees the interface); it re-imports everything its bodies use (imports are not transitive) and replicates any `using namespace` directives; `static`/`override`/`explicit`/default args stay on declarations only; anonymous-namespace (internal-linkage) helpers must live in the unit where they are used. Templates, concepts, constexpr data and enums stay in the `.cppm`. CMake wiring: app impl units go in `SOURCE_FILES`, test impl units in `TEST_SOURCE_FILES` (which also pulls in `${SOURCE_FILES}`, because Tests compiles the app module interfaces and a missing impl is a link error).
- Modules: `mainwindow`, `workoutmodel`, `workoutview`, `workoutcommon`, `qobjectptr`, `Qt` (`src/qtadapter.cppm`), `signal`; test modules `testregistry`, `library_tests` and `ui_tests`.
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
- `import std` works only with the experimental gate set in `cmake/stdlib-modules.cmake`. If CMake updates and you get "Experimental `import std` support not enabled", run `python extract_uuid.py` and update the `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` UUID for your CMake version in that file.

## Toolchain quirks

- Clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing compiler version may require patching those paths.
- Windows builds use the LLVM-MinGW toolchain (`cmake/clang-mingw-toolchain.cmake`, presets `Clang MinGW Debug Build` / `Clang MinGW Release Build`): MSYS2 UCRT64 clang++ + GCC's libstdc++ (manifest at `C:/msys64/ucrt64/lib/libstdc++.modules.json`, overridable via `-DCMAKE_CXX_STDLIB_MODULES_JSON`). Qt must be the `win64_mingw` package (GCC-built, libstdc++ ABI) — `win64_llvm_mingw` is libc++-built and its std-crossing exports (`std::__1`, untagged `toStdString`) do not link against a libstdc++ build. MSVC is not viable — both runner toolsets hit a modules ICE (C1001) with Qt module imports; see README.md.
- C++ standard is C++23 (`CMAKE_CXX_STANDARD 23`); `.clangd` uses the `build/` compilation database and forces `-std=c++23`.
- LTO is only enabled for Release builds.
- Qt AUTOMOC runs on `.cppm` files; Qt < 6.13 cannot moc module units, so a fresh configure can fail with an AutoMoc error if the installed Qt is too old.

## Coverage

- Clang-only (and not in sanitizer builds): `Tests` is built with `-fprofile-instr-generate -fcoverage-mapping`.
- Coverage data: build the custom target `coverage_target` (`ninja -C build coverage_target`) — it runs the test binary (profile file `tests.profraw`), merges with `llvm-profdata`, and exports `lcov.info` via `llvm-cov` in `build/`. `ctest` does not depend on this target — run it explicitly to refresh `lcov.info`.
