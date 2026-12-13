# Test Strategy Plan — WorkoutEditor

Status: **implemented**. All tests below are written and passing in both the
`build/` (clang) and `build-asan/` (ASan/UBSan/LSan) presets. See §4.2 for
deviations from the original plan and §9 for the completed order.

Goals:

1. Add UI tests for the widget layer (model, view, `MainWindowUI`) next to the
   existing GoogleTest binary.
2. Integrate AddressSanitizer, UndefinedBehaviorSanitizer, and LeakSanitizer into
   the build/test flow.
3. Keep everything consistent with the project standards (C++23, C++20 modules, no
   moc, CMake ≥ 4.0 + Ninja, clang primary).

---

## 1. Verified constraints (evidence gathered in this session)

| Fact | Source |
| --- | --- |
| Qt 6.12.1 installed; CMake 4.5.1; clang 23.1.5; `/usr/bin/moc` present | environment check |
| `Qt6 Test` component is already in `find_package` but unused | `CMakeLists.txt:27` |
| Qt 6.12 **removed the `QTestCase` base class**; `QTEST_MAIN` only instantiates the test object and calls `QTest::qExec(&tc, argc, argv)` | `/usr/include/qt6/QtTest/qtest.h:233-296` |
| `qExec` discovers test functions **exclusively via the meta-object**: it iterates `metaObject()->method(i)` and keeps entries where `isValidSlot()` holds (`QMetaMethod::Slot`, private access, `void()` signature) | `src/testlib/qtestcase.cpp` (Qt 6.12 tag), `isValidSlot()` / `TestMethods::TestMethods()` |
| ⇒ A QTest test class **must** have `Q_OBJECT` + moc, or zero test functions are found. `QTEST_BATCH_TESTS`/`qRegisterTestCase` (6.5+) is CMake batch plumbing, not function discovery | same |
| Qt < 6.13 cannot moc module units (`.cppm`); `src/qtadapter.cppm` builds the `Qt` module by re-exporting curated names from `QtAdapter/generated_qt_exports.inc` | project `AGENTS.md`, `src/qtadapter.cppm` |
| All names needed for UI tests (`QApplication`, `QAction`, `QSpinBox`, `QStackedWidget`, `QStandardItemModel`, `QTreeView`, `QLineEdit`, `QPlainTextEdit`, `QComboBox`, `QLabel`, `QSplitter`, `QLoggingCategory`) are exported by the `Qt` module | `QtAdapter/generated_qt_exports.inc` |
| Existing test binary `Tests` is a plain (non-module) TU: `#include <gtest/gtest.h>` + `import <modules>`; coverage wiring runs it via `coverage_target` | `src/tests/main_tests.cpp`, `cmake/coverage.cmake` |
| `MainWindowUI` is stack-allocated in `main()` → destroyed at exit (LSan-friendly pattern) | `src/main.cpp:11` |
| Clang and GCC presets both write to `${sourceDir}/build` → a third build dir is needed for sanitizer builds | `CMakePresets.json` |
| `coverage_target` executes `$<TARGET_FILE:Tests>` directly; a sanitizer abort would corrupt/skip profile generation | `cmake/coverage.cmake:16` |
| **7** power zones, consistently: `PWZ::P1..P7` + `pwZone.Z1..Z7` (workoutlib `common_declarations.cppm:51-71`) and `Colors::zoneColors` with 7 entries (gray…darkMagenta) (`src/workoutcommon.cppm:14-23`) | code check |
| PowerZone-unit intensity passes through `convertToPowerZone` **unchanged** (`intensity.cppm:311-313: return intensity;`) → a file with intensity 0 or 8 in PowerZone unit reaches the model out-of-range; Watts/PercentFTP units always clamp to P1–P7 | code check |
| Model narrows the zone `uint16_t` to `qint8` (`workoutmodel.cppm:93-98`) → values > 127 would narrow badly; open-time validation (1–7) makes this moot for valid files | code check |
| Open/save already wired: `openFile` → `Workouts::openFile` → `QMessageBox::critical` on failure (`mainwindow.cppm:549-635`) → the invalid-file dialog has a natural home | code check |

**Consequence for the original question:** the classic QTest runner cannot avoid
`Q_OBJECT`/moc. If moc-free test code is a hard requirement, the QTest *runner* is off
the table; the Qt Test *library* utilities (`QSignalSpy`, `QAbstractItemModelTester`,
`QTest::keyClick`/`mouseClick`/`qWaitFor`) can still be used without moc, because they
are ordinary classes/functions.

---

## 2. Test runner decision — **DECIDED: Option A**

Three options were considered.

### Option A — Custom macro-free test registry (CHOSEN)

A small in-project test framework as a module: a registry of named test functions,
looped over by a runner. No `Q_OBJECT`, no moc, no framework macros, no
`QMetaObject`-based discovery. Test code stays module-based like the rest of
the project.

Design sketch (C++23, module style, ≥ 2-char identifiers, no macros):

```cpp
// src/tests/testregistry.cppm
export module testregistry;
import std;

export namespace testing
{
  export struct Failure
  {
    std::string message;
    std::source_location location;   // file/line without macros
  };

  // Per-test failure collector: every check runs, all failures are reported.
  export class FailureCollector
  {
  public:
    template <typename ActualType, typename ExpectedType>
    void checkEq (const ActualType &actual, const ExpectedType &expected,
                  std::source_location location = std::source_location::current ())
    {
      if (!(actual == expected))
        {
          m_failures.push_back (
              { formatCheckFailure (actual, expected), location });
        }
    }
    [[nodiscard]] auto failures () const { return m_failures; }
    [[nodiscard]] bool failed () const { return !m_failures.empty (); }
  private:
    std::vector<Failure> m_failures;
  };

  using TestFunction = std::function<void (FailureCollector &)>;

  export class Registry
  {
  public:
    static Registry &instance ();
    void add (std::string_view name, TestFunction function);
    int run (int argc, char **argv);   // argv[1..] = substring name filters
  };
}
```

- `std::function` rather than raw function pointers, so lambdas can capture fixtures
  (demo workout, widget under test).
- Failure reporting via `std::source_location` — file/line without `__FILE__`/`__LINE__`
  macros and without exceptions (matches the project's `std::expected` philosophy).
- All checks inside a test execute; all failures are reported together (better
  diagnostics than first-failure-only).

Test module + runner:

```cpp
// src/tests/ui_tests.cppm  — module unit, no includes
export module ui_tests;
import std;
import Qt;
import mainwindow;
import workoutmodel;
import workoutview;
import workoutlib;
import testregistry;

export void registerUiTests ()
{
  auto &registry = testing::Registry::instance ();
  registry.add ("model.treeStructure",
                [](testing::FailureCollector &checks) { /* ... */ });
  // ...
}
```

```cpp
// src/tests/ui_tests_main.cpp — plain TU (precedent: src/main.cpp)
import std;
import Qt;
import testregistry;
import ui_tests;

int main (int argc, char **argv)
{
  QApplication appInstance (argc, argv);   // parses "-platform offscreen" from argv
  registerUiTests ();                      // explicit registration: no static-init
  return testing::Registry::instance ().run (argc, argv);
}
```

Why explicit registration (`registerUiTests()` called by the runner) instead of
static-initializer self-registration: module units are linked via the BMI/file-set
mechanism; an imported-but-"unused" module can in principle be stripped, and
static-init order across TUs is fragile. Explicit calls are predictable and greppable.

Lifecycle rules baked into the design:

- `QApplication` lives on the runner's stack → destroyed at exit → LSan-clean.
- Widgets under test: stack / `std::unique_ptr` / parented — never leaked at top level.
- One `QApplication` per process; all UI tests run under it.
- Headless: `UiTests -platform offscreen` as a ctest `COMMAND` argument (QApplication
  parses it; no env var needed for manual runs).

Trade-offs (honest):

- (+) Zero macros, zero includes in test code, fully module-based — the stated goal.
- (+) Full control; trivially sanitizer/coverage-compatible; `--filter` = positional
  substring args.
- (−) We own the runner (~100–150 lines): no JUnit/XML output, no value-parameterized
  tables, no benchmarking until we add them (all optional later).
- (−) Two runners coexist (gtest `Tests` + custom `UiTests`) until/unless migration
  (**decision: they coexist for now**).

### Option B — gtest runner + Qt Test library utilities

Keep the existing `Tests` binary as runner; link `Qt6::Test`; use `QSignalSpy`,
`QAbstractItemModelTester`, and `QTest` event helpers inside gtest tests. Test TUs
follow the existing `main_tests.cpp` pattern (`#include <gtest/gtest.h>`,
`#include <QSignalSpy>`, `import <modules>`).

- (+) Least new code; gtest gives filtering, assertions, coverage wiring for free.
- (−) Test files keep macros (`TEST`, `EXPECT_*`) and includes — the thing this plan
  is trying to move away from; `QApplication` fixture must cooperate with gtest's
  argv handling (offscreen via `QT_QPA_PLATFORM` env in ctest instead of `-platform`).

### Option C — Separate classic QTest binary (`UiTests`, `QTEST_MAIN`)

Test classes with `Q_OBJECT` + `private slots` in regular `.h` files, AUTOMOC on the
headers, implementation/`QTEST_MAIN` in `.cpp` files that `import` the modules.

- (+) Battle-tested runner: data tables, `-functions`, XML logging, crash watchdog.
- (−) **Requires** `Q_OBJECT`/moc and old-style includes in test scaffolding —
  directly contrary to the module-first goal; Qt 6.12's removed `QTestCase` means the
  published examples need slight adaptation anyway.

**Decision: Option A** (user-confirmed). It is the only option that satisfies "no
macros, no moc, module-based test code" while still allowing Qt UI testing (event
simulation via `QTest::` helpers is available as plain library functions; `QSignalSpy`
is included in the test module's global module fragment — user chose the simple route,
see §8.5).

Existing `Tests` (gtest) binary stays unchanged for now; migration of its tests onto
the custom registry is a possible later step, not part of this plan.

---

## 3. Sanitizer integration (ASan + UBSan + LSan)

Scope decision (already made): **test binaries only**, not the app.

### Build

- New cache option `ENABLE_SANITIZERS` (default `OFF`).
- New configure preset **"Clang Debug Sanitizers"**: inherits the Clang preset,
  overrides `binaryDir` to `${sourceDir}/build-asan` (the two existing presets share
  `build/`; sanitizer artifacts must not collide with coverage artifacts), sets
  `ENABLE_SANITIZERS=ON`.
- When `ENABLE_SANITIZERS`: apply to `Tests` **and** `UiTests`
  - compile: `-fsanitize=address,undefined -fno-omit-frame-pointer -g`
  - link: `-fsanitize=address,undefined`
  - LSan needs no extra flag — it ships with ASan on Linux and `detect_leaks=1` is
    the default.

### Runtime (ctest `ENVIRONMENT`, both test entries)

- `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1:symbolize=1`
  (llvm-symbolizer already present — used by the coverage tooling)
- `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`
- Env-based halt (rather than `-fno-sanitize-recover`) keeps one binary usable for
  interactive debugging. Caveat: manual runs without the env vars get UBSan's
  recover mode (report + continue) — document it; ASan still aborts regardless.

### Coverage gating (already decided)

- When `ENABLE_SANITIZERS=ON`: skip coverage flags on the test targets and drop the
  `DEPENDS coverage_target` from both `add_test` entries. A sanitizer abort corrupts
  profile generation; coverage in a sanitized build doubles runtime for no benefit.

### Caveats / known risks

- Qt libraries are not sanitizer-built; ASan still intercepts malloc globally, so
  project-code diagnostics work — just no Qt-internal reports.
- LSan false positives are possible from Qt internal caches (icon theme, font db).
  Plan: start without a suppressions file; add `sanitizer_suppressions.txt` +
  `ASAN_OPTIONS=suppressions=...` only if real noise appears. Test code must own its
  widgets (stack/unique_ptr) so everything is freed at exit.
- ASan + `import std` BMI + clang 23: untested combination — **smoke-test first**
  (configure + build the sanitizer preset before writing tests).
- GCC sanitizer variant: deferred; clang stays primary (GCC preset can get the same
  option later if wanted).

---

## 4. Test content

All new tests live in the `UiTests` binary (custom registry), module-based.
Existing gtest tests are untouched.

| # | Area | Tests | Depends on wiring |
|---|------|-------|-------------------|
| 1 | `workoutmodel` | Tree structure from the demo workout: row counts per top-level item; `DisplayRole` texts for known intervals | no |
| 2 | `workoutmodel` | `PathRole` round-trip: `getInterval(item)` returns the matching `Interval*`; `nullptr` item / invalid index → `nullptr` | no |
| 3 | `workoutcommon`/`workoutmodel` | Zone colors: invariant `zoneColors.size() == 7` (== PWZ `P1..P7` count); every zone in the demo workout maps to `Colors::zoneN`. Out-of-range reaching the color lookup is a **developer error** → `std::terminate` (policy in §4.1) | no |
| 4 | `workoutmodel` | Repeat rows exist and carry repeat metadata | no |
| 5 | `workoutmodel` | `dataChanged` → `onDataChanged` recursion guard: trigger a change, assert no infinite rebuild / no stack overflow (TODO line 32) — **ASan/LSan smoke test** | yes (guard) |
| 6 | `workoutview` | `CalculateBlockEnds` edge cases: empty repeats, `times = 0`, `begin > end`, deep nesting (keep in gtest `Tests` — `friend class WorkoutViewTests` already exists) | no |
| 7 | `workoutview` | `plotArea()` / `getX`/`getY` mapping with real geometry after `resize()` | no |
| 8 | `workoutview` | `setMaxPower`/`setPowerStep`/`setMaxDuration`/`setDurationStep` clamping (`qMax(10, …)`, duration rounding) | no |
| 9 | `mainwindow` | Smoke: `MainWindowUI` constructs offscreen; menus/toolbar/splitter exist (`findChild`); window title/actions present | no |
| 10 | `mainwindow` | FTP `QSpinBox::valueChanged` → workout FTP updated, view repaints without crash | yes (TODO line 16) |
| 11 | `mainwindow` | Interval selection (`WorkoutView::intervalSelected`, `QTest::mouseClick` on the view or direct handler call) → stacked widget switches to the interval panel, tree row selected | yes (TODO lines 4, 9–12) |
| 12 | `mainwindow` | Tree `selectionChanged` → interval panel populated with the selected interval's data | yes (TODO line 13) |
| 13 | interval panel | Add sub-interval button → model row count grows; Remove → shrinks; Remove button state follows selection | yes (TODO line 23) |
| 14 | `signal` | Receiver deleted before disconnect/emit → no dangling use (ASan catches it) | no |
| 15 | file I/O | Open/save round-trip: save demo workout to a temp dir, reopen, compare model tree (TODO line 42). **Invalid file**: temp file with a PowerZone intensity outside 1–7 → open rejected with error, user informed via dialog (validation function tested directly; the dialog is the existing thin `QMessageBox::critical` path) | yes (§5 item 8) |

Event-simulation helpers (`QTest::mouseClick`, `QTest::keyClicks`, `QTest::qWaitFor`)
and `QSignalSpy` (include in the test module's global module fragment — §8.5) — no moc
needed for any of them.

### 4.1 Zone-color policy (revised per review)

The earlier "out-of-range → lightGray fallback" was rejected. Facts established in
code:

- There are exactly **7** power zones, consistently across workoutlib (`PWZ::P1..P7`,
  `pwZone.Z1..Z7`) and the editor (`Colors::zoneColors`, 7 entries). The invariant is
  "always 7", enforced by test 3.
- Current fallback sites (both to be changed):
  - `src/workoutmodel.cppm:100-107` — out-of-range → `lightGray`;
  - `src/workoutview.cppm:140-145` — invalid → `zoneColors.first()`.
- Out-of-range values *can* arrive from data: `convertToPowerZone` passes
  PowerZone-unit intensity through unchanged (`intensity.cppm:311-313`), so a file
  containing intensity 0 or 8 reaches the model. The `uint16_t` → `qint8` narrowing
  in the model (`workoutmodel.cppm:93-98`) makes large values worse.

**Policy (user decision):**

1. **Data-driven invalid zones are caught at the file boundary**: open-time
   validation (§5 item 8) rejects files with PowerZone intensity outside 1–7, and the
   user is informed via the existing error dialog. The workout is never loaded.
2. **Out-of-range reaching the color lookup is therefore a developer error** →
   replace both fallbacks with `std::terminate()` (a hard guard, not a runtime
   recovery path). Same for the invariant `zoneColors.size() == 7` at model/view
   construction.
3. **Testing the terminate path**: the custom runner has no death tests; the guard is
   covered by the invariant tests (valid zones 1–7 all map correctly, size is 7) plus
   code review. A subprocess-based death check can be added later if desired —
   explicitly out of scope for now.

### 4.2 Implementation notes (deviations and additions found during implementation)

The suite is 17 tests (16 planned + 1 regression test added during ASan work).
Deviations from the plan above, all forced by verified facts:

1. **Test access pattern**: tests reach internals via friend classes following the
   existing `WorkoutViewTests` precedent. The hook class is defined **inside the
   module under test** and exported: `MainWindowUITests` in `mainwindow.cppm`
   (workout, loadWorkout, treeView, treeModel, workoutView, panelStack, ftpSpinBox,
   intensity/duration spinboxes, sub-interval buttons, removeIntervalAction,
   selectedPath/selectedNodeType, intervalPanelIndex, validatePowerZones).
   `WorkoutViewTests` gained `maxPowerOf`/`powerStepOf`/`maxDurationOf`/
   `durationStepOf` accessors for the clamping test.

2. **Test 14 (signal lifecycle) redesigned**: the custom `Signal` has **no
   disconnect** and captures raw pointers — emitting after the receiver is deleted
   is UB and untestable in-process. The test instead verifies (a) safe ordering:
   receiver outlives the emissions, both die cleanly; (b) the Qt pattern that
   *does* guarantee safety: `QObject::connect` with a receiver deleted before the
   emit → auto-disconnect, surviving receiver still called once. ASan watches for
   use-after-free throughout.

3. **Test 15 (invalid zones) tests `validatePowerZones` directly on in-memory
   workouts**: the plan format normalises PowerZone→Watts on write, so a file
   physically cannot carry an out-of-range zone. The validation function is the
   same check `openFile` runs before loading, so testing it directly covers the
   policy; the `QMessageBox::critical` path is the existing thin wiring.

4. **Round-trip fixture avoids repeats**: the plan format only writes
   `REPEAT=count` when sub-intervals exist, and the reader normalises
   begin/end to -1. Additionally the reader turns `REPEAT=0` into a times=0
   repeat row (workoutlib format quirk), so sub-row counts of reopened workouts
   differ from in-memory ones. The round-trip test therefore compares
   workout-level structure (interval count, duration, intensity, sub count) and
   the top-level model tree only.

5. **New regression test `model.parentForwarding`**: ASan/LSan debugging found a
   real production bug — `WorkoutModel`'s constructor accepted a `parent` argument
   but never forwarded it to the `QStandardItemModel` base, leaving the model
   orphaned (never deleted with the window → leak). Fixed in `workoutmodel.cppm`.
   The regression test asserts `model->parent() == &window` **deterministically**
   (fires in any build, proven by temporarily reintroducing the bug) and keeps the
   construct-and-destroy path so LSan flags a recurrence in sanitizer builds.

6. **ctest `DEPENDS` was never a valid linkage**: `DEPENDS` is not an `add_test`
   keyword — it was forwarded to the executable as a positional argument (the
   original CMakeLists had the same latent bug; gtest silently ignored it).
   Removed; coverage is produced solely by `ninja coverage_target`.

7. **FTP is global state**: `Workout::setFtp`/`getFtp` delegate to
   `TrainingData::instance()`, so FTP changes leak across the test process
   (harmless — fixtures use Watts/PowerZone and do not depend on FTP). The FTP
   test picks a target guaranteed to differ from the spinbox's initial value.

8. **Runner details**: positional argv = substring filters; `QApplication` lives
   on the runner stack; `-platform offscreen` passed via argv. `testregistry`
   gained `describe(QColor)`, `describe(vector<size_t>)` and friends for readable
   failure messages.

---

## 5. Phase 0 — TODO wiring required before UI tests 10–13

**DECIDED: minimal set.** Tests 10–13 and 15 are meaningless without these; the rest
of `TODO.md` stays as follow-up work.

Minimum set from `TODO.md`:

1. Mount `QStackedWidget` into `m_splitter` with stretch factor (structural, line 4).
2. Pick a sane initial view (structural, line 5).
3. `WorkoutView::intervalSelected` handler: stacked-widget switch + populate interval
   panel + select corresponding tree row (lines 9–12).
4. `m_treeView->selectionChanged` → same handler (line 13).
5. FTP `QSpinBox::valueChanged` → `setFtp(...)` + repaint (line 16).
6. Add/Remove sub-interval buttons wired to the model (line 23).
7. `WorkoutModel::onDataChanged` recursion guard (line 32) — re-entrancy flag.
8. **File-open validation (§4.1)**: after `Workouts::openFile(file)` succeeds, walk
   all intervals; if any PowerZone-unit intensity is outside 1–7, discard the workout,
   return an error, and let the existing `QMessageBox::critical` path (`mainwindow.cppm:577-583`)
   inform the user. Validation lives in the editor (walk intervals via public API) to
   avoid touching workoutlib; alternative — validate inside `convertToPowerZone`
   (workoutlib change → rebuild/install per WorkoutLib `AGENTS.md`) — decide during
   implementation.

Deferred (not blocking the above tests, listed for completeness): statistics labels
(line 17), name/notes wiring (line 18), Add/Remove repeat buttons (line 24),
valueChanged slots for intensity/duration spinboxes (line 25), unit-box conversion
(line 26), `repeatTimes` (line 27).

---

## 6. CMake / preset changes (implementation checklist)

`CMakeLists.txt`:

- [x] `option(ENABLE_SANITIZERS "...", OFF)`.
- [x] New target `UiTests`:
  - sources: `src/tests/ui_tests_main.cpp` (plain TU)
  - `FILE_SET CXX_MODULES`: `src/tests/testregistry.cppm`, `src/tests/ui_tests.cppm`
  - link: `Qt6::Core Gui Widgets`, `workoutlib::workoutlib` (+ `Qt6::Test`)
  - sanitizer flags when `ENABLE_SANITIZERS` (compile + link)
- [x] Coverage flags on `Tests` (and `UiTests`) gated behind `if(NOT ENABLE_SANITIZERS)`.
- [x] `add_test(NAME UiTests COMMAND UiTests -platform offscreen)`.
      **Deviation:** `DEPENDS coverage_target` was dropped entirely — `DEPENDS` is
      not an `add_test` keyword (latent pre-existing bug for `LibraryTests` too);
      coverage runs via `ninja coverage_target` only.
- [x] ctest `ENVIRONMENT` with `ASAN_OPTIONS`/`UBSAN_OPTIONS` when sanitizers active.

`CMakePresets.json`:

- [x] Preset "Clang Debug Sanitizers": inherit "Clang Debug Build", override
  `binaryDir` → `${sourceDir}/build-asan`, `ENABLE_SANITIZERS=ON`.

`cmake/coverage.cmake` (non-sanitizer builds):

- [x] Run `UiTests` as well, with a distinct profile file
  (`LLVM_PROFILE_FILE=ui_tests.profraw`), merge both raw files
  (`llvm-profdata merge default.profraw ui_tests.profraw`), export lcov with both
  `--object=Tests --object=UiTests`.
- [x] All artifact paths are **absolute inside the build directory** (working-dir
  independent; nothing lands in the source tree).
- [x] Include gated behind `NOT ENABLE_SANITIZERS` in `CMakeLists.txt`.

`.gitignore`:

- [x] `build-asan/**`, `*.profraw`, `*.profdata`; committed `default.profraw`
  untracked (`git rm --cached`) and deleted.

---

## 7. Execution & acceptance criteria (per AGENTS.md)

1. **Smoke first:** configure + build the sanitizer preset *before* writing tests
   (validates ASan + `import std` + modules on clang 23).
2. `clang-format -i` on every modified/added C++ file.
3. Build both presets: `cmake --preset "Clang Debug Build"` and
   `cmake --preset "Clang Debug Sanitizers"`; `ninja -C build` / `ninja -C build-asan`.
4. `ctest` in both build dirs: `LibraryTests` + `UiTests` green; sanitizer run clean
   under ASan/UBSan/LSan (or documented suppressions).
5. Zero compiler warnings; clangd/clang-tidy diagnostics resolved
   (`cppcoreguidelines-*`), suppressions only with justified `NOLINT`.
6. Coverage still works in the normal Debug build (`ninja -C build coverage_target`,
   `lcov.info` regenerated including `UiTests`).
7. Report executed checks and anything unverifiable.

---

## 8. Decisions (all resolved)

| # | Question | Decision |
|---|----------|----------|
| 1 | Runner | **Option A** — custom macro-free registry (`testregistry` module + `UiTests` binary) |
| 2 | Failure style | **`FailureCollector` + `std::source_location`** — all failures reported with file/line |
| 3 | Phase 0 scope | **Minimal wiring set** (§5 items 1–8); rest of TODO.md is follow-up |
| 4 | Migration | **Keep gtest `Tests` binary as-is**; no migration in this effort |
| 5 | `QSignalSpy` access | **Simple route** — include in the test module's global module fragment; no QtAdapter changes |
| 6 | Zone count | **7** — current design kept (PWZ P1–P7 / zoneColors); invariant enforced by test 3 |
| 7 | Invalid zone data | **Error at the file boundary + user dialog**: open-time validation rejects PowerZone intensity outside 1–7, `QMessageBox::critical` informs the user; out-of-range reaching the color lookup = developer error → `std::terminate` (§4.1) |

---

## 9. Suggested implementation order

1. Sanitizer smoke test (preset + flags, empty build) — de-risks the toolchain combo.
2. `testregistry` module + `ui_tests_main.cpp` + one trivial UI test → prove the
   runner, offscreen platform, LSan cleanliness end-to-end.
3. Phase 0 wiring (§5 items 1–8, incl. file-open validation) with the recursion guard
   first (it is the ASan/LSan test case).
4. Model/view tests (1–8) — no wiring dependencies.
5. UI wiring tests (9–13) + signal lifecycle (14) + open/save round-trip & invalid-file
   tests (15).
6. Coverage extension + `.gitignore` + final verification pass (§7).