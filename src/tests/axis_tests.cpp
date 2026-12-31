module axis_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import workoutview;
import workoutlib;

namespace
{

// Test view geometry: an 800x600 view places the plot frame at left 50,
// top 100, right 790 and bottom 550 (50 px left margin, 100 px top area,
// 10 px right padding, 50 px bottom margin).
constexpr int testViewWidth{ 800 };
constexpr int testViewHeight{ 600 };
constexpr int plotLeftEdge{ 50 };
constexpr int plotBottomEdge{ 550 };
constexpr int plotRightEdge{ 790 };
constexpr double plotCenterX{
  static_cast<double> (plotLeftEdge + plotRightEdge) / 2.0,
};

// The view's default visible ranges (watts / minutes), the step per button
// click or wheel notch, and the range limits the axes clamp to.
constexpr double defaultMaxPower{ 500.0 };
constexpr double defaultMaxDuration{ 90.0 };
constexpr double powerRangeStep{ 50.0 };
constexpr double timeRangeStep{ 10.0 };
constexpr double minimumPowerRange{ 100.0 };
constexpr double maximumPowerRange{ 1500.0 };
constexpr double minimumTimeRange{ 20.0 };
constexpr double maximumTimeRange{ 240.0 };
// Halving/multiplying a step count in the expected-value arithmetic.
constexpr double doubleSteps{ 2.0 };

// Click counts walking an axis from its default to a limit, and from one
// limit to the other.
constexpr int clicksToPowerFloor{ 8 };
constexpr int clicksFromPowerFloorToCeiling{ 28 };
constexpr int clicksToTimeFloor{ 7 };
constexpr int clicksFromTimeFloorToCeiling{ 22 };

// One standard wheel notch.
constexpr int wheelNotch{ 120 };

// One default duration step, used to probe the time-axis tick labels.
constexpr double tenMinutes{ 10.0 };

// Spacing shared by the range controls: between buttons in a row, between
// a caption and its buttons, and between the reset button and the widget
// edges.
constexpr int axisRangeSpacing{ 6 };

// Wheel probe positions: inside the left edge band (half of the 50 px left
// margin), inside the bottom edge band (25 px below the bottom frame line),
// the plot interior and the top area — the latter two never adjust the
// range.
constexpr double leftEdgeProbeX{ 25.0 };
constexpr double bottomEdgeProbeY{ 575.0 };
constexpr double interiorProbeX{ 400.0 };
constexpr double interiorProbeY{ 300.0 };
constexpr double topAreaProbeX{ 200.0 };
constexpr double topAreaProbeY{ 50.0 };

// Sends a middle-button wheel event carrying the given angle delta to the
// view at the given position.
void sendWheel (WorkoutView &view, double posX, double posY,
                const QPoint &angleDelta)
{
  QWheelEvent event{
    QPointF{ posX, posY },
    QPointF{ posX, posY },
    QPoint{ 0, 0 },
    angleDelta,
    Qt::MiddleButton,
    Qt::NoModifier,
    Qt::ScrollPhase::NoScrollPhase,
    false,
  };
  QApplication::sendEvent (&view, &event);
}

// Finds an axis-range button by its object name. Tests require the result
// before using it, so a missing button fails the test instead of being
// dereferenced.
QToolButton *axisRangeButton (const WorkoutView &view, const char *objectName)
{ return view.findChild<QToolButton *> (objectName); }

} // namespace

/**
 * @brief Registers the plot axis-range tests with the shared test registry.
 *
 * Covers the explicit range buttons beside their axis captions (power above
 * the "Watts" caption, time to the right of the time caption inside the
 * bottom edge band, reset at the bottom-left corner), the middle-button wheel
 * gestures on the left (power) and bottom (time) edge bands, clamping at the
 * range limits, and the caption/tick units following the duration unit.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerAxisTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "view.axisRangeButtons",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);
          // Showing delivers the resize event the caption-anchored layout
          // runs on.
          view.show ();

          auto *decreasePower{
            axisRangeButton (view, "decreasePowerRangeButton"),
          };
          auto *increasePower{
            axisRangeButton (view, "increasePowerRangeButton"),
          };
          auto *decreaseTime{
            axisRangeButton (view, "decreaseTimeRangeButton"),
          };
          auto *increaseTime{
            axisRangeButton (view, "increaseTimeRangeButton"),
          };
          auto *resetRanges{ axisRangeButton (view, "resetAxisRangesButton") };
          checks.requireTrue (
              decreasePower != nullptr && increasePower != nullptr
                  && decreaseTime != nullptr && increaseTime != nullptr
                  && resetRanges != nullptr,
              "all five axis-range buttons exist");

          const std::array<QToolButton *, 5> buttons{
            decreasePower, increasePower, decreaseTime,
            increaseTime,  resetRanges,
          };
          for (auto *button : buttons)
            {
              // Name the button and print its geometry: a platform with wide
              // font metrics can push a row past the widget edge, and the
              // plain message alone would not say which button it was.
              checks.checkTrue (
                  button->x () >= 0
                      && button->x () + button->width () <= testViewWidth
                      && button->y () >= 0
                      && button->y () + button->height () <= testViewHeight,
                  std::format ("axis-range button '{}' stays inside the widget "
                               "(x={}, y={}, w={}, h={}, view={}x{})",
                               button->objectName ().toStdString (),
                               button->x (), button->y (), button->width (),
                               button->height (), testViewWidth,
                               testViewHeight));
              // The buttons blend into the plot: they carry the view's
              // background colour with black text on top.
              checks.checkEq (
                  button->palette ().color (QPalette::Button),
                  QColor (Qt::white),
                  "the button background matches the view background");
              checks.checkEq (button->palette ().color (QPalette::ButtonText),
                              QColor (Qt::black), "the button text is black");
            }

          // Compact labels: just the adjustment sign (reset keeps its word).
          checks.checkEq (decreasePower->text (), QStringLiteral ("-"),
                          "the power shrink button is labelled -");
          checks.checkEq (increasePower->text (), QStringLiteral ("+"),
                          "the power grow button is labelled +");
          checks.checkEq (decreaseTime->text (), QStringLiteral ("-"),
                          "the time shrink button is labelled -");
          checks.checkEq (increaseTime->text (), QStringLiteral ("+"),
                          "the time grow button is labelled +");
          checks.checkEq (resetRanges->text (), QStringLiteral ("Reset"),
                          "the reset button keeps its label");

          const QRectF powerCaption{
            WorkoutViewTests::powerAxisCaptionRect (view),
          };
          const QRectF timeCaption{
            WorkoutViewTests::timeAxisCaptionRect (view),
          };

          // Power buttons: side by side, centred above the power caption
          // with one spacing of gap to it.
          checks.checkEq (decreasePower->y (), increasePower->y (),
                          "the power button row is horizontal");
          checks.checkTrue (increasePower->x () > decreasePower->x (),
                            "power shrink sits left of power grow");
          checks.checkEq (
              increasePower->x ()
                  - (decreasePower->x () + decreasePower->width ()),
              axisRangeSpacing,
              "the power buttons are spaced one axis-range spacing apart");
          checks.checkEq (
              static_cast<int> (powerCaption.top ())
                  - (decreasePower->y () + decreasePower->height ()),
              axisRangeSpacing,
              "the power buttons sit one spacing above the power caption");
          const int powerRowWidth{
            increasePower->x () + increasePower->width ()
                - decreasePower->x (),
          };
          const double powerRowCenter{
            decreasePower->x () + (powerRowWidth / 2.0),
          };
          checks.checkTrue (
              std::abs (powerRowCenter - powerCaption.center ().x ()) <= 1.0,
              "the power button row is centred above the power caption");

          // Time caption: right of centre, leaving room for the buttons.
          checks.checkTrue (timeCaption.center ().x () > plotCenterX,
                            "the time caption sits right of the plot centre");
          checks.checkTrue (timeCaption.right () < plotRightEdge,
                            "the time caption leaves room for the buttons");

          // Time buttons: inside the bottom edge band, right of the caption,
          // flush with the plot's right edge.
          checks.checkTrue (
              decreaseTime->y () >= plotBottomEdge,
              "the time buttons sit inside the bottom edge band");
          checks.checkEq (decreaseTime->y (), increaseTime->y (),
                          "the time button row is horizontal");
          checks.checkTrue (increaseTime->x () > decreaseTime->x (),
                            "time shrink sits left of time grow");
          checks.checkEq (
              increaseTime->x ()
                  - (decreaseTime->x () + decreaseTime->width ()),
              axisRangeSpacing,
              "the time buttons are spaced one axis-range spacing apart");
          checks.checkEq (
              decreaseTime->x () - static_cast<int> (timeCaption.right ()),
              axisRangeSpacing,
              "the time buttons sit one spacing right of the time caption");
          checks.checkEq (
              increaseTime->x () + increaseTime->width (), plotRightEdge,
              "the time button row is flush with the plot's right edge");

          // Reset: inset from the bottom-left corner by the shared spacing.
          checks.checkEq (resetRanges->x (), axisRangeSpacing,
                          "the reset button is inset from the left edge");
          checks.checkEq (resetRanges->y () + resetRanges->height (),
                          testViewHeight - axisRangeSpacing,
                          "the reset button is inset from the bottom edge");

          // Power axis: one click per 50 W step; + grows, - shrinks.
          increasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower + powerRangeStep,
                          "the + button grows the power range");
          increasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower + (doubleSteps * powerRangeStep),
                          "each click applies one more step");
          decreasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower + powerRangeStep,
                          "the - button shrinks the power range back");

          // Time axis: one click per 10 min step.
          increaseTime->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration + timeRangeStep,
                          "the + button grows the time range");
          decreaseTime->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "the - button shrinks the time range back");

          // Reset restores both default ranges after further adjusting.
          increasePower->click ();
          increaseTime->click ();
          increaseTime->click ();
          resetRanges->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "reset restores the power range");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration, "reset restores the time range");
        });

  registry.add (
      "view.axisRangeClampsAtLimits",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);

          auto *decreasePower{
            axisRangeButton (view, "decreasePowerRangeButton"),
          };
          auto *increasePower{
            axisRangeButton (view, "increasePowerRangeButton"),
          };
          auto *decreaseTime{
            axisRangeButton (view, "decreaseTimeRangeButton"),
          };
          auto *increaseTime{
            axisRangeButton (view, "increaseTimeRangeButton"),
          };
          auto *resetRanges{ axisRangeButton (view, "resetAxisRangesButton") };
          checks.requireTrue (
              decreasePower != nullptr && increasePower != nullptr
                  && decreaseTime != nullptr && increaseTime != nullptr
                  && resetRanges != nullptr,
              "axis-range buttons exist");

          // Power: walk down to the floor, then try to go further.
          for (int click{ 0 }; click < clicksToPowerFloor; ++click)
            {
              decreasePower->click ();
            }
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          minimumPowerRange,
                          "power shrinking stops at the floor");
          decreasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          minimumPowerRange,
                          "power shrinking stays at the floor");
          checks.checkTrue (!decreasePower->isEnabled (),
                            "power shrink is disabled at the floor");
          checks.checkTrue (increasePower->isEnabled (),
                            "power grow stays enabled at the floor");

          // Walk up to the ceiling.
          for (int click{ 0 }; click < clicksFromPowerFloorToCeiling; ++click)
            {
              increasePower->click ();
            }
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          maximumPowerRange,
                          "power growing stops at the ceiling");
          increasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          maximumPowerRange,
                          "power growing stays at the ceiling");
          checks.checkTrue (!increasePower->isEnabled (),
                            "power grow is disabled at the ceiling");

          // Time: the same walk on the time axis.
          for (int click{ 0 }; click < clicksToTimeFloor; ++click)
            {
              decreaseTime->click ();
            }
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          minimumTimeRange,
                          "time shrinking stops at the floor");
          decreaseTime->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          minimumTimeRange,
                          "time shrinking stays at the floor");
          checks.checkTrue (!decreaseTime->isEnabled (),
                            "time shrink is disabled at the floor");
          checks.checkTrue (increaseTime->isEnabled (),
                            "time grow stays enabled at the floor");

          for (int click{ 0 }; click < clicksFromTimeFloorToCeiling; ++click)
            {
              increaseTime->click ();
            }
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          maximumTimeRange,
                          "time growing stops at the ceiling");
          increaseTime->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          maximumTimeRange,
                          "time growing stays at the ceiling");
          checks.checkTrue (!increaseTime->isEnabled (),
                            "time grow is disabled at the ceiling");

          // Reset re-enables every range button.
          resetRanges->click ();
          checks.checkTrue (
              increasePower->isEnabled () && decreasePower->isEnabled ()
                  && increaseTime->isEnabled () && decreaseTime->isEnabled (),
              "reset re-enables the axis-range buttons");
        });

  registry.add (
      "view.wheelAdjustsPowerOnLeftEdge",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);

          // Scrolling up on the left edge band grows the power range,
          // matching the + button.
          sendWheel (view, leftEdgeProbeX, interiorProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower + powerRangeStep,
                          "wheel up on the left edge grows the power range");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "left-edge scrolling leaves the time axis");

          // Scrolling down shrinks it again.
          sendWheel (view, leftEdgeProbeX, interiorProbeY,
                     QPoint{ 0, -wheelNotch });
          checks.checkEq (
              WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
              "wheel down on the left edge shrinks the power range");

          // A zero delta never adjusts.
          sendWheel (view, leftEdgeProbeX, interiorProbeY, QPoint{ 0, 0 });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "a zero wheel delta does not adjust the range");

          // Inside the plot and in the top area: no adjusting.
          sendWheel (view, interiorProbeX, interiorProbeY,
                     QPoint{ 0, wheelNotch });
          sendWheel (view, topAreaProbeX, topAreaProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "scrolling outside the edge bands does not adjust");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "scrolling outside the edge bands leaves both axes");
        });

  registry.add (
      "view.wheelAdjustsTimeOnBottomEdge",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);

          // A plain wheel only offers vertical deltas on the bottom edge;
          // up grows the time range, matching the + button.
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration + timeRangeStep,
                          "wheel up on the bottom edge grows the time range");
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "bottom-edge scrolling leaves the power axis");

          // Horizontal scrolling maps onto the time axis directly: right
          // grows, left shrinks.
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ wheelNotch, 0 });
          checks.checkEq (
              WorkoutViewTests::maxDurationOf (view),
              defaultMaxDuration + (doubleSteps * timeRangeStep),
              "wheel right on the bottom edge grows the time range");
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ -wheelNotch, 0 });
          checks.checkEq (
              WorkoutViewTests::maxDurationOf (view),
              defaultMaxDuration + timeRangeStep,
              "wheel left on the bottom edge shrinks the time range");
        });

  registry.add (
      "view.timeAxisUnitAdjustsCaptionAndTicks",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };

          // The default display unit is minutes.
          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (view),
                          QStringLiteral ("Minutes"),
                          "the time caption defaults to minutes");
          checks.checkEq (
              WorkoutViewTests::timeAxisTickLabelOf (view, tenMinutes),
              QStringLiteral ("10"), "minute ticks are labelled in minutes");

          // Seconds: the caption and the tick labels follow the unit.
          view.setTimeAxisInMinutes (false);
          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (view),
                          QStringLiteral ("Seconds"),
                          "the time caption follows the seconds unit");
          checks.checkEq (
              WorkoutViewTests::timeAxisTickLabelOf (view, tenMinutes),
              QStringLiteral ("600"), "ticks are labelled in seconds");
          checks.checkEq (WorkoutViewTests::timeAxisTickLabelOf (view, 0.0),
                          QStringLiteral ("0"), "the origin stays zero");

          // Back to minutes.
          view.setTimeAxisInMinutes (true);
          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (view),
                          QStringLiteral ("Minutes"),
                          "the time caption follows the minutes unit");
          checks.checkEq (
              WorkoutViewTests::timeAxisTickLabelOf (view, tenMinutes),
              QStringLiteral ("10"), "ticks are labelled in minutes again");
        });

  registry.add (
      "mainwindow.axisRangeControlsInWorkoutView",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          auto *view{ fixture.workoutView () };
          if (view == nullptr)
            {
              checks.fail ("workout view exists");
              return;
            }

          auto *increasePower{
            axisRangeButton (*view, "increasePowerRangeButton"),
          };
          auto *resetRanges{
            axisRangeButton (*view, "resetAxisRangesButton"),
          };
          checks.requireTrue (
              increasePower != nullptr && resetRanges != nullptr,
              "axis-range buttons exist in the app's workout view");

          increasePower->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (*view),
                          defaultMaxPower + powerRangeStep,
                          "the app's + button grows the power range");
          resetRanges->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (*view),
                          defaultMaxPower,
                          "the app's reset restores the power range");
        });

  registry.add (
      "mainwindow.durationUnitUpdatesAxisCaption",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          auto *view{ fixture.workoutView () };
          if (view == nullptr)
            {
              checks.fail ("workout view exists");
              return;
            }

          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (*view),
                          QStringLiteral ("Minutes"),
                          "the plot starts with the minutes caption");

          checks.requireTrue (fixture.selectDurationUnit (false),
                              "the seconds unit is selectable");
          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (*view),
                          QStringLiteral ("Seconds"),
                          "switching to seconds updates the plot caption");

          // Loading a workout resets the duration combo with its signals
          // blocked, so the plot must follow the explicit sync instead.
          checks.checkTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "loading the workout succeeds");
          checks.checkEq (WorkoutViewTests::timeAxisCaptionOf (*view),
                          QStringLiteral ("Minutes"),
                          "loading a workout resets the plot caption");

          // The unit combo still drives the plot after loading.
          checks.requireTrue (fixture.selectDurationUnit (false),
                              "the seconds unit is selectable after loading");
          checks.checkEq (
              WorkoutViewTests::timeAxisCaptionOf (*view),
              QStringLiteral ("Seconds"),
              "switching to seconds updates the plot caption again");
        });
}
