export module file_workflow_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import workoutcommon;
import workoutlib;
import interval;

namespace
{
constexpr Workouts::PowerType fileFtp{ 200 };
constexpr Workouts::PowerType fileLowIntensity{ 100 };
constexpr Workouts::PowerType fileHighIntensity{ 200 };
constexpr int fileDurationSeconds{ 60 };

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

std::filesystem::path temporaryPath (const QTemporaryDir &directory,
                                     std::string_view fileName)
{
  return std::filesystem::path{ directory.path ().toStdString () } / fileName;
}
} // namespace

/** Registers editor-owned file integration tests. */
export void registerFileWorkflowTests ()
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
          fixture.saveFileAs (QString::fromStdString (savePath.string ()));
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
                                        {
                                          fixture.saveFileAs (
                                              QString::fromStdString (
                                                  invalidPath.string ()));
                                        }),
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
          fixture.saveFileAs (expectedName);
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
}
