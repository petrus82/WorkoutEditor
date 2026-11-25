# AGENTS.md

Qt6 workout editor in C++23 modules. CMake ≥ 4.0 + Ninja, clang or gcc. Single executable (`workouteditor`) plus one gtest binary (`Tests`).

## Build & test

- Configure: `cmake --preset "Clang Debug Build"` (or `"GCC Debug Build"`) — writes to `build/`.
- Build: `ninja -C build`
- Run tests: `./build/Tests` (ctest target is `LibraryTests`; `ctest -R LibraryTests` in `build/`)
- Single test: `./build/Tests --gtest_filter=WorkoutViewTests.CalculateBlockEnds`

## Modules & code layout

- All C++ lives in C++ module units (`src/*.cppm`); `src/main.cpp` is the only non-module TU. Entry point: `MainWindowUI` in `src/mainwindow.cppm`.
- Modules: `mainwindow`, `workoutmodel`, `workoutview`, `workoutcommon`.
- Tests reach into private members via `friend class WorkoutViewTests;` declarations in the module under test — test classes must keep these exact names.

## External dependencies

- `workoutlib` is a system-installed CMake package (`/usr/lib/cmake/workoutlib`), depends on GarminFit. Its source project lives in `../WorkoutLib` (its own `AGENTS.md` applies there) — change library behavior there, rebuild/install it, then pick it up here.
- gtest is linked as a plain system library (`-lgtest`, headers in `/usr/include/gtest`) — there is no `find_package(gtest)`; don't add one.
- `import std` works only with the experimental gate set in `cmake/stdlib-modules.cmake`. If CMake updates and you get "Experimental `import std` support not enabled", run `python extract_uuid.py` and update the `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` UUID for your CMake version in that file.

## Toolchain quirks

- Clang toolchain (`cmake/clang-toolchain.cmake`) uses `-stdlib=libstdc++` (libc++ has namespace issues with `import std`) and hardcodes the `libstdc++.modules.json` path; the GCC toolchain hardcodes a GCC 16 path. Changing compiler version may require patching those paths.
- C++ standard is C++23 (`CMAKE_CXX_STANDARD 23`); `.clangd` uses the `build/` compilation database and forces `-std=c++23`.
- LTO is only enabled for Release builds.
- Qt AUTOMOC runs on `.cppm` files; Qt < 6.13 cannot moc module units, so a fresh configure can fail with an AutoMoc error if the installed Qt is too old.

## Coverage

- Clang-only: `Tests` is built with `-fprofile-instr-generate -fcoverage-mapping`.
- Coverage data: build the custom target `coverage_target` (`ninja -C build coverage_target`) — it runs tests with `LLVM_PROFILE_FILE=default.profraw`, merges with `llvm-profdata`, and exports `lcov.info` via `llvm-cov` in `build/`. `ctest`'s `LibraryTests` depends on this target.
