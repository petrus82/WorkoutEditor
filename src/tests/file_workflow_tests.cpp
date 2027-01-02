module file_workflow_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import mainwindow;
import workoutcommon;
import workoutlib;
import interval;

namespace
{
constexpr Workouts::PowerType fileFtp{ 200 };
constexpr Workouts::PowerType fileLowIntensity{ 100 };
constexpr Workouts::PowerType fileHighIntensity{ 200 };
constexpr int fileDurationSeconds{ 60 };

// Dirty-state editing fixtures: a two-interval watts workout gives the
// edit sequence a spare interval for the final removal, and the edit
// values differ from the populated defaults.
constexpr int twoIntervalCount{ 2 };
constexpr int editedIntensityPercentFtp{ 55 };
constexpr double editedDurationMinutes{ 2.0 };
constexpr int editedFtpWatts{ 250 };

Workouts::Workout makeFileWorkout ()
{
  using namespace Workouts;
  Workout workout{ "File workflow", "Editor integration fixture." };
  Workouts::Workout::setFtp (fileFtp);
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ fileLowIntensity, fileHighIntensity },
                 IntensityUnit::Watts },
      std::chrono::seconds{ fileDurationSeconds } });
  return workout;
}

Workouts::Workout makeTwoWattWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Two interval workout", "Dirty-state editing fixture." };
  Workouts::Workout::setFtp (fileFtp);
  for (int index{ 0 }; index < twoIntervalCount; ++index)
    {
      workout.addInterval (Interval{
          Intensity{ IntensityPair{ fileLowIntensity, fileHighIntensity },
                     IntensityUnit::Watts },
          std::chrono::seconds{ fileDurationSeconds } });
    }
  return workout;
}

Workouts::Workout makePercentFtpWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Percent FTP workout", "Relative intensity fixture." };
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ PowerValues::relLower, PowerValues::relUpper },
                 IntensityUnit::PercentFTP },
      std::chrono::seconds{ fileDurationSeconds } });
  return workout;
}

Workouts::Workout makeMixedPowerWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Mixed power", "Watts and %FTP fixture." };
  Workouts::Workout::setFtp (fileFtp);
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ fileLowIntensity, fileHighIntensity },
                 IntensityUnit::Watts },
      std::chrono::seconds{ fileDurationSeconds } });
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ PowerValues::relLower, PowerValues::relUpper },
                 IntensityUnit::PercentFTP },
      std::chrono::seconds{ fileDurationSeconds } });
  return workout;
}

Workouts::Workout makeWattsWithPercentFtpSubWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Watts with %FTP sub", "Nested intensity fixture." };
  Workouts::Workout::setFtp (fileFtp);
  Interval parent{ Intensity{
                       IntensityPair{ fileLowIntensity, fileHighIntensity },
                       IntensityUnit::Watts },
                   std::chrono::seconds{ fileDurationSeconds } };
  parent.addSubInterval (Interval{
      Intensity{ IntensityPair{ PowerValues::relLower, PowerValues::relUpper },
                 IntensityUnit::PercentFTP },
      std::chrono::seconds{ fileDurationSeconds } });
  workout.addInterval (std::move (parent));
  return workout;
}

Workouts::Workout makePowerZoneWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Power zone workout", "Zone intensity fixture." };
  workout.addInterval (
      Interval{ Intensity{ PowerValues::powerZone, IntensityUnit::PowerZone },
                std::chrono::seconds{ fileDurationSeconds } });
  return workout;
}

std::filesystem::path temporaryPath (const QTemporaryDir &directory,
                                     std::string_view fileName)
{
  return std::filesystem::path{ directory.path ().toStdString () } / fileName;
}
} // namespace

/**
 * @brief Registers the editor-owned file integration tests with the shared
 * test registry.
 *
 * Covers new-workout actions and their confirmation prompts, opening and
 * synchronizing a workout, failed opens preserving the current workout, save
 * enablement and dirty tracking on every edit, saving with an existing
 * filename, the save filter matching intensity content, cancellation and save
 * failures, and the unsupported-workout path.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerFileWorkflowTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "file.openSuccessSynchronizesEditor",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto filePath{ temporaryPath (directory, "editor.plan") };
          auto workout{ makeFileWorkout () };
          const auto saved{ workout.saveFile (filePath) };
          checks.requireTrue (saved.has_value (),
                              "integration fixture can be written");

          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "initial workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "initial selection is cleared by open");
          fixture.openFile (QString::fromStdString (filePath.string ()));

          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (filePath.string ()),
                          "open records the selected filename");
          checks.checkEq (fixture.workout ()->getName (),
                          std::string{ "File workflow" },
                          "open installs the parsed workout");
          checks.checkEq (fixture.workout ()->getIntervals ().size (),
                          std::size_t{ 1 }, "open installs the interval");
          checks.checkTrue (fixture.selectedPath ().empty (),
                            "open clears the editor selection");
          checks.checkTrue (fixture.intensityBasis () == IntensityBasis::Power,
                            "open synchronizes the power basis");
          checks.checkEq (fixture.capacitySpinBox ()->value (), fileFtp,
                          "open synchronizes FTP capacity");
          checks.checkEq (fixture.durationUnitBox ()->currentIndex (), 1,
                          "open synchronizes duration units to minutes");
        });

  // The title bar shows the application name alone without a file
  // association and the application name plus the file's base name — the
  // filename without its path — with one; a save-as adopts the new name and
  // New clears the association again.
  registry.add (
      "file.windowTitleFollowsFileAssociation",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto filePath{ temporaryPath (directory, "VO2max.fit") };
          auto workout{ makeFileWorkout () };
          const auto saved{ workout.saveFile (filePath) };
          checks.requireTrue (saved.has_value (),
                              "integration fixture can be written");

          MainWindowFixture fixture;
          checks.checkEq (fixture.window ().windowTitle (),
                          QStringLiteral ("WorkoutEditor"),
                          "title shows the application name alone without a "
                          "file");

          fixture.openFile (QString::fromStdString (filePath.string ()));
          checks.checkEq (fixture.window ().windowTitle (),
                          QStringLiteral ("WorkoutEditor - VO2max.fit"),
                          "title shows the application name plus the file "
                          "base name");

          const auto savedPath{ temporaryPath (directory, "saved.plan") };
          fixture.saveFileAs (savedPath);
          checks.checkEq (fixture.window ().windowTitle (),
                          QStringLiteral ("WorkoutEditor - saved.plan"),
                          "save-as adopts the new base name in the title");

          const auto newResult{
            fixture.startNewWorkout (QDialogButtonBox::Yes),
          };
          checks.checkTrue (newResult.dialogSeen && newResult.clicked,
                            "confirmation dialog is answered");
          checks.checkEq (fixture.window ().windowTitle (),
                          QStringLiteral ("WorkoutEditor"),
                          "New clears the file association from the title");
        });

  registry.add (
      "file.failedOpenPreservesWorkout",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto filePath{ temporaryPath (directory, "malformed.plan") };
          std::ofstream output{ filePath };
          output << "this is not a workout file";
          output.close ();

          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "current workout is loaded");
          const auto originalName{ fixture.workout ()->getName () };
          const auto originalCount{
            fixture.workout ()->getIntervals ().size (),
          };
          const auto originalFileName{ fixture.fileName () };

          const auto result{
            withModalDialogResponder (QDialogButtonBox::Ok,
                                      [&fixture, &filePath]
                                        {
                                          fixture.openFile (
                                              QString::fromStdString (
                                                  filePath.string ()));
                                        }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "malformed-input error dialog is answered");
          checks.checkTrue (result.text.contains ("No token section found."),
                            "open-failure dialog shows the library error "
                            "reason");
          checks.checkEq (fixture.workout ()->getName (), originalName,
                          "failed open preserves the workout name");
          checks.checkEq (fixture.workout ()->getIntervals ().size (),
                          originalCount,
                          "failed open preserves the current intervals");
          checks.checkEq (fixture.fileName (), originalFileName,
                          "failed open preserves the current filename");
        });

  registry.add (
      "file.cancellationAndSaveFailure",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded before save");

          fixture.openFile (std::nullopt);
          fixture.saveFileAs (std::nullopt);
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "cancellation leaves the filename unchanged");

          const auto savePath{ temporaryPath (directory, "saved.plan") };
          fixture.saveFileAs (savePath);
          checks.checkTrue (std::filesystem::exists (savePath),
                            "save creates the selected file");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (savePath.string ()),
                          "successful save records the filename");

          const auto invalidPath{
            temporaryPath (directory, "workout.unsupported"),
          };
          const auto result{
            withModalDialogResponder (QDialogButtonBox::Ok,
                                      [&fixture, &invalidPath]
                                        { fixture.saveFileAs (invalidPath); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "save-failure error dialog is answered");
          checks.checkTrue (result.text.contains ("No valid Workout file "
                                                  "extension"),
                            "save-failure dialog shows the library error "
                            "reason");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (savePath.string ()),
                          "failed save preserves the previous filename");
        });

  // A save target without any file extension is completed with the
  // extension of the selected format: the library derives the format from
  // the extension alone, so the dialog finalizes the name before saving.
  registry.add (
      "file.saveWithoutExtensionAppendsExtension",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded before save");
          const auto extensionlessPath
              = temporaryPath (directory, "MyWorkout");
          const auto expectedPath = temporaryPath (directory, "MyWorkout.fit");

          const auto finalized = fixture.finalizeSaveTarget (
              extensionlessPath, SaveFileFormat::Fit);
          checks.requireTrue (finalized.has_value (),
                              "the completed target is available");
          checks.checkEq (finalized->string (), expectedPath.string (),
                          "the FIT extension is appended to the "
                          "extension-less name");
          fixture.saveFileAs (finalized);
          checks.checkTrue (std::filesystem::exists (expectedPath),
                            "the save writes the completed target");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (expectedPath.string ()),
                          "the save adopts the completed filename");
        });

  // A name that already carries an extension is kept as typed: a valid one
  // saves under it, an unknown one is left for the save to report. Neither
  // is re-confirmed, because the dialog confirmed the name itself.
  registry.add (
      "file.finalizeKeepsExistingExtension",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded");
          bool overwriteAsked{ false };
          fixture.setOverwritePrompt (
              [&overwriteAsked] (const std::filesystem::path &)
                {
                  overwriteAsked = true;
                  return true;
                });

          // The plan target already exists: its extension is kept and the
          // overwrite is not asked about again.
          const auto planPath{ temporaryPath (directory, "kept.plan") };
          std::ofstream output{ planPath };
          output << "existing plan";
          output.close ();
          const auto finalizedPlan
              = fixture.finalizeSaveTarget (planPath, SaveFileFormat::Plan);
          checks.requireTrue (finalizedPlan.has_value (),
                              "the kept target is available");
          checks.checkEq (finalizedPlan->string (), planPath.string (),
                          "an existing extension is kept as typed");
          checks.checkTrue (!overwriteAsked,
                            "an extension-carrying name is not re-confirmed");

          // An unknown extension is kept too: the save reports it.
          const auto unsupportedPath
              = temporaryPath (directory, "kept.unsupported");
          const auto finalizedUnsupported = fixture.finalizeSaveTarget (
              unsupportedPath, SaveFileFormat::Fit);
          checks.requireTrue (finalizedUnsupported.has_value (),
                              "the unknown-extension target is available");
          checks.checkEq (finalizedUnsupported->string (),
                          unsupportedPath.string (),
                          "an unknown extension is kept for the save to "
                          "report");
          checks.checkTrue (!overwriteAsked,
                            "the unknown extension is not re-confirmed "
                            "either");
        });

  // A completed name that collides with an existing file is confirmed
  // before replacing it; declining cancels the save entirely.
  registry.add (
      "file.overwritePromptDeclineCancelsSave",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded before save");
          const auto existingTarget
              = temporaryPath (directory, "MyWorkout.fit");
          std::ofstream output{ existingTarget };
          output << "previous content";
          output.close ();
          bool overwriteAsked{ false };
          fixture.setOverwritePrompt (
              [&overwriteAsked] (const std::filesystem::path &)
                {
                  overwriteAsked = true;
                  return false;
                });

          const auto extensionlessPath
              = temporaryPath (directory, "MyWorkout");
          const auto finalized = fixture.finalizeSaveTarget (
              extensionlessPath, SaveFileFormat::Fit);
          checks.checkTrue (overwriteAsked,
                            "the completed target is confirmed before "
                            "replacing");
          checks.checkTrue (!finalized.has_value (),
                            "declining the overwrite cancels the target");
          fixture.saveFileAs (std::nullopt);
          checks.checkTrue (std::filesystem::exists (existingTarget),
                            "the existing file survives the decline");
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "the decline keeps the file association empty");
        });

  // Accepting the overwrite replaces the existing file: the finalized
  // target saves under it and the filename is adopted.
  registry.add (
      "file.overwritePromptAcceptOverwrites",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded before save");
          const auto existingTarget
              = temporaryPath (directory, "MyWorkout.fit");
          std::ofstream output{ existingTarget };
          output << "previous content";
          output.close ();
          fixture.setOverwritePrompt ([] (const std::filesystem::path &)
                                        { return true; });

          const auto extensionlessPath
              = temporaryPath (directory, "MyWorkout");
          const auto finalized = fixture.finalizeSaveTarget (
              extensionlessPath, SaveFileFormat::Fit);
          checks.requireTrue (finalized.has_value (),
                              "accepting the overwrite yields the target");
          fixture.saveFileAs (finalized);
          checks.checkTrue (std::filesystem::exists (existingTarget),
                            "the accepted overwrite writes the file");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (existingTarget.string ()),
                          "the save adopts the overwritten filename");
        });

  registry.add (
      "file.saveExistingFilename",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout is loaded before direct save");
          const auto filePath{ temporaryPath (directory, "existing.plan") };
          const auto expectedName{
            QString::fromStdString (filePath.string ()),
          };
          fixture.saveFileAs (filePath);
          checks.checkEq (fixture.fileName (), expectedName,
                          "save-as establishes the direct-save filename");

          const auto directResult{
            withModalDialogResponder (QDialogButtonBox::Ok,
                                      [&fixture] { fixture.save (); }),
          };
          checks.checkTrue (!directResult.dialogSeen && !directResult.failed,
                            "direct save succeeds without an error dialog");
          checks.checkTrue (std::filesystem::exists (filePath),
                            "direct save writes the existing filename");

          checks.requireTrue (std::filesystem::remove (filePath),
                              "direct-save fixture file can be replaced");
          checks.requireTrue (std::filesystem::create_directory (filePath),
                              "directory forces a direct-save failure");
          const auto failureResult{
            withModalDialogResponder (QDialogButtonBox::Ok,
                                      [&fixture] { fixture.save (); }),
          };
          checks.checkTrue (failureResult.dialogSeen && failureResult.clicked
                                && !failureResult.failed,
                            "direct-save failure dialog is answered");
          checks.checkEq (fixture.fileName (), expectedName,
                          "direct-save failure preserves the filename");
        });

  registry.add (
      "file.newActionState",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          QAction *newAction = checks.requireNotNull (fixture.newAction (),
                                                      "new action exists");
          checks.checkTrue (!newAction->isEnabled (),
                            "new disabled without input");
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout loaded");
          checks.checkTrue (newAction->isEnabled (), "new enabled with input");

          // Removing the last interval disables the action again.
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected for removal");
          fixture.removeIntervalAction ()->trigger ();
          checks.checkTrue (fixture.workout ()->getIntervals ().empty (),
                            "interval removed");
          checks.checkTrue (!newAction->isEnabled (),
                            "new disabled when empty again");
        });

  registry.add (
      "file.newDeclineKeepsWorkout",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout loaded before new");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected before decline");
          const auto result{ fixture.startNewWorkout (QDialogButtonBox::No) };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "confirmation dialog is answered");
          checks.checkEq (fixture.workout ()->getIntervals ().size (),
                          std::size_t{ 1 }, "decline keeps the intervals");
          checks.checkEq (fixture.selectedPath (),
                          (std::vector<std::size_t>{ 0 }),
                          "decline keeps the selection");
          QAction *newAction = checks.requireNotNull (fixture.newAction (),
                                                      "new action exists");
          checks.checkTrue (newAction->isEnabled (), "new stays enabled");
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "decline leaves no modal dialog behind");
        });

  registry.add (
      "file.newAcceptClearsWorkout",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout loaded before new");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected before accept");
          // Non-default units make the reset observable.
          checks.requireTrue (fixture.selectDurationUnit (false),
                              "seconds mode selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit selected");
          const auto result{ fixture.startNewWorkout (QDialogButtonBox::Yes) };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "confirmation dialog is answered");
          checks.checkTrue (fixture.workout ()->getIntervals ().empty (),
                            "accept clears the intervals");
          checks.checkEq (fixture.workout ()->getName (),
                          std::string{ "My workout" },
                          "name resets to the initial workout");
          checks.checkTrue (fixture.selectedPath ().empty (),
                            "accept clears the selection");
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "accept clears the filename");
          checks.checkEq (fixture.durationUnitBox ()->currentIndex (), 1,
                          "duration unit resets to minutes");
          checks.checkEq (
              fixture.intensityUnitBox ()->currentIndex (),
              intensityUnitIndex (*fixture.intensityUnitBox (),
                                  Workouts::IntensityUnit::PercentFTP),
              "intensity unit resets to percent FTP");
          auto *stack{ fixture.panelStack () };
          checks.checkTrue (stack->currentWidget () == stack->widget (0),
                            "panel stack back on the initial view");
          QAction *newAction = checks.requireNotNull (fixture.newAction (),
                                                      "new action exists");
          checks.checkTrue (!newAction->isEnabled (),
                            "new disabled once empty");
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "accept leaves no modal dialog behind");
        });

  registry.add (
      "file.newOnEmptyWorkoutIsNoOp",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto result{ fixture.startNewWorkout (QDialogButtonBox::Yes) };
          checks.checkTrue (!result.dialogSeen && !result.clicked
                                && !result.failed,
                            "empty workout needs no confirmation");
          checks.checkTrue (fixture.workout ()->getIntervals ().empty (),
                            "empty workout stays empty");
          QAction *newAction = checks.requireNotNull (fixture.newAction (),
                                                      "new action exists");
          checks.checkTrue (!newAction->isEnabled (), "new stays disabled");
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "no-op leaves no modal dialog or timer behind");
        });

  // Save and Save as are enabled exactly when unsaved changes exist on top
  // of something to save: an empty workout stays disabled even for metadata
  // edits, a clean load has nothing to save, and saving clears the state.
  registry.add (
      "file.saveDisabledWithoutUnsavedWork",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          auto *saveAction = checks.requireNotNull (fixture.saveAction (),
                                                    "save action exists");
          auto *saveAsAction = checks.requireNotNull (fixture.saveAsAction (),
                                                      "save-as action exists");
          checks.checkTrue (!saveAction->isEnabled (),
                            "save disabled without data");
          checks.checkTrue (!saveAsAction->isEnabled (),
                            "save-as disabled without data");

          // Metadata alone is not data: the buttons stay disabled.
          fixture.workoutNameEdit ()->setText ("Just a name");
          checks.checkTrue (!saveAction->isEnabled (),
                            "save disabled for a name-only edit without data");
          checks.checkTrue (!saveAsAction->isEnabled (),
                            "save-as disabled for a name-only edit "
                            "without data");

          // A clean load leaves nothing to save.
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "workout loaded");
          checks.checkTrue (!saveAction->isEnabled (),
                            "save disabled after a clean load");
          checks.checkTrue (!saveAsAction->isEnabled (),
                            "save-as disabled after a clean load");

          // Adding an interval is unsaved work.
          auto *addIntervalAction = checks.requireNotNull (
              fixture.addIntervalAction (), "add interval action exists");
          addIntervalAction->trigger ();
          checks.checkTrue (saveAction->isEnabled (),
                            "save enabled after an interval was added");
          checks.checkTrue (saveAsAction->isEnabled (),
                            "save-as enabled after an interval was added");

          // Saving clears the dirty state.
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto savePath{ temporaryPath (directory, "saved.plan") };
          fixture.saveFileAs (savePath);
          checks.checkTrue (std::filesystem::exists (savePath),
                            "save created the file");
          checks.checkTrue (!saveAction->isEnabled (),
                            "save disabled after saving");
          checks.checkTrue (!saveAsAction->isEnabled (),
                            "save-as disabled after saving");
        });

  // Every data mutation marks the workout dirty, and every successful save
  // clears the state again.
  registry.add (
      "file.saveDirtyOnEveryEdit",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto savePath{ temporaryPath (directory, "edited.plan") };

          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoWattWorkout ()).has_value (),
              "two-interval workout loaded");
          auto *saveAction = checks.requireNotNull (fixture.saveAction (),
                                                    "save action exists");
          checks.checkTrue (!saveAction->isEnabled (),
                            "save disabled after a clean load");

          // Each edit re-enables save; saving clears the dirty state again.
          const auto editEnablesSave
              = [&checks, &fixture, saveAction,
                 savePath] (std::string_view description, auto &&edit)
            {
              edit ();
              checks.checkTrue (
                  saveAction->isEnabled (),
                  std::format ("save enabled after {}", description));
              fixture.saveFileAs (savePath);
              checks.checkTrue (!saveAction->isEnabled (),
                                "save cleared the dirty state");
            };

          editEnablesSave (
              "a name edit",
              [&fixture] { fixture.workoutNameEdit ()->setText ("Renamed"); });
          editEnablesSave (
              "a notes edit", [&fixture]
                { fixture.workoutNotesEdit ()->setPlainText ("New notes."); });
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected for editing");
          editEnablesSave ("an intensity edit",
                           [&fixture]
                             {
                               fixture.intensityValueLow ()->setValue (
                                   editedIntensityPercentFtp);
                             });
          editEnablesSave ("a duration edit",
                           [&fixture]
                             {
                               fixture.durationValue ()->setValue (
                                   editedDurationMinutes);
                             });
          editEnablesSave ("a sub-interval added", [&fixture]
                             { fixture.addSubIntervalButton ()->click (); });
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent selected for sub-interval removal");
          editEnablesSave ("a sub-interval removed",
                           [&fixture, &checks]
                             {
                               auto *removeButton{
                                 fixture.subIntervalPanelRemoveButton (0),
                               };
                               checks.requireNotNull (
                                   removeButton,
                                   "sub-interval panel remove button exists");
                               removeButton->click ();
                             });
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected for a repeat");
          editEnablesSave ("a repeat added", [&fixture]
                             { fixture.addRepeatButton ()->click (); });
          editEnablesSave ("a repeat removed",
                           [&fixture, &checks]
                             {
                               auto *removeButton{
                                 fixture.repeatPanelRemoveButton (0),
                               };
                               checks.requireNotNull (
                                   removeButton,
                                   "repeat panel remove button exists");
                               removeButton->click ();
                             });
          editEnablesSave (
              "a capacity edit", [&fixture]
                { fixture.capacitySpinBox ()->setValue (editedFtpWatts); });
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval selected for removal");
          editEnablesSave ("an interval removed", [&fixture]
                             { fixture.removeIntervalAction ()->trigger (); });
          checks.checkEq (fixture.workout ()->getIntervals ().size (),
                          std::size_t{ 1 },
                          "one interval remains after the removal");
        });

  // The save dialog offers one filter per format the workout can be written
  // to: FIT and PLAN carry every intensity kind; ERG stores absolute watts
  // and MRC stores %FTP values, so heart-rate, power-zone and mixed content
  // are limited to FIT and PLAN. Sub-intervals count towards the content.
  registry.add (
      "file.saveFilterMatchesIntensityContent",
      [] (testing::FailureCollector &checks)
        {
          constexpr auto fitPlan = QStringLiteral ("FIT files (*.fit);;"
                                                   "PLAN files (*.plan)");

          MainWindowFixture fixture;

          // Absolute watts: FIT, PLAN and ERG are offered; MRC needs %FTP.
          checks.requireTrue (
              fixture.loadWorkout (makeFileWorkout ()).has_value (),
              "watts workout loaded");
          checks.checkEq (fixture.saveFileFilter (),
                          QStringLiteral ("FIT files (*.fit);;"
                                          "PLAN files (*.plan);;"
                                          "ERG files (*.erg)"),
                          "watts workout offers ERG but not MRC");

          // %FTP only: ERG needs absolute watts and is withheld; MRC is
          // offered.
          checks.requireTrue (
              fixture.loadWorkout (makePercentFtpWorkout ()).has_value (),
              "percent-FTP workout loaded");
          checks.checkEq (fixture.saveFileFilter (),
                          QStringLiteral ("FIT files (*.fit);;"
                                          "PLAN files (*.plan);;"
                                          "MRC files (*.mrc)"),
                          "percent-FTP workout offers MRC but not ERG");

          // Mixed power kinds: neither ERG nor MRC can represent both.
          checks.requireTrue (
              fixture.loadWorkout (makeMixedPowerWorkout ()).has_value (),
              "mixed power workout loaded");
          checks.checkEq (fixture.saveFileFilter (), fitPlan,
                          "mixed power workout offers only FIT and PLAN");

          // A %FTP sub-interval rules ERG out even under a watts parent:
          // the analysis reaches sub-intervals at any depth.
          checks.requireTrue (
              fixture.loadWorkout (makeWattsWithPercentFtpSubWorkout ())
                  .has_value (),
              "watts workout with %FTP sub loaded");
          checks.checkEq (fixture.saveFileFilter (), fitPlan,
                          "nested %FTP rules ERG out");

          // Power zones: only FIT and PLAN carry zones.
          checks.requireTrue (
              fixture.loadWorkout (makePowerZoneWorkout ()).has_value (),
              "power-zone workout loaded");
          checks.checkEq (fixture.saveFileFilter (), fitPlan,
                          "power-zone workout offers only FIT and PLAN");

          // Heart rate: neither ERG nor MRC is a heart-rate format.
          checks.requireTrue (
              fixture.loadWorkout (makeHeartRateWorkout ()).has_value (),
              "heart-rate workout loaded");
          checks.checkEq (fixture.saveFileFilter (), fitPlan,
                          "heart-rate workout offers only FIT and PLAN");

          // An empty workout carries no intensity content: every format is
          // offered.
          checks.requireTrue (
              fixture.loadWorkout (Workouts::Workout{ "Empty workout", "" })
                  .has_value (),
              "empty workout loaded");
          checks.checkEq (fixture.saveFileFilter (),
                          QStringLiteral ("FIT files (*.fit);;"
                                          "PLAN files (*.plan);;"
                                          "ERG files (*.erg);;"
                                          "MRC files (*.mrc)"),
                          "empty workout offers every format");
        });
}
