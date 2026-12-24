export module workout_type_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;

/** Registers workout-basis confirmation tests using the shared fixture. */
export void registerWorkoutTypeTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "mainwindow.workoutTypeConfirmation",
      [] (testing::FailureCollector &checks)
        {
          // Declining preserves the workout and its selection.
          {
            MainWindowFixture fixture;
            checks.requireTrue (
                fixture.loadWorkout (makePowerWorkout ()).has_value (),
                "fixture workout is adopted");
            checks.requireTrue (fixture.selectInterval ({ 0 }),
                                "interval selected before decline");
            const auto result
                = fixture.switchWorkoutType (QDialogButtonBox::No);
            checks.checkTrue (result.dialogSeen && result.clicked
                                  && !result.failed,
                              "decline dialog is answered deterministically");
            checks.checkEq (fixture.workoutTypeBox ()->currentIndex (), 0,
                            "decline reverts the type combo");
            checks.checkEq (fixture.workout ()->getIntervals ().size (),
                            std::size_t{ 3 }, "decline keeps the intervals");
            checks.checkEq (fixture.selectedPath (),
                            (std::vector<std::size_t>{ 0 }),
                            "decline keeps the selection");
          }
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "decline leaves no modal dialog or timer behind");

          // Accepting erases the intervals and clears the selection.
          {
            MainWindowFixture fixture;
            checks.requireTrue (
                fixture.loadWorkout (makePowerWorkout ()).has_value (),
                "fixture workout is adopted");
            checks.requireTrue (fixture.selectInterval ({ 0 }),
                                "interval selected before accept");
            const auto result
                = fixture.switchWorkoutType (QDialogButtonBox::Yes);
            checks.checkTrue (result.dialogSeen && result.clicked
                                  && !result.failed,
                              "accept dialog is answered deterministically");
            checks.checkEq (fixture.workoutTypeBox ()->currentIndex (), 1,
                            "accept switches the type combo");
            checks.checkEq (fixture.workout ()->getIntervals ().size (),
                            std::size_t{ 0 }, "accept erases the intervals");
            checks.checkTrue (fixture.selectedPath ().empty (),
                              "accept clears the selection");
          }
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "accept leaves no modal dialog or timer behind");

          // An empty workout switches without opening a dialog.
          {
            MainWindowFixture fixture;
            const auto result
                = fixture.switchWorkoutType (QDialogButtonBox::Yes);
            checks.checkTrue (!result.dialogSeen && !result.clicked
                                  && !result.failed,
                              "empty workout needs no confirmation");
            checks.checkEq (fixture.workoutTypeBox ()->currentIndex (), 1,
                            "empty workout switches the type combo");
          }
          QCoreApplication::processEvents ();
          checks.checkTrue (QApplication::activeModalWidget () == nullptr,
                            "no-dialog case leaves no pending timer effect");
        });
}
