module low_high_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import mainwindow;
import workoutview;
import workoutcommon;
import workoutlib;
import interval;
import color;

namespace
{
using namespace Workouts;

// View geometry shared with the other UI view tests.
constexpr int testViewWidth{ 800 };
constexpr int testViewHeight{ 600 };
// Window geometry for the scroll-area layout test: wide enough to show the
// splitter, with the sub-interval stack capped well below its height.
constexpr int testWindowWidth{ 1200 };
constexpr int testWindowHeight{ 800 };
// The sub-interval fixture starts with one sub-interval; the scroll test adds
// overflowSubIntervalCount more so the stack overflows the scroll area's cap.
constexpr int overflowSubIntervalCount{ 5 };
constexpr int stackedSubIntervalCount{ 6 };
constexpr double plotMaxPower{ 300.0 };
// 10 minutes keep the 60 s fixture interval a tenth of the plot width, so
// pixel samples land well inside its rectangles.
constexpr double plotMaxDuration{ 10.0 };

// Sample position: the middle of the 60 s interval.
constexpr double sampleMinute{ 0.5 };
// Position past the interval's end: every click there misses.
constexpr double missMinute{ 5.0 };

// Fixture wattage values at FTP 200 W (PowerValues::ftp): 100 W is 50 %FTP
// and lies in power zone 1, 200 W is 100 %FTP.
constexpr int displayedPercentFtpLow{ 50 };
constexpr int displayedPercentFtpHigh{ 100 };

// Power-zone band geometry at FTP 200 W: the pwZone upper bounds in watts.
// P2 spans (54, 75] %FTP = (108, 150] W, P3 (150, 180] W, P4 (180, 210] W,
// P5 (210, 240] W. A P2..P5 pair reaches from P2's lower bound (55 %FTP =
// 110 W) to P5's upper bound (120 %FTP = 240 W).
constexpr double bandLowWatts{ 110.0 };
constexpr double bandHighWatts{ 240.0 };
constexpr double zone2UpperWatts{ 150.0 };
constexpr double zone3UpperWatts{ 180.0 };
constexpr double zone4UpperWatts{ 210.0 };
constexpr double zone5UpperWatts{ 240.0 };

// Band sample watts: the middle of each zone segment inside the band.
constexpr double zone2SampleWatts{ 130.0 };
constexpr double zone3SampleWatts{ 165.0 };
constexpr double zone4SampleWatts{ 195.0 };
constexpr double zone5SampleWatts{ 225.0 };
constexpr double baseSampleWatts{ 50.0 };
// The watt grid lines run every power step (50 W); the above-band sample
// sits between two of them so only the background shows through.
constexpr double aboveBandSampleWatts{ 155.0 };

// The cross-zone pair spans power zones 2 and 5.
constexpr std::uint16_t zonePairLow{ 2 };
constexpr std::uint16_t zonePairHigh{ 5 };

// The band's rendering alpha and the color-comparison tolerance: Qt blends
// with integer math, so rendered channels may drift by a step or two.
constexpr int bandAlpha{ 128 };
constexpr int channelScale{ 255 };
constexpr int colorTolerance{ 2 };

// Spinbox edit values for the coupling tests; the populated pair displays
// 50/100 %FTP, so these cross the invariant in both directions.
constexpr int raisedLowValue{ 120 };
constexpr int loweredLowValue{ 60 };
constexpr int loweredHighValue{ 40 };
constexpr int raisedHighValue{ 150 };
// Low value below the collapsed 50 %FTP pair: keeps the pair differing
// without the low-above-high coupling raising the high value with it.
constexpr int refoldedLowValue{ 40 };

// A new sub-interval panel defaults to the standard intensity in both
// spinboxes (the window's defaultIntensity is private to it).
constexpr int subInputDefaultIntensity{ 100 };
// Coupling edit values for the sub-interval panel: the default pair holds
// 100 in both spinboxes, so these cross the invariant in both directions.
constexpr int raisedSubLowValue{ 120 };
constexpr int loweredSubHighValue{ 40 };
// Edit value for the top-level spinboxes while a sub-interval is selected:
// the parent pair holds 100-200 W, so 150 W stays below the high target and
// does not trigger the low-above-high coupling.
constexpr int editedTopLowValue{ 150 };

// Duration of every fixture interval.
constexpr int fixtureDurationSeconds{ 60 };

// The active sub-interval edit raises its high target from subAbsUpper
// (210 W) to 240 W: the band grows into power zone 5 (210-240 W at
// FTP 200 W).
constexpr int raisedSubBandHighWatts{ 240 };
// Sample position inside the sub-interval's column: the parent occupies the
// first minute of the plot, the sub-interval the second.
constexpr double subSampleMinute{ 1.5 };
// Above the raised band's high target (240 W) but between the 50 W grid
// lines: only the background shows through.
constexpr double aboveRaisedBandSampleWatts{ 260.0 };

// Sends a left click at the given minute/watts position into the plot.
void clickAtPosition (WorkoutView &view, double minute, double watts)
{
  const QPointF position{ view.getX (minute), view.getY (watts) };
  QMouseEvent event{
    QEvent::MouseButtonPress, position,       position,
    Qt::LeftButton,           Qt::LeftButton, Qt::NoModifier,
  };
  QApplication::sendEvent (&view, &event);
}

// The color a fully opaque foreground blends into the plot's white
// background at the given alpha: src * coverage + white * (1 - coverage).
QColor blendedOverWhite (const QColor &color, int alpha)
{
  const double coverage{ static_cast<double> (alpha) / channelScale };
  const auto channel = [coverage] (int value)
    {
      return static_cast<int> (std::lround (
          (value * coverage) + (channelScale * (1.0 - coverage))));
    };
  return QColor{ channel (color.red ()), channel (color.green ()),
                 channel (color.blue ()), channelScale };
}

// Whether a rendered color matches the expected color within the tolerance.
bool colorMatches (const QColor &actual, const QColor &expected)
{
  return std::abs (actual.red () - expected.red ()) <= colorTolerance
         && std::abs (actual.green () - expected.green ()) <= colorTolerance
         && std::abs (actual.blue () - expected.blue ()) <= colorTolerance;
}

std::filesystem::path temporaryPath (const QTemporaryDir &directory,
                                     std::string_view fileName)
{
  return std::filesystem::path{ directory.path ().toStdString () } / fileName;
}

// A single 60 s watts interval with differing low and high targets
// (100-200 W at FTP 200 W).
Workouts::Workout makeWattPairWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Watt pair", "Low/high target fixture." };
  Workout::setFtp (PowerValues::ftp);
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ PowerValues::absLower, PowerValues::absUpper },
                 IntensityUnit::Watts },
      std::chrono::seconds{ fixtureDurationSeconds } });
  return workout;
}

// A single 60 s watts interval (100-200 W at FTP 200 W) carrying one
// sub-interval (110-210 W, 30 s), for the sub-interval selection tests.
Workouts::Workout makeWattPairWithSubWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Watt pair with sub", "Low/high sub-interval fixture." };
  Workout::setFtp (PowerValues::ftp);
  Interval interval{ Intensity{ IntensityPair{ PowerValues::absLower,
                                               PowerValues::absUpper },
                                IntensityUnit::Watts },
                     std::chrono::seconds{ fixtureDurationSeconds } };
  interval.addSubInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                          PowerValues::subAbsUpper },
                           IntensityUnit::Watts },
                std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
  workout.addInterval (std::move (interval));
  return workout;
}

// The dynamic property the selected sub-interval frame carries; the panel
// styles it through the matching stylesheet selector.
constexpr std::string_view subFrameSelectedProperty{ "selected" };

// Whether the sub-interval frame at @p index carries the selected highlight.
bool frameIsHighlighted (MainWindowFixture &fixture, std::size_t index)
{
  const auto *frame{ fixture.subIntervalPanelFrame (index) };
  return frame != nullptr
         && frame->property (subFrameSelectedProperty.data ()).toBool ();
}

// The grid index of the layout item carrying @p widget; -1 when the widget is
// not laid out in the grid. getItemPosition resolves the row/column/span from
// that index.
int gridItemIndex (QGridLayout &grid, QWidget &widget)
{
  for (int index{ 0 }; index < grid.count (); ++index)
    {
      if (grid.itemAt (index)->widget () == &widget)
        {
          return index;
        }
    }
  return -1;
}

// A single 60 s watts interval with equal targets (100 W).
Workouts::Workout makeEqualWattWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Equal watts", "No-difference fixture." };
  Workout::setFtp (PowerValues::ftp);
  workout.addInterval (Interval{
      Intensity{ IntensityPair{ PowerValues::absLower, PowerValues::absLower },
                 IntensityUnit::Watts },
      std::chrono::seconds{ fixtureDurationSeconds } });
  return workout;
}

// A single 60 s power-zone interval whose targets span zones 2 and 5, so the
// band crosses four power zones at FTP 200 W.
Workouts::Workout makeCrossZoneWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Cross zone", "Zone-spanning fixture." };
  Workout::setFtp (PowerValues::ftp);
  workout.addInterval (
      Interval{ Intensity{ IntensityPair{ zonePairLow, zonePairHigh },
                           IntensityUnit::PowerZone },
                std::chrono::seconds{ fixtureDurationSeconds } });
  return workout;
}

/**
 * @brief Registers the intensity editing tests: the population of both
 *        targets on selection, the high-never-below-low coupling on both
 *        spinboxes, and the differing-targets flag.
 *
 * @param registry The registry the tests are added to.
 */
void registerIntensityEditingTests (testing::Registry &registry)
{
  registry.add (
      "lowHigh.populateShowsBothTargetsAndSetsFlag",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "adoption clears the differing-targets flag");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          auto *highSpin = checks.requireNotNull (
              fixture.intensityValueHigh (), "high target spinbox exists");
          checks.checkEq (lowSpin->value (), displayedPercentFtpLow,
                          "low shows 100 W as 50 %FTP");
          checks.checkEq (highSpin->value (), displayedPercentFtpHigh,
                          "high shows 200 W as 100 %FTP");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "differing targets set the flag");
        });

  registry.add (
      "lowHigh.lowEditRaisesHighAndClearsFlag",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          auto *highSpin = checks.requireNotNull (
              fixture.intensityValueHigh (), "high target spinbox exists");
          // Raising the low value above the high value raises the high value
          // with it: the high target never falls below the low one.
          lowSpin->setValue (raisedLowValue);
          checks.checkEq (highSpin->value (), raisedLowValue,
                          "high follows the raised low value");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "equal targets clear the flag");

          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              raisedLowValue, "low target is stored");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              raisedLowValue, "high target follows in the model");
        });

  registry.add (
      "lowHigh.lowEditBelowHighKeepsHighAndSetsFlag",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          auto *highSpin = checks.requireNotNull (
              fixture.intensityValueHigh (), "high target spinbox exists");
          // A low value below the high value keeps both: they differ.
          lowSpin->setValue (loweredLowValue);
          checks.checkEq (highSpin->value (), displayedPercentFtpHigh,
                          "high value is kept");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "differing targets set the flag");

          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              loweredLowValue, "low target is stored");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              displayedPercentFtpHigh, "high target is kept");
        });

  registry.add (
      "lowHigh.highEditLowersLowAndClearsFlag",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          auto *highSpin = checks.requireNotNull (
              fixture.intensityValueHigh (), "high target spinbox exists");
          // Lowering the high value below the low value lowers the low value
          // with it: the high target never falls below the low one.
          highSpin->setValue (loweredHighValue);
          checks.checkEq (lowSpin->value (), loweredHighValue,
                          "low follows the lowered high value");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "equal targets clear the flag");

          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              loweredHighValue, "low target follows in the model");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              loweredHighValue, "high target is stored");
        });

  registry.add (
      "lowHigh.highEditAboveLowKeepsLowAndSetsFlag",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          auto *highSpin = checks.requireNotNull (
              fixture.intensityValueHigh (), "high target spinbox exists");
          // A high value above the low value keeps both: they differ.
          highSpin->setValue (raisedHighValue);
          checks.checkEq (lowSpin->value (), displayedPercentFtpLow,
                          "low value is kept");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "differing targets set the flag");

          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              displayedPercentFtpLow, "low target is kept");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              raisedHighValue, "high target is stored");
        });
}

/**
 * @brief Registers the sub-interval panel tests: the panel created on add with
its default targets, the edit write-back and the high-never-below-low coupling,
the unit conversion of both targets, and the reset on a basis change.
 *
 * @param registry The registry the tests are added to.
 */
void registerSubIntervalPanelTests (testing::Registry &registry)
{
  // Clicking Add appends a sub-interval with the default targets and duration
  // and shows its editable panel; before any sub-interval the group holds no
  // panels and only the Add button is visible.
  registry.add (
      "lowHigh.addSubIntervalCreatesPanelWithDefaults",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          checks.checkEq (fixture.subIntervalPanelCount (), 0,
                          "no sub-interval panels before adding");

          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          checks.checkEq (fixture.subIntervalPanelCount (), 1,
                          "the added sub-interval shows one panel");

          const auto *subInterval{ fixture.interval ({ 0, 0 }) };
          checks.requireTrue (subInterval != nullptr,
                              "the added sub-interval exists");
          checks.checkEq (subInterval->getIntensity ().getType (),
                          Workouts::IntensityUnit::Watts,
                          "the sub-interval stores the current unit");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::Low),
              subInputDefaultIntensity, "the low target defaults");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::High),
              subInputDefaultIntensity, "the high target defaults");
          checks.checkEq (subInterval->getDuration ().count (),
                          fixtureDurationSeconds,
                          "the duration defaults to one minute");

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          checks.checkEq (lowSpin->value (), subInputDefaultIntensity,
                          "the panel's low target shows the default");
          checks.checkEq (highSpin->value (), subInputDefaultIntensity,
                          "the panel's high target shows the default");
        });

  // Editing a sub-interval panel's target spinboxes writes both targets to
  // that sub-interval in the current unit.
  registry.add (
      "lowHigh.subIntervalPanelEditUpdatesSubIntervalsData",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          // Set the low first so the coupling keeps the pair ordered whatever
          // the panel held before.
          lowSpin->setValue (PowerValues::subAbsLower);
          highSpin->setValue (PowerValues::subAbsUpper);

          const auto *subInterval{ fixture.interval ({ 0, 0 }) };
          checks.requireTrue (subInterval != nullptr,
                              "the sub-interval exists");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::Low),
              PowerValues::subAbsLower, "the low target is stored");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::subAbsUpper, "the high target is stored");
        });

  // Raising a sub-interval panel's low value above its high value raises the
  // high value with it: the high target never falls below the low one.
  registry.add (
      "lowHigh.subIntervalPanelLowRaisesHigh",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          checks.checkEq (lowSpin->value (), subInputDefaultIntensity,
                          "the low target defaults to the standard intensity");
          checks.checkEq (
              highSpin->value (), subInputDefaultIntensity,
              "the high target defaults to the standard intensity");
          // Raising the low value above the high value raises the high value
          // with it: the high target never falls below the low one.
          lowSpin->setValue (raisedSubLowValue);
          checks.checkEq (highSpin->value (), raisedSubLowValue,
                          "the high value follows the raised low value");
          checks.checkEq (lowSpin->value (), raisedSubLowValue,
                          "the low value is kept");
        });

  // Lowering a sub-interval panel's high value below its low value lowers the
  // low value with it: the high target never falls below the low one.
  registry.add (
      "lowHigh.subIntervalPanelHighLowersLow",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          // Lowering the high value below the low value lowers the low value
          // with it: the high target never falls below the low one.
          highSpin->setValue (loweredSubHighValue);
          checks.checkEq (lowSpin->value (), loweredSubHighValue,
                          "the low value follows the lowered high value");
          checks.checkEq (highSpin->value (), loweredSubHighValue,
                          "the high value is kept");
        });

  // Switching the intensity unit re-displays the sub-interval panel's targets
  // converted through the workoutlib getters.
  registry.add (
      "lowHigh.subIntervalPanelUnitConversionConvertsBothTargets",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          // The low value is set first: the coupling then keeps the pair
          // ordered whatever the panel held before.
          lowSpin->setValue (PowerValues::absLower);
          highSpin->setValue (PowerValues::absUpper);

          // Switching to %FTP re-displays both targets through the workoutlib
          // getters: 100 W -> 50 %FTP and 200 W -> 100 %FTP.
          checks.requireTrue (fixture.selectIntensityUnit (
                                  Workouts::IntensityUnit::PercentFTP),
                              "%FTP unit is selected");
          checks.checkEq (fixture.subIntervalPanelLow (0)->value (),
                          displayedPercentFtpLow,
                          "the low target converts to %FTP");
          checks.checkEq (fixture.subIntervalPanelHigh (0)->value (),
                          displayedPercentFtpHigh,
                          "the high target converts to %FTP");
        });

  // Switching the intensity basis erases the workout's intervals, so the
  // sub-interval panels are cleared along with them.
  registry.add (
      "lowHigh.subIntervalPanelClearedOnWorkoutTypeChange",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();
          checks.checkEq (fixture.subIntervalPanelCount (), 1,
                          "the sub-interval panel exists before the switch");

          // The basis switch erases the intervals; the panels go with them.
          const auto result{
            fixture.switchWorkoutType (QDialogButtonBox::Yes),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the basis change is confirmed");
          checks.checkEq (fixture.subIntervalPanelCount (), 0,
                          "the sub-interval panels are cleared");
        });
}

/**
 * @brief Registers the view's zone-split low-to-high band tests: segment
calculation, per-zone translucent rendering across power zones, absence for
equal targets, the hit area, and the band growing with an edited sub-interval's
high value.
 *
 * @param registry The registry the tests are added to.
 */
void registerBandRenderingTests (testing::Registry &registry)
{
  registry.add (
      "lowHigh.bandSegmentsSplitAcrossPowerZones",
      [] (testing::FailureCollector &checks)
        {
          const double ftp = static_cast<double> (PowerValues::ftp);
          // A P2..P5 band at FTP 200 W splits into the four crossed zones.
          const std::vector<IntensityBandSegment> segments
              = WorkoutViewTests::testIntensityBandSegments (
                  bandLowWatts, bandHighWatts, ftp);
          checks.requireEq (segments.size (), std::size_t{ 4 },
                            "the band splits into four zone segments");
          const std::array<Workouts::PWZ, 4> expectedZones{
            Workouts::PWZ::P2,
            Workouts::PWZ::P3,
            Workouts::PWZ::P4,
            Workouts::PWZ::P5,
          };
          const std::array<double, 4> expectedLowerBounds{
            bandLowWatts,
            zone2UpperWatts,
            zone3UpperWatts,
            zone4UpperWatts,
          };
          const std::array<double, 4> expectedUpperBounds{
            zone2UpperWatts,
            zone3UpperWatts,
            zone4UpperWatts,
            zone5UpperWatts,
          };
          for (std::size_t index{ 0 }; index < segments.size (); ++index)
            {
              checks.checkEq (std::to_underlying (segments.at (index).zone),
                              std::to_underlying (expectedZones.at (index)),
                              "segment zone");
              checks.checkTrue (nearlyEqual (segments.at (index).fromWatts,
                                             expectedLowerBounds.at (index)),
                                "segment lower bound");
              checks.checkTrue (nearlyEqual (segments.at (index).toWatts,
                                             expectedUpperBounds.at (index)),
                                "segment upper bound");
            }

          // A band inside a single zone stays one segment.
          const std::vector<IntensityBandSegment> singleZone
              = WorkoutViewTests::testIntensityBandSegments (
                  bandLowWatts, zone2UpperWatts, ftp);
          checks.requireEq (singleZone.size (), std::size_t{ 1 },
                            "a within-zone band is one segment");
          checks.checkEq (std::to_underlying (singleZone.at (0).zone),
                          std::to_underlying (Workouts::PWZ::P2),
                          "the segment is zone 2");
          checks.checkTrue (
              nearlyEqual (singleZone.at (0).fromWatts, bandLowWatts),
              "segment starts at the band's lower bound");
          checks.checkTrue (
              nearlyEqual (singleZone.at (0).toWatts, zone2UpperWatts),
              "segment ends at the band's upper bound");

          // Swapped bounds order the band the same way: the reversed call is
          // deliberate, proving the band bounds are ordered internally.
          const std::vector<IntensityBandSegment> swapped
              // NOLINTNEXTLINE(readability-suspicious-call-argument)
              = WorkoutViewTests::testIntensityBandSegments (
                  bandHighWatts, bandLowWatts, ftp);
          checks.checkEq (swapped.size (), std::size_t{ 4 },
                          "swapped bounds split the same way");

          // Without an FTP the band cannot be placed in watts.
          const std::vector<IntensityBandSegment> withoutFtp
              = WorkoutViewTests::testIntensityBandSegments (
                  bandLowWatts, bandHighWatts, 0.0);
          checks.checkTrue (withoutFtp.empty (), "no segments without an FTP");
        });

  registry.add (
      "lowHigh.crossZoneBandRendersZoneColors",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeCrossZoneWorkout ()).has_value (),
              "cross-zone workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          auto *view{ fixture.workoutView () };
          checks.requireTrue (view != nullptr, "view exists");
          view->resize (testViewWidth, testViewHeight);
          view->setMaxPower (plotMaxPower);
          view->setMaxDuration (plotMaxDuration);
          // Rendering a hidden widget activates the window layout, which
          // resizes the view to the layout's size; settle that first so the
          // image and the view's geometry agree when pixels are sampled.
          QImage settleImage{ view->size (), QImage::Format_ARGB32 };
          view->render (&settleImage);
          QImage image{ view->size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view->render (&image);

          const double sampleX{ view->getX (sampleMinute) };
          const auto sample = [&image, view, sampleX] (double watts)
            {
              return image.pixelColor (
                  QPoint{ qRound (sampleX), qRound (view->getY (watts)) });
            };

          // Below the band's lower bound the base rectangle keeps its solid
          // zone color.
          const QColor baseColor{ sample (baseSampleWatts) };
          checks.checkEq (baseColor,
                          Colors::defaultZoneColor (Workouts::PWZ::P2),
                          "the base below the band is the solid zone color");

          // The band between the targets renders each crossed zone in that
          // zone's color, translucent over the background.
          const QColor zone2Color{ sample (zone2SampleWatts) };
          const QColor zone3Color{ sample (zone3SampleWatts) };
          const QColor zone4Color{ sample (zone4SampleWatts) };
          const QColor zone5Color{ sample (zone5SampleWatts) };
          checks.checkTrue (
              colorMatches (zone2Color,
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P2),
                                bandAlpha)),
              "the zone 2 band segment shows zone 2's color");
          checks.checkTrue (
              colorMatches (zone3Color,
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P3),
                                bandAlpha)),
              "the zone 3 band segment shows zone 3's color");
          checks.checkTrue (
              colorMatches (zone4Color,
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P4),
                                bandAlpha)),
              "the zone 4 band segment shows zone 4's color");
          checks.checkTrue (
              colorMatches (zone5Color,
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P5),
                                bandAlpha)),
              "the zone 5 band segment shows zone 5's color");

          // The crossed zones demand different colors: every band segment
          // differs from its neighbours and from the solid base.
          checks.checkTrue (zone2Color != zone3Color
                                && zone3Color != zone4Color
                                && zone4Color != zone5Color,
                            "adjacent band segments differ");
          checks.checkTrue (zone2Color != baseColor,
                            "the band differs in transparency from the base");
        });

  registry.add (
      "lowHigh.noBandWhenTargetsEqual",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeEqualWattWorkout ()).has_value (),
              "equal-target workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "equal targets keep the flag clear");

          auto *view{ fixture.workoutView () };
          checks.requireTrue (view != nullptr, "view exists");
          view->resize (testViewWidth, testViewHeight);
          view->setMaxPower (plotMaxPower);
          view->setMaxDuration (plotMaxDuration);
          // Rendering a hidden widget activates the window layout, which
          // resizes the view to the layout's size; settle that first so the
          // image and the view's geometry agree when pixels are sampled.
          QImage settleImage{ view->size (), QImage::Format_ARGB32 };
          view->render (&settleImage);
          QImage image{ view->size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view->render (&image);

          const double sampleX{ view->getX (sampleMinute) };
          const auto sample = [&image, view, sampleX] (double watts)
            {
              return image.pixelColor (
                  QPoint{ qRound (sampleX), qRound (view->getY (watts)) });
            };
          // Nothing is drawn above the single target: no band.
          checks.checkEq (sample (aboveBandSampleWatts), QColor (Qt::white),
                          "no band above an equal target");
          // The base rectangle below the target keeps the zone color.
          checks.checkEq (sample (baseSampleWatts),
                          Colors::defaultZoneColor (Workouts::PWZ::P1),
                          "the base keeps the solid zone color");
        });

  registry.add (
      "lowHigh.bandIsPartOfTheHitArea",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeCrossZoneWorkout ()).has_value (),
              "cross-zone workout is loaded");

          auto *view{ fixture.workoutView () };
          checks.requireTrue (view != nullptr, "view exists");
          view->resize (testViewWidth, testViewHeight);
          view->setMaxPower (plotMaxPower);
          view->setMaxDuration (plotMaxDuration);

          // A click inside the band, above the base rectangle, selects the
          // interval whose band covers it.
          clickAtPosition (*view, sampleMinute, zone3SampleWatts);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == fixture.interval ({ 0 }),
                            "a click in the band selects the interval");

          // A click outside the interval clears the selection again.
          clickAtPosition (*view, missMinute, baseSampleWatts);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == nullptr,
                            "a miss clears the selection");

          // A click inside the base rectangle selects it once more.
          clickAtPosition (*view, sampleMinute, baseSampleWatts);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == fixture.interval ({ 0 }),
                            "a click in the base selects the interval");
        });
}

/**
 * @brief Registers the save guard tests for formats that cannot store low/high
pairs: the question dialog and its answers, the injected choices, and the
erg-association guard.
 *
 * @param registry The registry the tests are added to.
 */
void registerSaveGuardTests (testing::Registry &registry)
{
  registry.add (
      "lowHigh.saveDialogCancelAborts",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "guarded.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          const auto result{
            withModalDialogResponder (QDialogButtonBox::Cancel,
                                      [&fixture, &ergPath]
                                        { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the low/high question dialog is answered");
          checks.checkTrue (!std::filesystem::exists (ergPath),
                            "cancelling writes no file");
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "cancelling keeps the file association empty");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "cancelling keeps the differing targets");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::absUpper, "cancelling keeps the high target");
        });

  registry.add (
      "lowHigh.saveDialogLowValuesCollapseAndSave",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "lowValues.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          const auto result{
            withModalDialogResponderForText (
                "Save with low values",
                [&fixture, &ergPath] { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the low/high question dialog is answered");
          checks.checkTrue (std::filesystem::exists (ergPath),
                            "the low-value choice writes the file");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (ergPath.string ()),
                          "the save adopts the file name");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "collapsing clears the flag");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              PowerValues::absLower, "the low target is stored");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::absLower,
              "the high target collapses to the low value");
        });

  registry.add (
      "lowHigh.saveDialogHighValuesCollapseAndSave",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "highValues.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          const auto result{
            withModalDialogResponderForText (
                "Save with high values",
                [&fixture, &ergPath] { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the low/high question dialog is answered");
          checks.checkTrue (std::filesystem::exists (ergPath),
                            "the high-value choice writes the file");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              PowerValues::absUpper,
              "the low target collapses to the high value");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::absUpper, "the high target is stored");
        });

  registry.add (
      "lowHigh.saveDialogChangeFormatReroutesToCompatibleFilter",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "changeFormat.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          // Answering with "Change file format" reopens a save dialog limited
          // to FIT and PLAN; the responder cannot drive that file dialog, so
          // the watchdog closes it (recorded as a failure) and nothing is
          // written.
          const auto result{
            withModalDialogResponderForText (
                "Change file format",
                [&fixture, &ergPath] { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked,
                            "the low/high question dialog is answered");
          checks.checkTrue (!std::filesystem::exists (ergPath),
                            "the abandoned format change writes no file");
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "the abandoned format change keeps the "
                            "association empty");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "the abandoned format change keeps the targets");
        });

  registry.add (
      "lowHigh.injectedLowChoiceSavesCollapsedWorkout",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "injected.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          fixture.setLowHighChoicePrompt (
              [] { return LowHighSaveChoice::UseLow; });

          fixture.saveFileAs (ergPath);

          checks.checkTrue (std::filesystem::exists (ergPath),
                            "the injected low choice writes the file");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (ergPath.string ()),
                          "the save adopts the file name");
          checks.checkTrue (!fixture.intensityTargetsDiffer (),
                            "collapsing clears the flag");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::absLower,
              "the injected low choice collapses the targets");
        });

  registry.add (
      "lowHigh.injectedCancelAbortsSave",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const std::filesystem::path ergPath
              = temporaryPath (directory, "injectedCancel.erg");
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          fixture.setLowHighChoicePrompt (
              [] { return LowHighSaveChoice::Cancel; });

          fixture.saveFileAs (ergPath);

          checks.checkTrue (!std::filesystem::exists (ergPath),
                            "the injected cancel writes no file");
          checks.checkTrue (fixture.fileName ().isEmpty (),
                            "the injected cancel keeps the association empty");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "the injected cancel keeps the targets");
        });

  registry.add (
      "lowHigh.directSaveGuardsErgAssociation",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "direct.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          const auto firstSave{
            withModalDialogResponderForText (
                "Save with low values",
                [&fixture, &ergPath] { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (firstSave.dialogSeen && firstSave.clicked
                                && !firstSave.failed,
                            "the save-as guard is answered");
          checks.checkTrue (std::filesystem::exists (ergPath),
                            "the save-as establishes the ERG association");

          // Re-introduce differing targets on the ERG-associated workout:
          // a direct save must ask again and cancel must abort it. The value
          // stays below the collapsed high target, so the low edit does not
          // raise the high value with it.
          auto *lowSpin = checks.requireNotNull (fixture.intensityValueLow (),
                                                 "low target spinbox exists");
          lowSpin->setValue (refoldedLowValue);
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "the edited targets differ again");
          const auto result{
            withModalDialogResponder (QDialogButtonBox::Cancel,
                                      [&fixture] { fixture.save (); }),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the direct save asks and the dialog is answered");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (ergPath.string ()),
                          "the aborted direct save keeps the file name");
          // The abort happens before any collapse: the differing targets
          // survive.
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (
              interval->getIntensity ().getTarget (Workouts::Level::Low),
              refoldedLowValue,
              "the aborted direct save keeps the low target");
          checks.checkTrue (fixture.intensityTargetsDiffer (),
                            "the aborted direct save keeps the targets");
        });

  registry.add (
      "lowHigh.saveWithoutDifferingTargetsSkipsDialog",
      [] (testing::FailureCollector &checks)
        {
          QTemporaryDir directory;
          checks.requireTrue (directory.isValid (),
                              "temporary directory is available");
          const auto ergPath{ temporaryPath (directory, "noDifference.erg") };
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeEqualWattWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");

          const auto result{
            withModalDialogResponder (QDialogButtonBox::Cancel,
                                      [&fixture, &ergPath]
                                        { fixture.saveFileAs (ergPath); }),
          };
          checks.checkTrue (!result.dialogSeen && !result.failed,
                            "equal targets save without a question");
          checks.checkTrue (std::filesystem::exists (ergPath),
                            "the save writes the file");
          checks.checkEq (fixture.fileName (),
                          QString::fromStdString (ergPath.string ()),
                          "the save adopts the file name");
        });

  registry.add ("lowHigh.compatibleFilterOffersFitAndPlan",
                [] (testing::FailureCollector &checks)
                  {
                    checks.checkEq (
                        MainWindowUITests::compatibleSaveFileFilter (),
                        QString ("FIT files (*.fit);;PLAN files (*.plan)"),
                        "the compatible filter offers FIT and PLAN only");
                  });
}

/**
 * @brief Registers the sub-interval selection tests: the top-level spinboxes
editing only the top-level interval, adding from a sub-selection, the remove
button, the populated targets on rebuild, and the selected frame highlight.
 *
 * @param registry The registry the tests are added to.
 */
void registerSubIntervalSelectionTests (testing::Registry &registry)
{
  // Selecting an already-added sub-interval's tree row keeps the top-level
  // spinboxes bound to the parent interval: they show the parent's targets,
  // and editing them updates the parent's stored data, never the sub's.
  registry.add (
      "lowHigh.topLevelSpinboxesEditParentWhenSubSelected",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          // The sub-interval's tree row becomes the active selection.
          checks.requireTrue (fixture.selectInterval ({ 0, 0 }),
                              "the sub-interval row is selected");
          checks.checkEq (fixture.selectedPath (),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "the sub-interval path is the selection");
          checks.checkEq (fixture.selectedNodeType (), NodeType::IntervalType,
                          "the selection is an interval");

          // The top-level spinboxes show the parent interval's targets.
          auto *lowSpin{ fixture.intensityValueLow () };
          auto *highSpin{ fixture.intensityValueHigh () };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the target spinboxes exist");
          checks.checkEq (lowSpin->value (), PowerValues::absLower,
                          "the panel shows the parent's low target");
          checks.checkEq (highSpin->value (), PowerValues::absUpper,
                          "the panel shows the parent's high target");

          // Editing the low value updates the parent interval's data, not the
          // selected sub-interval's.
          lowSpin->setValue (editedTopLowValue);
          const auto *parentInterval{ fixture.interval ({ 0 }) };
          const auto *subInterval{ fixture.interval ({ 0, 0 }) };
          checks.requireTrue (parentInterval != nullptr
                                  && subInterval != nullptr,
                              "parent and sub-interval exist");
          checks.checkEq (
              parentInterval->getIntensity ().getTarget (Workouts::Level::Low),
              editedTopLowValue, "the parent's low target updates");
          checks.checkEq (parentInterval->getIntensity ().getTarget (
                              Workouts::Level::High),
                          PowerValues::absUpper,
                          "the parent's high target is kept");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::Low),
              PowerValues::subAbsLower,
              "the sub-interval's low target is untouched");
          checks.checkEq (
              subInterval->getIntensity ().getTarget (Workouts::Level::High),
              PowerValues::subAbsUpper,
              "the sub-interval's high target is untouched");
        });

  // Adding a sub-interval while one of the parent's sub-intervals is selected
  // appends it to the top-level interval, not to the selected sub-interval.
  registry.add (
      "lowHigh.addSubIntervalFromSubSelectionAddsToTopLevel",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          // Select one of the parent's sub-intervals, then add another.
          checks.requireTrue (fixture.selectInterval ({ 0, 0 }),
                              "the sub-interval row is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          const auto *parentInterval{ fixture.interval ({ 0 }) };
          const auto *selectedSub{ fixture.interval ({ 0, 0 }) };
          const auto *addedSub{ fixture.interval ({ 0, 1 }) };
          checks.requireTrue (
              parentInterval != nullptr && selectedSub != nullptr
                  && addedSub != nullptr,
              "parent, selected and added sub-intervals exist");
          checks.checkEq (
              parentInterval->getSubIntervals ().size (), std::size_t{ 2 },
              "the sub-interval is added to the top-level interval");
          checks.checkEq (selectedSub->getSubIntervals ().size (),
                          std::size_t{ 0 },
                          "the selected sub-interval gains no sub-interval");
          checks.checkEq (
              addedSub->getIntensity ().getTarget (Workouts::Level::Low),
              subInputDefaultIntensity, "the added sub-interval defaults low");
          checks.checkEq (
              addedSub->getIntensity ().getTarget (Workouts::Level::High),
              subInputDefaultIntensity,
              "the added sub-interval defaults high");
        });

  // A sub-interval panel's remove button removes that sub-interval; the panel
  // stack shrinks with it and the sub-interval leaves the workout.
  registry.add (
      "lowHigh.subIntervalPanelRemoveRemovesTheSub",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();
          checks.checkEq (fixture.subIntervalPanelCount (), 1,
                          "the sub-interval panel exists");

          auto *removeButton{ fixture.subIntervalPanelRemoveButton (0) };
          checks.requireTrue (removeButton != nullptr,
                              "the panel's remove button exists");
          checks.checkTrue (removeButton->isEnabled (),
                            "the panel's remove button is enabled");
          removeButton->click ();

          checks.checkEq (fixture.subIntervalPanelCount (), 0,
                          "the panel is removed");
          checks.checkTrue (fixture.interval ({ 0, 0 }) == nullptr,
                            "the sub-interval is removed from the workout");
        });

  // Re-selecting the parent interval rebuilds its sub-interval panels from the
  // workout's data: the panels show the stored targets of the existing
  // sub-intervals, not stale widget state.
  registry.add (
      "lowHigh.subIntervalPanelsShowStoredTargetsOnRebuild",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          // Edit the panel's targets; the handler writes them to the data.
          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          // Set the low first so the coupling keeps the pair ordered whatever
          // the panel held before.
          lowSpin->setValue (PowerValues::subAbsLower);
          highSpin->setValue (PowerValues::subAbsUpper);

          // Move the selection to the sub-interval's row: the parent's panels
          // stay (the sub-interval is edited through its own frame), then back
          // to the parent, where the panels rebuild from the workout's data.
          checks.requireTrue (fixture.selectInterval ({ 0, 0 }),
                              "the sub-interval row is selected");
          checks.checkEq (
              fixture.subIntervalPanelCount (), 1,
              "the parent's panels stay while the sub is selected");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "the parent interval is selected again");

          checks.checkEq (fixture.subIntervalPanelCount (), 1,
                          "the parent shows one sub-interval panel");
          auto *rebuiltLow{ fixture.subIntervalPanelLow (0) };
          auto *rebuiltHigh{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (rebuiltLow != nullptr && rebuiltHigh != nullptr,
                              "the rebuilt panel's spinboxes exist");
          checks.checkEq (rebuiltLow->value (), PowerValues::subAbsLower,
                          "the panel shows the stored low target");
          checks.checkEq (rebuiltHigh->value (), PowerValues::subAbsUpper,
                          "the panel shows the stored high target");
        });

  // Each sub-interval's frame is highlighted exactly while its tree row is the
  // selection; selecting the top-level interval highlights no frame.
  registry.add (
      "lowHigh.subIntervalFramesHighlightSelectedSub",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          // Add a second sub-interval so two frames are stacked.
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();
          checks.checkEq (fixture.subIntervalPanelCount (), 2,
                          "two sub-interval frames are stacked");

          // Selecting the first sub-interval highlights its frame only.
          checks.requireTrue (fixture.selectInterval ({ 0, 0 }),
                              "the first sub-interval is selected");
          checks.checkTrue (frameIsHighlighted (fixture, 0),
                            "the first frame is highlighted");
          checks.checkTrue (!frameIsHighlighted (fixture, 1),
                            "the second frame is not highlighted");

          // Selecting the second sub-interval moves the highlight.
          checks.requireTrue (fixture.selectInterval ({ 0, 1 }),
                              "the second sub-interval is selected");
          checks.checkTrue (!frameIsHighlighted (fixture, 0),
                            "the first frame is no longer highlighted");
          checks.checkTrue (frameIsHighlighted (fixture, 1),
                            "the second frame is highlighted");

          // Selecting the top-level interval highlights no frame.
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "the parent interval is selected again");
          checks.checkTrue (!frameIsHighlighted (fixture, 0),
                            "no frame is highlighted for the parent");
          checks.checkTrue (!frameIsHighlighted (fixture, 1),
                            "no frame is highlighted for the parent");
        });
}

/**
 * @brief Registers the sub-interval panel layout tests: the frames' parenting
and controls, the glyph-only buttons, the full-width remove and add buttons,
their equal widths, and the whole-panel scrolling.
 *
 * @param registry The registry the tests are added to.
 */
void registerSubIntervalPanelLayoutTests (testing::Registry &registry)
{
  // The sub-interval frames are real widgets stacked in the group's container:
  // each is parented into the container and carries its own target spinboxes.
  registry.add (
      "lowHigh.subIntervalFramesAreParentedAndCarryControls",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          auto *container{ fixture.subIntervalPanelContainer () };
          auto *frame{ fixture.subIntervalPanelFrame (0) };
          checks.requireTrue (container != nullptr && frame != nullptr,
                              "the container and the frame exist");
          checks.checkTrue (frame->parentWidget () == container,
                            "the frame is parented into the container");

          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          auto *durationSpin{ fixture.subIntervalPanelDuration (0) };
          auto *removeButton{ fixture.subIntervalPanelRemoveButton (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr
                                  && durationSpin != nullptr
                                  && removeButton != nullptr,
                              "the frame's controls exist");
          checks.checkTrue (lowSpin->parentWidget () == frame,
                            "the low spinbox belongs to the frame");
          checks.checkTrue (highSpin->parentWidget () == frame,
                            "the high spinbox belongs to the frame");
          checks.checkTrue (durationSpin->parentWidget () == frame,
                            "the duration spinbox belongs to the frame");
          checks.checkTrue (removeButton->parentWidget () == frame,
                            "the remove button belongs to the frame");
        });

  // The sub-interval group's add and remove buttons are glyph-only: a plain
  // plus and minus character stand in for a word or a themed icon.
  registry.add (
      "lowHigh.subIntervalButtonsAreGlyphOnly",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");

          auto *addButton{ fixture.addSubIntervalButton () };
          auto *removeButton{ fixture.subIntervalPanelRemoveButton (0) };
          checks.requireTrue (addButton != nullptr && removeButton != nullptr,
                              "the add and remove buttons exist");
          checks.checkEq (addButton->text (), QStringLiteral ("+"),
                          "the add button carries the plus glyph");
          checks.checkEq (removeButton->text (), QStringLiteral ("-"),
                          "the remove button carries the minus glyph");
        });

  // The sub-interval panel's remove button spans the panel grid's full width,
  // matching the add button below the stack.
  registry.add (
      "lowHigh.subIntervalRemoveButtonSpansPanelGridWidth",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");

          auto *frame{ fixture.subIntervalPanelFrame (0) };
          checks.requireNotNull (frame, "the sub-interval frame exists");
          auto *panelLayout{ qobject_cast<QGridLayout *> (frame->layout ()) };
          checks.requireNotNull (panelLayout,
                                 "the frame lays its controls in a grid");
          auto *removeButton{ fixture.subIntervalPanelRemoveButton (0) };
          checks.requireNotNull (removeButton, "the remove button exists");

          int removeIndex{ gridItemIndex (*panelLayout, *removeButton) };
          checks.requireTrue (
              removeIndex >= 0,
              "the remove button is laid out in the panel grid");
          int row{ 0 };
          int column{ 0 };
          int rowSpan{ 0 };
          int columnSpan{ 0 };
          panelLayout->getItemPosition (removeIndex, &row, &column, &rowSpan,
                                        &columnSpan);
          checks.checkEq (
              column, 0,
              "the remove button starts in the grid's first column");
          checks.checkEq (columnSpan, panelLayout->columnCount (),
                          "the remove button spans the panel's full width");
        });

  // The sub-interval group lays its controls in a grid: the add button sits in
  // a prototype sub-interval frame (same object name, hence the same styling
  // as the panels) below a full-width spacer, and the button spans the frame's
  // full width.
  registry.add (
      "lowHigh.subIntervalAddButtonIsFullWidthSeparatedBySpacer",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");

          auto *addButton{ fixture.addSubIntervalButton () };
          checks.requireNotNull (addButton, "the add button exists");

          // The add button lives in a prototype sub-interval frame: carrying
          // the same object name as the panels, so it renders with the
          // identical frame styling and the same visual standing.
          auto *prototypeFrame
              = qobject_cast<QFrame *> (addButton->parentWidget ());
          checks.requireNotNull (prototypeFrame,
                                 "the add button lives in a prototype frame");
          checks.checkEq (
              prototypeFrame->objectName (),
              QStringLiteral ("subIntervalPanelFrame"),
              "the prototype frame carries the panel frame styling");

          auto *group
              = qobject_cast<QGroupBox *> (prototypeFrame->parentWidget ());
          checks.requireNotNull (
              group, "the prototype frame's parent is the group box");
          auto *groupLayout{ qobject_cast<QGridLayout *> (group->layout ()) };
          checks.requireNotNull (groupLayout,
                                 "the group lays its controls in a grid");

          // The prototype frame spans the group grid's full width and sits
          // below the sub-interval stack container.
          int frameIndex{ gridItemIndex (*groupLayout, *prototypeFrame) };
          checks.requireTrue (frameIndex >= 0,
                              "the prototype frame is laid out in the group "
                              "grid");
          int frameRow{ 0 };
          int frameColumn{ 0 };
          int frameRowSpan{ 0 };
          int frameColumnSpan{ 0 };
          groupLayout->getItemPosition (frameIndex, &frameRow, &frameColumn,
                                        &frameRowSpan, &frameColumnSpan);
          checks.checkEq (frameColumnSpan, groupLayout->columnCount (),
                          "the prototype frame spans the grid's full width");
          auto *container{ fixture.subIntervalPanelContainer () };
          checks.requireNotNull (container, "the panel container exists");
          int containerIndex{ gridItemIndex (*groupLayout, *container) };
          checks.requireTrue (containerIndex >= 0,
                              "the panel container is laid out in the group "
                              "grid");
          int containerRow{ 0 };
          int containerColumn{ 0 };
          int containerRowSpan{ 0 };
          int containerColumnSpan{ 0 };
          groupLayout->getItemPosition (containerIndex, &containerRow,
                                        &containerColumn, &containerRowSpan,
                                        &containerColumnSpan);
          checks.checkTrue (frameRow > containerRow,
                            "the prototype frame sits below the sub-interval "
                            "stack");

          // The add button spans the prototype frame's grid's full width.
          auto *frameLayout
              = qobject_cast<QGridLayout *> (prototypeFrame->layout ());
          checks.requireNotNull (
              frameLayout, "the prototype frame lays its button in a grid");
          int buttonIndex{ gridItemIndex (*frameLayout, *addButton) };
          checks.requireTrue (buttonIndex >= 0,
                              "the add button is laid out in the frame grid");
          int buttonRow{ 0 };
          int buttonColumn{ 0 };
          int buttonRowSpan{ 0 };
          int buttonColumnSpan{ 0 };
          frameLayout->getItemPosition (buttonIndex, &buttonRow, &buttonColumn,
                                        &buttonRowSpan, &buttonColumnSpan);
          checks.checkEq (buttonColumnSpan, frameLayout->columnCount (),
                          "the add button spans the frame's full width");

          bool spacerFound{ false };
          for (int itemIndex{ 0 }; itemIndex < groupLayout->count ();
               ++itemIndex)
            {
              if (dynamic_cast<QSpacerItem *> (groupLayout->itemAt (itemIndex))
                  != nullptr)
                {
                  spacerFound = true;
                }
            }
          checks.checkTrue (
              spacerFound, "a spacer separates the stack from the add button");
        });

  // The prototype frame equalizes the glyph buttons' widths: the add button
  // (inset by the prototype frame's margins) and the remove button (inset by
  // its panel's margins) render at the same width once the window is shown.
  registry.add (
      "lowHigh.addAndRemoveButtonsHaveEqualWidth",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");

          // Show at a fixed size so the layout settles deterministically.
          auto &window{ fixture.window () };
          window.setWindowState (Qt::WindowNoState);
          window.resize (testWindowWidth, testWindowHeight);
          window.show ();
          QApplication::processEvents ();

          auto *addButton{ fixture.addSubIntervalButton () };
          auto *removeButton{ fixture.subIntervalPanelRemoveButton (0) };
          checks.requireTrue (addButton != nullptr && removeButton != nullptr,
                              "the add and remove buttons exist");
          checks.checkEq (addButton->width (), removeButton->width (),
                          "the add and remove buttons render at the same "
                          "width");
        });

  // The interval panel is hosted in a scroll area: it resizes the panel to its
  // viewport and shows a vertical scrollbar only when the panel's content
  // outgrows the visible area.
  registry.add (
      "lowHigh.intervalPanelScrollsAsAWhole",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");

          auto *scrollArea{ fixture.intervalPanelScrollArea () };
          checks.requireNotNull (scrollArea,
                                 "the interval panel is hosted in a scroll "
                                 "area");
          checks.checkTrue (scrollArea->widgetResizable (),
                            "the scroll area resizes the interval panel");
          checks.checkEq (scrollArea->verticalScrollBarPolicy (),
                          Qt::ScrollBarAsNeeded,
                          "a vertical scrollbar appears when needed");
          checks.checkEq (scrollArea->horizontalScrollBarPolicy (),
                          Qt::ScrollBarAlwaysOff, "no horizontal scrollbar");
          auto *panel{ qobject_cast<QFrame *> (scrollArea->widget ()) };
          checks.requireNotNull (panel, "the scroll area hosts a panel frame");
          checks.checkEq (panel->objectName (),
                          QStringLiteral ("intervalPropertiesPanel"),
                          "the hosted frame is the interval properties panel");
        });

  // With many sub-intervals the interval panel scrolls inside its scroll area
  // instead of forcing the whole window taller.
  registry.add (
      "lowHigh.intervalPanelScrollsInsteadOfGrowingTheWindow",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWithSubWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");

          // Stack several sub-intervals so the panel's content overflows the
          // visible area.
          auto *addButton{ fixture.addSubIntervalButton () };
          checks.requireNotNull (addButton, "the add button exists");
          for (int extraSub{ 0 }; extraSub < overflowSubIntervalCount;
               ++extraSub)
            {
              addButton->click ();
            }
          checks.checkEq (fixture.subIntervalPanelCount (),
                          stackedSubIntervalCount,
                          "the sub-interval panels are stacked");

          // Show at a fixed size so the layout settles deterministically.
          auto &window{ fixture.window () };
          window.setWindowState (Qt::WindowNoState);
          window.resize (testWindowWidth, testWindowHeight);
          window.show ();
          QApplication::processEvents ();

          auto *scrollArea{ fixture.intervalPanelScrollArea () };
          checks.requireNotNull (scrollArea,
                                 "the interval panel's scroll area exists");
          checks.checkTrue (scrollArea->verticalScrollBar ()->isVisible (),
                            "the vertical scrollbar appears when the panel "
                            "overflows");
        });

  // The view repaints with the edited sub-interval's targets: the band spans
  // the added targets first, then grows with the raised high value so the
  // translucent region reaches the new upper bound.
  registry.add (
      "lowHigh.subIntervalBandUpdatesAfterIntensityEdit",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeWattPairWorkout ()).has_value (),
              "workout is loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent interval is selected");
          checks.requireTrue (
              fixture.selectIntensityUnit (Workouts::IntensityUnit::Watts),
              "watts unit is selected");
          checks
              .requireNotNull (fixture.addSubIntervalButton (),
                               "add sub-interval button exists")
              ->click ();

          // Edit the panel's targets; the handler writes them to the data and
          // refreshes the view. Set the low first so the coupling keeps the
          // pair ordered whatever the panel held before.
          auto *lowSpin{ fixture.subIntervalPanelLow (0) };
          auto *highSpin{ fixture.subIntervalPanelHigh (0) };
          checks.requireTrue (lowSpin != nullptr && highSpin != nullptr,
                              "the panel's target spinboxes exist");
          lowSpin->setValue (PowerValues::subAbsLower);
          highSpin->setValue (PowerValues::subAbsUpper);

          auto *view{ fixture.workoutView () };
          checks.requireTrue (view != nullptr, "view exists");
          view->resize (testViewWidth, testViewHeight);
          view->setMaxPower (plotMaxPower);
          view->setMaxDuration (plotMaxDuration);
          // Rendering a hidden widget activates the window layout, which
          // resizes the view to the layout's size; settle that first so the
          // image and the view's geometry agree when pixels are sampled.
          QImage settleImage{ view->size (), QImage::Format_ARGB32 };
          view->render (&settleImage);
          QImage image{ view->size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view->render (&image);

          const double sampleX{ view->getX (subSampleMinute) };
          const auto sample = [&image, view, sampleX] (double watts)
            {
              return image.pixelColor (
                  QPoint{ qRound (sampleX), qRound (view->getY (watts)) });
            };

          // The added sub-interval (110-210 W) draws a translucent band
          // across zones 2-4; above its high target nothing shows.
          checks.checkTrue (
              colorMatches (sample (zone2SampleWatts),
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P2),
                                bandAlpha)),
              "zone 2 renders translucent before the edit");
          checks.checkTrue (
              colorMatches (sample (zone4SampleWatts),
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P4),
                                bandAlpha)),
              "zone 4 renders translucent before the edit");
          checks.checkEq (sample (zone5SampleWatts), QColor (Qt::white),
                          "above the added high target no band shows");

          // Raising the panel's high value grows the band: zone 5 turns
          // translucent and the band stops at the new bound. The panel's high
          // spinbox is the one edited above; the handler writes the new target
          // and refreshes the view.
          highSpin->setValue (raisedSubBandHighWatts);

          QImage updatedImage{ view->size (), QImage::Format_ARGB32 };
          updatedImage.fill (Qt::white);
          view->render (&updatedImage);
          const auto sampleUpdated
              = [&updatedImage, view, sampleX] (double watts)
            {
              return updatedImage.pixelColor (
                  QPoint{ qRound (sampleX), qRound (view->getY (watts)) });
            };
          checks.checkTrue (
              colorMatches (sampleUpdated (zone5SampleWatts),
                            blendedOverWhite (
                                Colors::defaultZoneColor (Workouts::PWZ::P5),
                                bandAlpha)),
              "zone 5 renders translucent after the high target rose");
          checks.checkEq (sampleUpdated (aboveRaisedBandSampleWatts),
                          QColor (Qt::white),
                          "the band stops at the raised high target");
        });
}

} // namespace

/**
 * @brief Registers the low/high intensity target tests with the shared test
 *        registry.
 *
 * Delegates to the thematic helpers in the anonymous namespace above so each
 * registration unit stays small: the intensity editing, the sub-interval
 * panels, the view's zone-split band, the save guard, the sub-interval
 * selection, and the panel layout and scrolling.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerLowHighTests ()
{
  auto &registry{ testing::Registry::instance () };
  registerIntensityEditingTests (registry);
  registerSubIntervalPanelTests (registry);
  registerBandRenderingTests (registry);
  registerSaveGuardTests (registry);
  registerSubIntervalSelectionTests (registry);
  registerSubIntervalPanelLayoutTests (registry);
}
