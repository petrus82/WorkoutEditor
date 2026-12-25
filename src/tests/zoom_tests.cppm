export module zoom_tests;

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
constexpr int plotTopEdge{ 100 };
constexpr int plotBottomEdge{ 550 };

// The view's default visible ranges (watts / minutes), the zoom step per
// button click or wheel notch, and the visible-range limits zooming clamps
// to.
constexpr double defaultMaxPower{ 500.0 };
constexpr double defaultMaxDuration{ 90.0 };
constexpr double powerZoomStep{ 50.0 };
constexpr double durationZoomStep{ 10.0 };
constexpr double minimumVisiblePower{ 100.0 };
constexpr double maximumVisiblePower{ 1500.0 };
constexpr double minimumVisibleDuration{ 20.0 };
constexpr double maximumVisibleDuration{ 240.0 };
// Halving/multiplying a step count in the expected-value arithmetic.
constexpr double doubleSteps{ 2.0 };

// Click counts walking an axis from its default to a limit, and from one
// limit to the other.
constexpr int clicksToPowerFloor{ 8 };
constexpr int clicksFromPowerFloorToCeiling{ 28 };
constexpr int clicksToDurationFloor{ 7 };
constexpr int clicksFromDurationFloorToCeiling{ 22 };

// One standard wheel notch.
constexpr int wheelNotch{ 120 };

// Wheel probe positions: inside the left edge band (half of the 50 px left
// margin), inside the bottom edge band (25 px below the bottom frame line),
// the plot interior and the top area — the latter two never zoom.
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

// Finds a zoom button by its object name. Tests require the result before
// using it, so a missing button fails the test instead of being dereferenced.
QToolButton *zoomButton (const WorkoutView &view, const char *objectName)
{ return view.findChild<QToolButton *> (objectName); }

} // namespace

/**
 * @brief Registers the plot axis zoom tests: the explicit zoom buttons at
 * the corners where their axis' wheel action happens (power top-left,
 * duration bottom-right inside the bottom edge band, reset bottom-left) and
 * the middle-button wheel gestures on the left (power) and bottom (time)
 * edge bands.
 */
export void registerZoomTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "view.zoomButtonsScaleAxes",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, nullptr };
          view.resize (testViewWidth, testViewHeight);
          // Showing delivers the resize event the corner layout anchors to.
          view.show ();

          auto *powerZoomOut{ zoomButton (view, "powerZoomOutButton") };
          auto *powerZoomIn{ zoomButton (view, "powerZoomInButton") };
          auto *durationZoomOut{ zoomButton (view, "durationZoomOutButton") };
          auto *durationZoomIn{ zoomButton (view, "durationZoomInButton") };
          auto *resetScale{ zoomButton (view, "resetAxisScaleButton") };
          checks.requireTrue (powerZoomOut != nullptr && powerZoomIn != nullptr
                                  && durationZoomOut != nullptr
                                  && durationZoomIn != nullptr
                                  && resetScale != nullptr,
                              "all five zoom buttons exist");

          // Every button stays inside the widget.
          const std::array<QToolButton *, 5> buttons{
            powerZoomOut,   powerZoomIn, durationZoomOut,
            durationZoomIn, resetScale,
          };
          for (auto *button : buttons)
            {
              checks.checkTrue (
                  button->x () >= 0
                      && button->x () + button->width () <= testViewWidth
                      && button->y () >= 0
                      && button->y () + button->height () <= testViewHeight,
                  "zoom buttons stay inside the widget");
            }

          // Power buttons: flush in the top-left corner, side by side.
          checks.checkEq (powerZoomOut->x (), 0,
                          "the power row starts at the left edge");
          checks.checkEq (powerZoomOut->y (), 0,
                          "the power row starts at the top edge");
          checks.checkEq (powerZoomIn->y (), powerZoomOut->y (),
                          "the power row is horizontal");
          checks.checkTrue (powerZoomIn->x () > powerZoomOut->x (),
                            "power zoom-in sits right of power zoom-out");

          // Duration buttons: flush in the bottom-right corner inside the
          // bottom edge band, where the time wheel action happens.
          checks.checkTrue (
              durationZoomOut->y () >= plotBottomEdge,
              "the duration row sits inside the bottom edge band");
          checks.checkEq (durationZoomIn->x () + durationZoomIn->width (),
                          testViewWidth,
                          "the duration row ends at the right edge");
          checks.checkEq (durationZoomOut->y () + durationZoomOut->height (),
                          testViewHeight,
                          "the duration row ends at the bottom edge");

          // Reset: flush in the bottom-left corner.
          checks.checkEq (resetScale->x (), 0, "reset sits at the left edge");
          checks.checkEq (resetScale->y () + resetScale->height (),
                          testViewHeight, "reset sits at the bottom edge");
          checks.checkTrue (resetScale->y () >= plotBottomEdge,
                            "reset sits inside the bottom edge band");

          // Power axis: one click per 50 W step, in and out.
          powerZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower - powerZoomStep,
                          "power zoom-in shrinks the visible range");
          powerZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower - (doubleSteps * powerZoomStep),
                          "each click applies one more step");
          powerZoomOut->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower - powerZoomStep,
                          "power zoom-out grows the visible range back");

          // Time axis: one click per 10 min step.
          durationZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration - durationZoomStep,
                          "duration zoom-in shrinks the visible range");
          durationZoomOut->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "duration zoom-out restores the range");

          // Reset restores both default ranges after further zooming.
          powerZoomIn->click ();
          durationZoomIn->click ();
          durationZoomIn->click ();
          resetScale->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "reset restores the power range");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "reset restores the duration range");
        });

  registry.add (
      "view.zoomClampsAtLimits",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, nullptr };
          view.resize (testViewWidth, testViewHeight);

          auto *powerZoomOut{ zoomButton (view, "powerZoomOutButton") };
          auto *powerZoomIn{ zoomButton (view, "powerZoomInButton") };
          auto *durationZoomIn{ zoomButton (view, "durationZoomInButton") };
          auto *durationZoomOut{ zoomButton (view, "durationZoomOutButton") };
          auto *resetScale{ zoomButton (view, "resetAxisScaleButton") };
          checks.requireTrue (powerZoomOut != nullptr && powerZoomIn != nullptr
                                  && durationZoomIn != nullptr
                                  && durationZoomOut != nullptr
                                  && resetScale != nullptr,
                              "zoom buttons exist");

          // Power: walk down to the floor, then try to go further.
          for (int click{ 0 }; click < clicksToPowerFloor; ++click)
            {
              powerZoomIn->click ();
            }
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          minimumVisiblePower,
                          "power zoom-in stops at the floor");
          powerZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          minimumVisiblePower,
                          "power zoom-in stays at the floor");
          checks.checkTrue (!powerZoomIn->isEnabled (),
                            "power zoom-in is disabled at the floor");
          checks.checkTrue (powerZoomOut->isEnabled (),
                            "power zoom-out stays enabled at the floor");

          // Walk up to the ceiling.
          for (int click{ 0 }; click < clicksFromPowerFloorToCeiling; ++click)
            {
              powerZoomOut->click ();
            }
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          maximumVisiblePower,
                          "power zoom-out stops at the ceiling");
          powerZoomOut->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          maximumVisiblePower,
                          "power zoom-out stays at the ceiling");
          checks.checkTrue (!powerZoomOut->isEnabled (),
                            "power zoom-out is disabled at the ceiling");

          // Duration: the same walk on the time axis.
          for (int click{ 0 }; click < clicksToDurationFloor; ++click)
            {
              durationZoomIn->click ();
            }
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          minimumVisibleDuration,
                          "duration zoom-in stops at the floor");
          durationZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          minimumVisibleDuration,
                          "duration zoom-in stays at the floor");
          checks.checkTrue (!durationZoomIn->isEnabled (),
                            "duration zoom-in is disabled at the floor");
          checks.checkTrue (durationZoomOut->isEnabled (),
                            "duration zoom-out stays enabled at the floor");

          for (int click{ 0 }; click < clicksFromDurationFloorToCeiling;
               ++click)
            {
              durationZoomOut->click ();
            }
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          maximumVisibleDuration,
                          "duration zoom-out stops at the ceiling");
          durationZoomOut->click ();
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          maximumVisibleDuration,
                          "duration zoom-out stays at the ceiling");
          checks.checkTrue (!durationZoomOut->isEnabled (),
                            "duration zoom-out is disabled at the ceiling");

          // Reset re-enables every zoom button.
          resetScale->click ();
          checks.checkTrue (powerZoomIn->isEnabled ()
                                && powerZoomOut->isEnabled ()
                                && durationZoomIn->isEnabled ()
                                && durationZoomOut->isEnabled (),
                            "reset re-enables the zoom buttons");
        });

  registry.add (
      "view.wheelZoomPowerOnLeftEdge",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, nullptr };
          view.resize (testViewWidth, testViewHeight);

          // Scrolling up on the left edge band zooms the power axis in.
          sendWheel (view, leftEdgeProbeX, interiorProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                          defaultMaxPower - powerZoomStep,
                          "wheel up on the left edge zooms power in");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "left-edge scrolling leaves the time axis");

          // Scrolling down zooms out again.
          sendWheel (view, leftEdgeProbeX, interiorProbeY,
                     QPoint{ 0, -wheelNotch });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "wheel down on the left edge zooms power out");

          // A zero delta never zooms.
          sendWheel (view, leftEdgeProbeX, interiorProbeY, QPoint{ 0, 0 });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "a zero wheel delta does not zoom");

          // Inside the plot and in the top area: no zooming.
          sendWheel (view, interiorProbeX, interiorProbeY,
                     QPoint{ 0, wheelNotch });
          sendWheel (view, topAreaProbeX, topAreaProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "scrolling outside the edge bands does not zoom");
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration,
                          "scrolling outside the edge bands leaves both axes");
        });

  registry.add (
      "view.wheelZoomDurationOnBottomEdge",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, nullptr };
          view.resize (testViewWidth, testViewHeight);

          // A plain wheel only offers vertical deltas on the bottom edge;
          // up zooms the time axis in.
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ 0, wheelNotch });
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration - durationZoomStep,
                          "wheel up on the bottom edge zooms time in");
          checks.checkEq (WorkoutViewTests::maxPowerOf (view), defaultMaxPower,
                          "bottom-edge scrolling leaves the power axis");

          // Horizontal scrolling maps onto the time axis directly: right
          // zooms in, left zooms out.
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ wheelNotch, 0 });
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration
                              - (doubleSteps * durationZoomStep),
                          "wheel right on the bottom edge zooms time in");
          sendWheel (view, interiorProbeX, bottomEdgeProbeY,
                     QPoint{ -wheelNotch, 0 });
          checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                          defaultMaxDuration - durationZoomStep,
                          "wheel left on the bottom edge zooms time out");
        });

  registry.add (
      "mainwindow.zoomControlsInWorkoutView",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          auto *view{ fixture.workoutView () };
          if (view == nullptr)
            {
              checks.fail ("workout view exists");
              return;
            }

          auto *powerZoomIn{ zoomButton (*view, "powerZoomInButton") };
          auto *resetScale{ zoomButton (*view, "resetAxisScaleButton") };
          checks.requireTrue (powerZoomIn != nullptr && resetScale != nullptr,
                              "zoom buttons exist in the app's workout view");

          powerZoomIn->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (*view),
                          defaultMaxPower - powerZoomStep,
                          "the app view zooms through its button");
          resetScale->click ();
          checks.checkEq (WorkoutViewTests::maxPowerOf (*view),
                          defaultMaxPower,
                          "reset restores the app view range");
        });
}