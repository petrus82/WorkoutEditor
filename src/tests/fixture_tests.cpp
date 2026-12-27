module fixture_tests;

import std;
import testregistry;
import ui_test_fixtures;
import workoutlib;

namespace
{
constexpr Workouts::PowerType changedFtp{ 250 };
constexpr Workouts::HrType changedMaxHeartRate{ 123 };
constexpr std::size_t invalidIntervalRow{ 99 };
}

/**
 * @brief Registers the fixture test suite with the shared test registry.
 *
 * Registers "fixture.globalStateRestoration", which verifies that a
 * MainWindowFixture can change the training data's FTP and max heart rate and
 * that both values are restored once the fixture is destroyed. Also registers
 * "fixture.validatedSelectionAndUnits", which verifies that the fixture adopts
 * a power workout, selects and validates interval paths, and selects the
 * intensity and duration units while rejecting unavailable choices.
 *
 * @post Both tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerFixtureTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "fixture.globalStateRestoration",
      [] (testing::FailureCollector &checks)
        {
          const auto originalFtp{
            Workouts::TrainingData::instance ().getFtp (),
          };
          const auto originalMaxHeartRate
              = Workouts::TrainingData::instance ().getMaxHeartRate ();
          {
            MainWindowFixture fixture;
            Workouts::Workout::setFtp (changedFtp);
            Workouts::Workout::setMaxHeartRate (changedMaxHeartRate);
            checks.checkEq (Workouts::TrainingData::instance ().getFtp (),
                            changedFtp, "fixture can change FTP");
            checks.checkEq (
                Workouts::TrainingData::instance ().getMaxHeartRate (),
                changedMaxHeartRate, "fixture can change max heart rate");
          }
          checks.checkEq (Workouts::TrainingData::instance ().getFtp (),
                          originalFtp,
                          "FTP is restored after fixture destruction");
          checks.checkEq (
              Workouts::TrainingData::instance ().getMaxHeartRate (),
              originalMaxHeartRate,
              "max heart rate is restored after fixture destruction");
        });

  registry.add (
      "fixture.validatedSelectionAndUnits",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "fixture workout is adopted");
          checks.requireTrue (fixture.selectInterval ({ 0, 0 }),
                              "nested interval path selects");
          checks.checkEq (fixture.selectedPath (),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "selected path is preserved");
          checks.checkTrue (!fixture.selectInterval ({ invalidIntervalRow }),
                            "invalid interval path is rejected");
          checks.requireTrue (fixture.selectIntensityUnit (
                                  Workouts::IntensityUnit::PercentFTP),
                              "available intensity unit is selected");
          checks.checkTrue (!fixture.selectIntensityUnit (
                                Workouts::IntensityUnit::HeartRateBPM),
                            "unavailable intensity unit is rejected");
          checks.requireTrue (fixture.selectDurationUnit (true),
                              "minutes duration unit is selected");
          checks.checkEq (fixture.durationUnitBox ()->currentIndex (), 1,
                          "duration combo shows the requested item");
        });
}