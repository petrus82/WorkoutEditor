# TODOs

## Structural
- [x] Mount `QStackedWidget` into `m_splitter` and give the right panel a stretch factor.
- [x] Decide the initial view: `initialView()` is currently at index 2 (interval panel) and never shown. Pick a sane default (e.g. workout panel or initial view). — widget 0 is shown first (verified by `mainwindow.smoke`).
- [ ] Wire `initialView()` welcome instructions (mentions warmup interval) to the actual example workout or reword.

## Signal / slot connections
- [x] Connect `WorkoutView::intervalSelected` to a handler that:
  - switches the stacked widget to the interval panel,
  - populates the interval panel for the selected interval,
  - optionally selects the corresponding row in the tree view.
- [x] Connect `m_treeView->selectionChanged` / clicked to a similar handler.
- [ ] Connect `m_workoutTreeModel::typeChanged` / `onDataChanged` to the right panel. (`typeChanged` is now private after the clang-tidy cleanup — expose an accessor or use Qt's `dataChanged` when wiring.)
- [ ] Connect `action: new` → new workout (or a placeholder) and `action: quit` → close/quit.
- [x] Wire the FTP `QSpinBox` `valueChanged` to `m_workout->setFtp(...)` and repaint/update.
- [ ] Populate statistics labels (duration, TSS, intensity factor, average power, maximum power) — currently static/empty.
- [ ] Wire name `QLineEdit` and notes `QPlainTextEdit` to `m_workout` (set name/notes) and update the model.

## Interval panel
- [ ] Populate `subIntervalList` and `repeatList` models.
- [ ] Populate `repeatBegin`/`repeatEnd` ComboBoxes with sub-interval indices.
- [x] Connect Add/Remove sub-interval buttons (add/remove sub-intervals from the workout; populate/reset remove button state).
- [ ] Connect Add/Remove repeat buttons (add/remove repeats for the interval; enable/disable Remove based on selection).
- [ ] Add valueChanged slots for `intensityValue` / `durationValue` / `subIntervalIntensity` / `subIntervalDuration` to apply edits to the selected interval.
- [x] Handle unit changes with value conversion. — Units moved to the toolbar (workout-wide: intensity/duration unit combos + workout-type combo beside the capacity spinbox). Intensity conversion runs through the workoutlib getters (`getPercentFTP` etc.); the duration spinboxes are `QDoubleSpinBox` so minutes are fractional (45 s = 0.75 min) and display-only (the model keeps seconds). The workout type (power/heart rate) filters the intensity units and rebinds the capacity spinbox FTP ↔ Max HR, asking for confirmation before erasing intervals. Covered by `mainwindow.unitControlsInToolbar` / `intensityUnitConversion` / `durationUnitConversion` / `workoutTypeBasis` / `workoutTypeConfirmation`.
- [ ] Handle `repeatTimes` SpinBox (write to repeat; update model/view).

## Workout view / model
- [ ] Call `WorkoutView::setMaxPower` / `setPowerStep` / `setMaxDuration` / `setDurationStep` (or derive them from the workout) so the plot uses actual workout data.
- [ ] Recompute workout statistics on load/edit and on open/save.
- [x] Guard against `WorkoutModel::onDataChanged` recursion (`clear()` → `buildTree()` → `appendRow` → `dataChanged` → `onDataChanged`); consider a re-entrancy flag or avoid rebuilding on `dataChanged`. — guard in place, covered by `model.recursionGuard`.
- [ ] Refresh the model/view and statistics after open/save and after edits.

## Housekeeping / project
- [ ] Fix `CMakeLists.txt` install rule: `install(TARGETS ${LIBRARY_NAME} ...)` — `LIBRARY_NAME` is undefined. Remove or define it.
- [ ] Update template metadata/README (project description, homepage URL, setup instructions).
- [x] Verify `coverage_target` works with Clang (`ninja -C build coverage_target`). — runs both test binaries fresh, merges, exports lcov for both; all artifacts land in the build dir.
- [x] Resolve the remaining **pre-existing** clang-tidy warnings (was: workoutview 74, mainwindow 65, workoutcommon 24, workoutmodel 7 — 170 total; deferred by decision). Fixed across the codebase: magic numbers became named constants, unchecked `operator[]` became `.at()`, float axis loops became integer tick loops, non-const globals became `const`, and public data members moved behind accessors. `cppcoreguidelines-owning-memory` stays consolidated in the `qobjectptr` module (single justified suppression; the two remaining NOLINTs in `ui_tests.cppm` cover a non-QObject `QStandardItem` and a deliberate `delete`). A full clang-tidy sweep over all project files is warning-free; the only leftovers are 4 clang-analyzer dead-store warnings inside the external workoutlib library (separate project).
- [ ] Populate or remove empty `testfiles/` and `.vscode/`.
- [ ] Decide on mockups/Python tooling (`workout_editor_mockup.py`, `extract_uuid.py`, PNG) — keep, move, or remove.
- [x] Consider removing `default.profraw` from the repo / gitignore it. — untracked, deleted, `*.profraw`/`*.profdata` ignored; all profile writes go to the build dir.
- [x] Add a test for open/save or model editing; consider tests for the interval panel logic. — `file.openSaveRoundTrip`, `file.invalidZoneRejection`, and the interval-panel tests 12/13.

## Misc / unused
- [ ] Remove/repurpose unused members (`m_scene`, `title`, `m_menu`, `initialView()` welcome text) or wire them.

## WorkoutLib follow-up coverage
- [ ] Add the direct `Workout::saveFile()` / `Workouts::openFile()` round-trip coverage to `../WorkoutLib`; it was removed from WorkoutEditor's `UiTests` because serialization fidelity belongs to the library suite. Editor tests will continue to cover file-dialog integration and editor-owned validation.
