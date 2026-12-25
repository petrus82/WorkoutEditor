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
- [ ] If receiver-lifetime safety is required, replace custom `Signal` raw receiver pointers with RAII connection tokens or QObject-aware disconnection. The current precondition is documented in `signal.cppm`; `signal.emission` covers delivery only, not destruction safety.
- [x] Connect `action: new` → new workout. — Confirms before erasing all existing data, then adopts the initial empty workout: clears intervals, filename and selection, and re-syncs the controls to the default units. The button is enabled only while input exists (intervals or an open file), so a click always confirms; a programmatic trigger on an empty workout is a no-op. Covered by `file.newActionState` / `file.newDeclineKeepsWorkout` / `file.newAcceptClearsWorkout` / `file.newOnEmptyWorkoutIsNoOp`.
- [ ] Connect `action: quit` → close/quit.
- [x] Wire the FTP `QSpinBox` `valueChanged` to `m_workout->setFtp(...)` and repaint/update.
- [x] Populate statistics labels (duration, TSS, intensity factor) from the workout. — Duration from `Workout::getTotalDuration` (HH:MM:SS), TSS and intensity factor from the workoutlib getters; both show "—" while the library cannot compute them (heart-rate workout, empty workout). The average/maximum power rows were removed as irrelevant for cycling workouts. Labels refresh on every data change via `refreshModelAndView`. Covered by `mainwindow.workoutStatistics`.
- [x] Wire name `QLineEdit` and notes `QPlainTextEdit` to `m_workout` (set name/notes) and update the model. — Selecting the workout root populates the fields; edits write back through `setName`/`setNotes` (guarded against feedback while populating) and the tree root row follows the name. Covered by `mainwindow.workoutNameNotesEditing` / `mainwindow.workoutNodeSelection`.

## Interval panel
- [x] Populate `subIntervalList` and `repeatList` models. — Populated on selection from the selected interval's sub-intervals/repeats. Covered by `repeat.beginEndAvailability` / `repeat.treeDisplay` / `repeat.removeRepeat`.
- [x] Populate `repeatBegin`/`repeatEnd` ComboBoxes with sub-interval indices. — The parent interval is always offered (anchor -1), followed by one entry per sub-interval (0-based anchors); item data carries the `Repeat::begin`/`end` anchor. Covered by `repeat.beginEndAvailability`.
- [x] Connect Add/Remove sub-interval buttons (add/remove sub-intervals from the workout; populate/reset remove button state).
- [x] Connect Add/Remove repeat buttons (add/remove repeats for the interval; enable/disable Remove based on selection). — Add writes `Repeat{begin, end, times}` from the panel to the selected interval; Remove deletes the repeat selected in the repeat list. Covered by `repeat.addWritesToWorkout` / `repeat.timesSemantics` / `repeat.sequenceInView` / `repeat.removeRepeat`.
- [ ] Add valueChanged slots for `intensityValue` / `durationValue` / `subIntervalIntensity` / `subIntervalDuration` to apply edits to the selected interval.
- [x] Handle unit changes with value conversion. — Units moved to the toolbar (workout-wide: intensity/duration unit combos + workout-type combo beside the capacity spinbox). Intensity conversion runs through the workoutlib getters (`getPercentFTP` etc.); the duration spinboxes are `QDoubleSpinBox` so minutes are fractional (45 s = 0.75 min) and display-only (the model keeps seconds). The workout type (power/heart rate) filters the intensity units and rebinds the capacity spinbox FTP ↔ Max HR, asking for confirmation before erasing intervals. Covered by `mainwindow.unitControlsInToolbar` / `intensityUnitConversion` / `durationUnitConversion` / `workoutTypeBasis` / `workoutTypeConfirmation`.
- [ ] Handle `repeatTimes` SpinBox (write to repeat; update model/view). — The spinbox feeds Add (`repeat.timesSemantics` covers times=2 repeating twice and times=1 showing the sequence once); live editing of an existing repeat's times is still open.

## Workout view / model
- [ ] Call `WorkoutView::setMaxPower` / `setPowerStep` / `setMaxDuration` / `setDurationStep` (or derive them from the workout) so the plot uses actual workout data.
- [x] Axis range adjustment: the visible power/time range changes in 50 W / 10 min steps. Middle-button wheel scrolling on the left edge band (power axis) or the bottom edge band (time axis, horizontal delta preferred, vertical fallback) adjusts the range — up/right grows it, down/left shrinks it, matching the +/− buttons. The explicit buttons sit beside their axis captions: −/+ above the power caption, −/+ right of the time caption inside the bottom edge band, Reset inset in the bottom-left corner; all gaps share one spacing and the buttons carry the view's background with black text. Clamped to 100–1500 W and 20–240 min; range buttons disable at the limits, reset restores the defaults. Covered by `view.axisRangeButtons` / `view.axisRangeClampsAtLimits` / `view.wheelAdjustsPowerOnLeftEdge` / `view.wheelAdjustsTimeOnBottomEdge` / `mainwindow.axisRangeControlsInWorkoutView`.
- [x] The time axis caption and tick labels follow the duration unit. — `WorkoutView::setTimeAxisInMinutes` switches the caption between "Minutes" and "Seconds" and scales the tick labels by 60 (the model keeps seconds); the main window syncs the view on every unit change and after a workout load resets the combo with its signals blocked, so the view syncs explicitly there. Covered by `view.timeAxisUnitAdjustsCaptionAndTicks` / `mainwindow.durationUnitUpdatesAxisCaption`.
- [x] Recompute workout statistics on load/edit and on open/save. — `updateWorkoutStatistics` runs inside `refreshModelAndView`, so every data change (edits, FTP changes, load, new) refreshes the labels; saving changes no data and needs no recompute. Covered by `mainwindow.workoutStatistics`.
- [x] Guard against `WorkoutModel::onDataChanged` recursion (`clear()` → `buildTree()` → `appendRow` → `dataChanged` → `onDataChanged`). — guard in place and covered by `model.recursionGuard` using a real `dataChanged` emission, explicit reentrant rebuild, and recursive tree comparison.
- [x] Refresh the model/view and statistics after open/save and after edits. — `refreshModelAndView` reloads model and view, the New action state and the statistics labels; open routes through it like every data change.

## Housekeeping / project
- [ ] Fix `CMakeLists.txt` install rule: `install(TARGETS ${LIBRARY_NAME} ...)` — `LIBRARY_NAME` is undefined. Remove or define it.
- [ ] Update template metadata/README (project description, homepage URL, setup instructions).
- [x] Verify `coverage_target` works with Clang (`ninja -C build coverage_target`). — runs both test binaries fresh, merges profiles, and exports full plus production-only lcov and per-module line/branch reports into the build dir.
- [x] Run clang-tidy on refactored production modules and new test modules; resolved new diagnostics. Legacy `ui_tests.cppm` and external WorkoutLib retain pre-existing style/analyzer warnings; no suppressions were added to hide them.
- [ ] Populate or remove empty `testfiles/` and `.vscode/`.
- [ ] Decide on mockups/Python tooling (`workout_editor_mockup.py`, `extract_uuid.py`, PNG) — keep, move, or remove.
- [x] Consider removing `default.profraw` from the repo / gitignore it. — untracked, deleted, `*.profraw`/`*.profdata` ignored; all profile writes go to the build dir.
- [x] Add editor file-workflow and model-editing tests. — `file.openSuccessSynchronizesEditor`, `file.failedOpenPreservesWorkout`, `file.cancellationAndSaveFailure`, `file.invalidZoneRejection`, `file.nestedHighZoneRejection`, and the interval-panel tests. Direct WorkoutLib serialization round-trip coverage remains a `../WorkoutLib` follow-up.

## Misc / unused
- [ ] Remove/repurpose unused members (`m_scene`, `title`, `m_menu`, `initialView()` welcome text) or wire them.

## WorkoutLib follow-up coverage
- [ ] Add the direct `Workout::saveFile()` / `Workouts::openFile()` round-trip coverage to `../WorkoutLib`; it was removed from WorkoutEditor's `UiTests` because serialization fidelity belongs to the library suite. Editor tests will continue to cover file-dialog integration and editor-owned validation.
