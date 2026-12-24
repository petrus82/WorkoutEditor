# Test Strategy — WorkoutEditor

## Scope and constraints

The suite has two executables:

- `Tests`: GoogleTest for the custom `Signal` delivery tests and the
  `WorkoutView::calculateBlockEnds()` table cases.
- `UiTests`: the macro-free, moc-free custom registry for editor model, view,
  main-window, fixture, runner, and file-workflow behavior.

Production and test code use C++23 modules. UI tests do not use gtest, Qt
test macros, `Q_OBJECT`, or new header includes. The existing Qt module adapter
is the interoperability boundary for Qt types.

## Runner

`src/tests/testregistry.cppm` provides:

- nonfatal `check...` functions that collect independent failures;
- fatal `require...` functions that stop only the current test before invalid
  pointer, index, or `std::expected` access;
- duplicate-name rejection during explicit registration;
- exception conversion to test failures, source locations, summaries, and
  distinct success/failure/usage exit statuses.

Filters are explicit:

```bash
./build/UiTests -platform offscreen --filter view.logicalSegments
./build/UiTests -platform offscreen --filter=view.logicalSegments
./build/UiTests -platform offscreen -- view.logicalSegments
```

Qt options and their values are skipped. Other positional arguments before
`--` are usage errors; option values are never silently treated as filters.
`src/tests/runner_tests.cppm` tests passing, failing, throwing, fatal, duplicate,
filtered, and no-match cases.

## Fixtures and isolation

`src/tests/ui_test_fixtures.cppm` provides shared workout builders and a
stack-based `MainWindowFixture`. The fixture centralizes widget access,
validated interval/unit selection, workout adoption, and file actions.
`GlobalStateGuard` restores FTP and maximum heart rate after every fixture or
legacy UI test that can change them.

Modal helpers use stack-owned, single-shot timers and a watchdog. They target
the active modal widget, reject dialogs when the expected button is unavailable,
and stop/destroy timers on every exit path. File tests use `QTemporaryDir`, so
concurrent UI-test processes do not share fixed pathnames.

The custom `Signal` intentionally stores raw, non-owning receiver pointers. A
receiver must outlive the signal and must not be destroyed before a later
emission. Tests cover delivery to multiple receivers; they do not claim
receiver-destruction safety.

## Current behavioral coverage

- Model construction, parent ownership, recursive tree contents, paths,
  reverse lookup, null workouts, real `dataChanged` emission, and explicit
  reentrant rebuilds.
- Real view painting and mouse hit-testing for parents, subintervals, repeats,
  hit/miss/toggle behavior, independent interior geometry, duplicate identity,
  reloads, and structural edits followed by repainting.
- Main-window selection, editing, intensity pair preservation, duration and
  intensity unit wiring, workout-basis confirmation, and nested zone validation.
- Editor file integration: successful open/save, malformed input preservation,
  cancellation, save failure, error dialogs, filename/basis/capacity/unit
  synchronization, and temporary-directory isolation.

The direct WorkoutLib save/open round-trip was removed from `UiTests`; its
serialization-fidelity coverage is tracked for `../WorkoutLib` in `TODO.md`.
Editor tests retain only editor-owned integration and validation assertions.

## Module layout

Runner, fixture, workout-type, and file-workflow tests have separate module
units under `src/tests/`. The remaining legacy model/view/main-window and
validation registrations are still in `src/tests/ui_tests.cppm`; further
splitting into model/view/main-window modules is follow-up work.

## Coverage

Run:

```bash
ninja -C build coverage_target
```

Artifacts in `build/`:

- `lcov.info`: full coverage, including tests and imported modules.
- `production_lcov.info`: only direct editor production modules under `src/`.
- `production_coverage.txt`: per-module line and branch summaries.

The production report excludes `src/tests/*` and WorkoutLib. Line coverage is
reported separately from branch coverage; uncovered branches are reviewed for
behavioral value rather than treated as a line-coverage substitute.

## Verification

```bash
clang-format -i <modified C++ files>
cmake --preset "Clang Debug Build"
ninja -C build
./build/Tests
./build/UiTests -platform offscreen
ctest --test-dir build --output-on-failure
ninja -C build coverage_target
cmake --preset "Clang Debug Sanitizers"
ninja -C build-asan
ctest --test-dir build-asan --output-on-failure
```

UI tests should also be run individually and repeatedly. Static-analysis and
coverage-tool diagnostics must be reviewed; external WorkoutLib diagnostics are
reported separately rather than modified as part of this repository's refactor.
