module low_high_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import mainwindow;
import workoutview;
import workoutlib;
import interval;
import color;

namespace
{
using namespace Workouts;

// View geometry shared with the other UI view tests.
constexpr int testViewWidth{ 800 };
constexpr int testViewHeight{ 600 };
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

// Duration of every fixture interval.
constexpr int fixtureDurationSeconds{ 60 };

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
} // namespace

/**
 * @brief Registers the low/high intensity target tests with the shared test
 *        registry.
 *
 * Covers the target spinboxes (population, the high-never-below-low coupling,
 * the differing-targets flag), the view's zone-split low-to-high band
 * (segment calculation, per-zone translucent rendering across power zones,
 * absence for equal targets, hit area), and the save guard for formats that
 * cannot store low/high pairs (the question dialog and its answers).
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerLowHighTests ()
{
  auto &registry{ testing::Registry::instance () };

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
                                        {
                                          fixture.saveFileAs (
                                              QString::fromStdString (
                                                  ergPath.string ()));
                                        }),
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
            withModalDialogResponderForText ("Save with low values",
                                             [&fixture, &ergPath]
                                               {
                                                 fixture.saveFileAs (
                                                     QString::fromStdString (
                                                         ergPath.string ()));
                                               }),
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
            withModalDialogResponderForText ("Save with high values",
                                             [&fixture, &ergPath]
                                               {
                                                 fixture.saveFileAs (
                                                     QString::fromStdString (
                                                         ergPath.string ()));
                                               }),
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
            withModalDialogResponderForText ("Change file format",
                                             [&fixture, &ergPath]
                                               {
                                                 fixture.saveFileAs (
                                                     QString::fromStdString (
                                                         ergPath.string ()));
                                               }),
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

          fixture.saveFileAs (QString::fromStdString (ergPath.string ()));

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

          fixture.saveFileAs (QString::fromStdString (ergPath.string ()));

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
            withModalDialogResponderForText ("Save with low values",
                                             [&fixture, &ergPath]
                                               {
                                                 fixture.saveFileAs (
                                                     QString::fromStdString (
                                                         ergPath.string ()));
                                               }),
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
                                        {
                                          fixture.saveFileAs (
                                              QString::fromStdString (
                                                  ergPath.string ()));
                                        }),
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