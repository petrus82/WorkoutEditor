export module ui_tests;

import std;
import Qt;
import testregistry;
import runner_tests;
import mainwindow;
import workoutmodel;
import workoutview;
import workoutcommon;
import workoutlib;
import interval;
import signal;
import qobjectptr;

namespace
{

using namespace Workouts;

// Test values for the power workouts: FTP, the intensity bounds used by the
// power fixtures and the unit-conversion assertions, and the fixture
// durations in seconds.
struct PowerValues
{
  static constexpr PowerType ftp{ 200 };
  static constexpr PowerType absLower{ 100 };
  static constexpr PowerType absUpper{ 200 };
  static constexpr PowerType subAbsLower{ 110 };
  static constexpr PowerType subAbsUpper{ 210 };
  static constexpr PowerType relLower{ 50 };
  static constexpr PowerType relUpper{ 100 };
  static constexpr PowerType subRelLower{ 60 };
  static constexpr PowerType subRelUpper{ 110 };
  static constexpr std::uint8_t powerZone{ 4 };
  static constexpr std::uint8_t subPowerZone{ 5 };
  // Interval numbering matches the tree's "Interval N" rows.
  static constexpr int intervalOneSeconds{ 60 };
  static constexpr int intervalOneSubSeconds{ 30 };
  static constexpr int intervalTwoSeconds{ 45 };
  static constexpr int intervalThreeSeconds{ 60 };
};

// Test values for the heart-rate workouts: max heart rate, the intensity
// bounds used by the heart-rate fixture and the conversion assertions, and
// the fixture duration in seconds. heartRateZone is the zone those
// conversions land in.
struct HeartRateValues
{
  static constexpr HrType maxHR{ 180 };
  static constexpr HrType absLower{ 135 };
  static constexpr HrType absUpper{ 162 };
  static constexpr HrType relLower{ 75 };
  static constexpr HrType relUpper{ 90 };
  static constexpr HrType heartRateZone{ 3 };
  static constexpr int intervalSeconds{ 60 };
};

// View tests.
const constexpr int testViewWidth{ 800 };
const constexpr int testViewHeight{ 600 };
const constexpr double plotMaxPower{ 300.0 };
const constexpr double plotMaxDuration{ 60.0 };
const constexpr double belowClampFloor{ 5.0 };
const constexpr double clampFloor{ 10.0 };
const constexpr double roundingInput{ 24.0 };
const constexpr double roundedDuration{ 20.0 };

// FTP test (FTP is global state: pick a target guaranteed to differ from
// the spinbox's initial value).
const constexpr int ftpLowTarget{ 250 };
const constexpr int ftpHighTarget{ 300 };

// Sub-interval button test.
const constexpr int subAddIntensity{ 110 };
const constexpr int subAddDuration{ 25 };

// Signal test: the two emissions sum to this.
const constexpr int emissionSum{ 5 };

// Floating-point comparison tolerance for geometry assertions.
const constexpr double comparisonTolerance{ 1e-9 };

// Zone invariant and invalid-zone test.
const constexpr std::ptrdiff_t expectedZoneCount{ 7 };
const constexpr std::uint16_t zoneAboveRange{ 8 };

// Unit-conversion fixtures. Power workout: FTP 200 (PowerValues::ftp),
// interval zero 100-200 W. 100 W is 50 %FTP and lies in power zone 1
// (0-54 %FTP); interval one spans 50-100 %FTP and displays as 100 W in the
// default watts unit. Editing interval zero to 60 %FTP writes 120 W.
const constexpr int topIntervalOnePowerZone{ 1 };
const constexpr std::uint16_t topIntervalTwoDisplayedWatts{ 100 };
const constexpr int editedPercentFtp{ 60 };
const constexpr std::uint16_t editedPercentFtpWatts{ 120 };

// Duration fixtures. 45 s is exactly 0.75 min; 20 s is 0.33 min (a
// repeating decimal), so editing 0.33 min rounds 19.8 s up to 20 s.
const constexpr double durationInMinutes{ 0.75 }; // 45 s
const constexpr double durationMinutesEdit{ 2.5 };
const constexpr int durationMinutesEditSeconds{ 150 };
const constexpr int roundingDurationSeconds{ 20 };
const constexpr double roundingDurationMinutes{ 0.33 };

// Workout-type basis fixtures.
const constexpr int powerUnitCount{ 3 };
const constexpr int heartRateUnitCount{ 3 };
const constexpr int ftpCapacityMin{ 1 };
const constexpr int ftpCapacityMax{ 700 };
const constexpr int heartRateCapacityMin{ 30 };
const constexpr int heartRateCapacityMax{ 250 };
const constexpr int maxHeartRateTarget{ 100 };

// ---- Fixtures ----

// Power workout: three top-level intervals, one per power unit family:
//  0: Watts pair PowerValues::absLower-absUpper / intervalOneSeconds,
//     one sub-interval (subAbsLower-subAbsUpper / intervalOneSubSeconds)
//  1: PercentFTP pair relLower-relUpper / intervalTwoSeconds, one
//     repeat (no subs)
//  2: PowerZone powerZone / intervalThreeSeconds, no children
Workout powerWorkout ()
{
  Workout workout{ "Test workout", "Test notes." };
  workout.setFtp (PowerValues::ftp);

  Interval first{ Intensity{ IntensityPair{ PowerValues::absLower,
                                            PowerValues::absUpper },
                             IntensityUnit::Watts },
                  std::chrono::seconds{ PowerValues::intervalOneSeconds } };
  first.addSubInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                          PowerValues::subAbsUpper },
                           IntensityUnit::Watts },
                std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
  workout.addInterval (std::move (first));

  Interval second{ Intensity{ IntensityPair{ PowerValues::relLower,
                                             PowerValues::relUpper },
                              IntensityUnit::PercentFTP },
                   std::chrono::seconds{ PowerValues::intervalTwoSeconds } };
  second.addRepeat (Repeat{ .begin = -1, .end = -1, .times = 3 });
  workout.addInterval (std::move (second));

  Interval third{ Intensity{ PowerValues::powerZone,
                             IntensityUnit::PowerZone },
                  std::chrono::seconds{ PowerValues::intervalThreeSeconds } };
  workout.addInterval (std::move (third));

  return workout;
}

// Heart-rate conversion fixture: one HeartRateBPM pair interval
// (absLower-absUpper). The max heart rate is global state the test sets
// separately.
Workout heartRateWorkout ()
{
  Workout workout{ "HR workout", "Heart-rate conversion fixture." };
  workout.addInterval (
      Interval{ Intensity{ IntensityPair{ HeartRateValues::absLower,
                                          HeartRateValues::absUpper },
                           IntensityUnit::HeartRateBPM },
                std::chrono::seconds{ HeartRateValues::intervalSeconds } });
  return workout;
}

// ---- Helpers ----

void selectRow (QTreeView &view, const QModelIndex &index)
{
  view.selectionModel ()->select (index, QItemSelectionModel::ClearAndSelect
                                             | QItemSelectionModel::Rows);
}

bool nearlyEqual (double left, double right)
{ return std::abs (left - right) < comparisonTolerance; }

QAction *findActionByText (const QObject &parent, const QString &text)
{
  const auto actions{ parent.findChildren<QAction *> () };
  for (auto *action : actions)
    {
      if (action->text ().contains (text))
        {
          return action;
        }
    }
  return nullptr;
}

// Locates the combo-box item whose data carries the given intensity unit.
// Mirrors the data construction used by the toolbar combo (the underlying
// enum value wrapped in a QVariant).
int intensityUnitIndex (QComboBox &box, Workouts::IntensityUnit unit)
{ return box.findData (QVariant::fromValue (std::to_underlying (unit))); }

// Clicks a visible message-box button (Yes/No) via its internal button box.
// Used from a zero-delay timer armed before a blocking modal dialog is
// triggered, so the headless runner can answer confirmation dialogs (the
// timer fires inside the dialog's event loop). Reports whether a dialog
// with that button was actually found.
bool clickVisibleMessageBox (QDialogButtonBox::StandardButton button)
{
  for (QWidget *widget : QApplication::topLevelWidgets ())
    {
      auto *box{ qobject_cast<QMessageBox *> (widget) };
      if (box == nullptr || !box->isVisible ())
        {
          continue;
        }
      auto *buttonBox{ box->findChild<QDialogButtonBox *> () };
      if (buttonBox == nullptr)
        {
          return false;
        }
      auto *buttonWidget{ buttonBox->button (button) };
      if (buttonWidget == nullptr)
        {
          return false;
        }
      buttonWidget->click ();
      return true;
    }
  return false;
}

// Switches the workout type combo to heart-rate basis, answering any
// confirmation dialog with the given button via a zero-delay timer (the
// timer fires inside the modal dialog's event loop). Returns whether a
// dialog was actually shown.
bool switchWorkoutType (MainWindowUI &window,
                        QDialogButtonBox::StandardButton button)
{
  auto *typeBox{ MainWindowUITests::workoutTypeBox (window) };
  auto dialogSeen{ std::make_shared<bool> (false) };
  QTimer::singleShot (0, [dialogSeen, button]
                        { *dialogSeen = clickVisibleMessageBox (button); });
  typeBox->setCurrentIndex (1);
  return *dialogSeen;
}
} // namespace

// Registers the workout-wide unit and type-basis tests. Split out of
// registerUiTests to keep its cognitive complexity in check; called at the
// end of registerUiTests so registration order is preserved.
void registerWorkoutUnitTests ();

/**
 * @brief Registers all UI tests. Called explicitly by the runner (no
 * static-initializer self-registration) so linkage order cannot drop tests.
 */
export void registerUiTests ()
{
  auto &registry = testing::Registry::instance ();

  registerRunnerTests ();

  // Regression guard: the WorkoutModel constructor must forward its parent
  // to the QStandardItemModel base. Dropping the parent leaves the model
  // orphaned — it is never deleted with the window. The parent assertion
  // catches that in any build; the construct-and-destroy path additionally
  // lets LSan flag the leak in sanitizer builds.
  registry.add ("model.parentForwarding",
                [] (testing::FailureCollector &checks)
                  {
                    auto workout{ powerWorkout () };
                    QMainWindow window;
                    auto *model = getQtObjectPtr<WorkoutModel> (
                        &workout, Colors::zoneColors, &window);
                    checks.checkTrue (
                        model->parent () == &window,
                        "model is parented to the given QObject");

                    auto *tree = getQtObjectPtr<QTreeView> (&window);
                    tree->setModel (model);
                    checks.checkTrue (tree != nullptr, "tree view created");

                    // window, model and tree are destroyed at scope end; the
                    // model must be freed with the window (no leak under
                    // LSan).
                  });

  // ---- Test 1: model tree structure ----
  registry.add (
      "model.treeStructure",
      [] (testing::FailureCollector &checks)
        {
          auto workout{ powerWorkout () };
          WorkoutModel model{ &workout, Colors::zoneColors };

          checks.checkEq (model.rowCount (), 3, "three top-level rows");
          checks.checkEq (
              model.data (model.index (0, 0), Qt::DisplayRole).toString (),
              QStringLiteral ("Interval 1"), "first row text");
          checks.checkEq (
              model.data (model.index (1, 0), Qt::DisplayRole).toString (),
              QStringLiteral ("Interval 2"), "second row text");
          checks.checkEq (
              model.data (model.index (2, 0), Qt::DisplayRole).toString (),
              QStringLiteral ("Interval 3"), "third row text");

          // Interval 0 carries one sub-interval row.
          checks.checkEq (model.rowCount (model.index (0, 0)), 1,
                          "one sub-interval row under interval 1");
          checks.checkEq (model
                              .data (model.index (0, 0, model.index (0, 0)),
                                     Qt::DisplayRole)
                              .toString (),
                          QStringLiteral ("Interval 1"), "first sub row text");

          // Interval 1 carries one repeat row.
          checks.checkEq (model.rowCount (model.index (1, 0)), 1,
                          "one repeat row under interval 2");
          checks.checkEq (model
                              .data (model.index (0, 0, model.index (1, 0)),
                                     Qt::DisplayRole)
                              .toString (),
                          QStringLiteral ("Repeat 3x"), "repeat row text");

          // Interval 2 has no children.
          checks.checkEq (model.rowCount (model.index (2, 0)), 0,
                          "no children under interval 3");
        });

  // ---- Test 2: path round-trip ----
  registry.add (
      "model.pathRoundTrip",
      [] (testing::FailureCollector &checks)
        {
          auto workout{ powerWorkout () };
          const auto &intervals{ workout.getIntervals () };
          WorkoutModel model{ &workout, Colors::zoneColors };

          std::size_t row{ 0 };
          for (const auto &interval : intervals)
            {
              const auto index{ model.index (static_cast<int> (row), 0) };
              auto *item{ model.itemFromIndex (index) };
              checks.checkTrue (item != nullptr, "item exists");
              checks.checkTrue (
                  model.getInterval (item) == &interval,
                  std::format ("getInterval matches interval {}", row));
              checks.checkEq (WorkoutModel::pathOf (item),
                              std::vector<std::size_t>{ row },
                              std::format ("pathOf row {}", row));
              checks.checkEq (WorkoutModel::nodeType (item),
                              NodeType::IntervalType,
                              std::format ("nodeType row {}", row));
              ++row;
            }

          // Sub-interval round-trip via the library locator.
          auto *subItem
              = model.itemFromIndex (model.index (0, 0, model.index (0, 0)));
          checks.checkTrue (subItem != nullptr, "sub item exists");
          checks.checkEq (WorkoutModel::pathOf (subItem),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "sub interval path");
          const auto resolved
              = workout.intervalAt (std::vector<std::size_t>{ 0, 0 });
          checks.checkTrue (resolved.has_value (),
                            "intervalAt resolves the sub path");
          if (resolved)
            {
              checks.checkTrue (model.getInterval (subItem)
                                    == resolved.value (),
                                "getInterval matches the sub interval");
            }

          // itemForInterval walks back to the same item.
          checks.checkTrue (
              model.itemForInterval (&*std::next (intervals.begin ()))
                  == model.itemFromIndex (model.index (1, 0)),
              "itemForInterval finds the second top-level interval");

          // Null and invalid inputs.
          checks.checkTrue (
              model.getInterval (static_cast<QStandardItem *> (nullptr))
                  == nullptr,
              "null item yields null interval");
          checks.checkTrue (model.getInterval (QModelIndex{}) == nullptr,
                            "invalid index yields null interval");
          checks.checkTrue (model.itemForInterval (nullptr) == nullptr,
                            "null interval yields null item");
          checks.checkTrue (WorkoutModel::pathOf (nullptr).empty (),
                            "null item has empty path");
        });

  // ---- Test 3: zone colour invariant and mapping ----
  registry.add (
      "model.zoneColors",
      [] (testing::FailureCollector &checks)
        {
          checks.checkEq (Colors::zoneColors.size (), Colors::powerZoneCount,
                          "zone colour count matches the zone count");
          checks.checkEq (Colors::powerZoneCount, expectedZoneCount,
                          "exactly seven power zones");

          auto workout{ powerWorkout () };
          WorkoutModel model{ &workout, Colors::zoneColors };

          // The PowerZone interval is the third top-level row; the model
          // derives the row colour from the intensity's power zone.
          const auto index{ model.index (2, 0) };
          const auto decoration
              = model.data (index, Qt::DecorationRole).value<QColor> ();
          const auto expected{ Colors::zoneColors.at (
              static_cast<int> (PowerValues::powerZone) - 1) };
          checks.checkTrue (
              decoration == expected,
              std::format ("power zone {} maps to its colour",
                           static_cast<int> (PowerValues::powerZone)));
        });

  // ---- Test 4: repeat rows carry repeat metadata ----
  registry.add (
      "model.repeatRows",
      [] (testing::FailureCollector &checks)
        {
          auto workout{ powerWorkout () };
          WorkoutModel model{ &workout, Colors::zoneColors };

          const auto repeatIndex{ model.index (0, 0, model.index (1, 0)) };
          auto *repeatItem{ model.itemFromIndex (repeatIndex) };
          checks.checkTrue (repeatItem != nullptr, "repeat item exists");
          checks.checkEq (WorkoutModel::nodeType (repeatItem),
                          NodeType::RepeatType, "repeat node type");
          checks.checkEq (
              model.data (repeatIndex, Qt::DisplayRole).toString (),
              QStringLiteral ("Repeat 3x"), "repeat display text");
          // The repeat row carries its parent interval's path.
          checks.checkEq (WorkoutModel::pathOf (repeatItem),
                          (std::vector<std::size_t>{ 1 }),
                          "repeat row carries the parent path");
        });

  // ---- Test 5: onDataChanged recursion guard (ASan/LSan smoke) ----
  registry.add ("model.recursionGuard",
                [] (testing::FailureCollector &checks)
                  {
                    auto workout{ powerWorkout () };
                    WorkoutModel model{ &workout, Colors::zoneColors };

                    // onDataChanged() clears and rebuilds; clear() re-emits
                    // dataChanged, which would re-enter without the guard.
                    // Repeated rebuilds must stay intact and never overflow.
                    model.onDataChanged ();
                    model.onDataChanged ();
                    model.reload (&workout);
                    model.onDataChanged ();

                    checks.checkEq (model.rowCount (), 3,
                                    "tree intact after repeated rebuilds");
                    checks.checkEq (model.rowCount (model.index (0, 0)), 1,
                                    "sub row intact after rebuild");
                    checks.checkEq (model.rowCount (model.index (1, 0)), 1,
                                    "repeat row intact after rebuild");
                  });

  // ---- Test 7: plot area and axis mapping ----
  registry.add (
      "view.plotMapping",
      [] (testing::FailureCollector &checks)
        {
          auto workout{ powerWorkout () };
          WorkoutView view{ &workout, nullptr };
          view.resize (testViewWidth, testViewHeight);
          view.setMaxPower (plotMaxPower);
          view.setMaxDuration (plotMaxDuration);

          const QRectF area{ view.plotArea () };
          checks.checkTrue (area.width () > 0, "plot area has width");
          checks.checkTrue (area.height () > 0, "plot area has height");
          checks.checkTrue (nearlyEqual (view.getX (0), area.left ()),
                            "getX(0) maps to the left edge");
          checks.checkTrue (
              nearlyEqual (view.getX (plotMaxDuration), area.right ()),
              "getX(maxDuration) maps to the right edge");
          checks.checkTrue (nearlyEqual (view.getY (0), area.bottom ()),
                            "getY(0) maps to the bottom edge");
          checks.checkTrue (
              nearlyEqual (view.getY (plotMaxPower), area.top ()),
              "getY(maxPower) maps to the top edge");
        });

  // ---- Test 8: setter clamping ----
  registry.add ("view.setterClamping",
                [] (testing::FailureCollector &checks)
                  {
                    auto workout{ powerWorkout () };
                    WorkoutView view{ &workout, nullptr };

                    view.setMaxPower (belowClampFloor);
                    checks.checkEq (WorkoutViewTests::maxPowerOf (view),
                                    clampFloor, "maxPower clamped to 10");
                    view.setPowerStep (belowClampFloor);
                    checks.checkEq (WorkoutViewTests::powerStepOf (view),
                                    clampFloor, "powerStep clamped to 10");
                    view.setDurationStep (belowClampFloor);
                    checks.checkEq (WorkoutViewTests::durationStepOf (view),
                                    clampFloor, "durationStep clamped to 10");

                    // Step is 10 now: the input rounds down to a multiple.
                    view.setMaxDuration (roundingInput);
                    checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                                    roundedDuration,
                                    "maxDuration rounds to a step multiple");
                    view.setMaxDuration (2);
                    checks.checkEq (WorkoutViewTests::maxDurationOf (view),
                                    clampFloor, "maxDuration clamped to 10");
                  });

  // ---- Test 9: main window smoke ----
  registry.add (
      "mainwindow.smoke",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };

          checks.checkTrue (window->findChild<QMenuBar *> () != nullptr,
                            "menu bar exists");
          checks.checkTrue (window->findChild<QToolBar *> () != nullptr,
                            "toolbar exists");
          checks.checkTrue (window->findChild<QSplitter *> () != nullptr,
                            "splitter exists");
          checks.checkTrue (window->findChild<QTreeView *> () != nullptr,
                            "tree view exists");
          checks.checkTrue (window->findChild<QStackedWidget *> () != nullptr,
                            "right panel stack exists");
          // WorkoutView has no Q_OBJECT, so it is located through
          // the test hook rather than findChild.
          checks.checkTrue (MainWindowUITests::workoutView (*window)
                                != nullptr,
                            "workout view exists");

          const auto actions{ window->findChildren<QAction *> () };
          checks.checkTrue (!actions.isEmpty (), "actions exist");
          checks.checkTrue (
              findActionByText (*window, QStringLiteral ("&Open..."))
                  != nullptr,
              "open action exists");
          checks.checkTrue (
              findActionByText (*window, QStringLiteral ("&Save")) != nullptr,
              "save action exists");
          checks.checkTrue (
              findActionByText (*window, QStringLiteral ("&Add Interval"))
                  != nullptr,
              "add interval action exists");
          checks.checkTrue (
              findActionByText (*window, QStringLiteral ("&Remove Interval"))
                  != nullptr,
              "remove interval action exists");

          auto *stack{ MainWindowUITests::panelStack (*window) };
          checks.checkTrue (stack != nullptr, "panel stack reachable");
          checks.checkTrue (stack->currentWidget () == stack->widget (0),
                            "initial view shown first");
        });

  // ---- Test 10: FTP spinbox updates the workout ----
  registry.add (
      "mainwindow.ftpUpdate",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          auto *ftpSpin{ MainWindowUITests::ftpSpinBox (*window) };
          checks.checkTrue (ftpSpin != nullptr, "FTP spinbox exists");

          const int initialFtp{ ftpSpin->value () };
          const int targetFtp
              = initialFtp == ftpLowTarget ? ftpHighTarget : ftpLowTarget;
          ftpSpin->setValue (targetFtp);

          checks.checkEq (static_cast<int> (
                              MainWindowUITests::workout (*window)->getFtp ()),
                          targetFtp, "workout FTP updated");
          checks.checkEq (ftpSpin->value (), targetFtp,
                          "spinbox shows the new FTP");
          checks.checkTrue (MainWindowUITests::workoutView (*window)
                                != nullptr,
                            "view survived the repaint");
        });

  // ---- Test 11: view interval selection drives the panel ----
  registry.add (
      "mainwindow.viewSelection",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          const auto &intervals
              = MainWindowUITests::workout (*window)->getIntervals ();

          // Selecting the second top-level interval from the view.
          MainWindowUITests::workoutView (*window)
              ->intervalSelected ()
              .emitSignal (&*std::next (intervals.begin ()));

          checks.checkEq (
              MainWindowUITests::panelStack (*window)->currentIndex (),
              MainWindowUITests::intervalPanelIndex (),
              "stack switched to the interval panel");
          checks.checkEq (MainWindowUITests::selectedPath (*window),
                          (std::vector<std::size_t>{ 1 }),
                          "selection path set");
          checks.checkEq (MainWindowUITests::selectedNodeType (*window),
                          NodeType::IntervalType, "node type is interval");
          checks.checkTrue (!MainWindowUITests::treeView (*window)
                                 ->selectionModel ()
                                 ->selectedIndexes ()
                                 .isEmpty (),
                            "tree row selected");

          // Toggling off (nullptr) clears the selection.
          MainWindowUITests::workoutView (*window)
              ->intervalSelected ()
              .emitSignal (nullptr);
          checks.checkTrue (MainWindowUITests::selectedPath (*window).empty (),
                            "selection cleared");
          auto *stack{ MainWindowUITests::panelStack (*window) };
          checks.checkTrue (stack->currentWidget () == stack->widget (0),
                            "stack back on the initial view");
        });

  // ---- Test 12: tree selection populates the interval panel ----
  registry.add (
      "mainwindow.treeSelection",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };

          // Top-level row 1: relLower-relUpper %FTP / intervalTwoSeconds;
          // the panel shows the low target converted to the default unit.
          selectRow (*tree, model->index (1, 0));
          checks.checkEq (MainWindowUITests::selectedPath (*window),
                          (std::vector<std::size_t>{ 1 }),
                          "path from tree selection");
          checks.checkEq (MainWindowUITests::selectedNodeType (*window),
                          NodeType::IntervalType, "node type is interval");
          checks.checkEq (
              MainWindowUITests::intensityValue (*window)->value (),
              topIntervalTwoDisplayedWatts, "intensity populated");
          checks.checkEq (MainWindowUITests::durationValue (*window)->value (),
                          PowerValues::intervalTwoSeconds,
                          "duration populated");

          // Sub-interval row {0, 0}: subAbsLower-subAbsUpper /
          // intervalOneSubSeconds.
          selectRow (*tree, model->index (0, 0, model->index (0, 0)));
          checks.checkEq (MainWindowUITests::selectedPath (*window),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "sub interval path");
          checks.checkEq (
              MainWindowUITests::intensityValue (*window)->value (),
              PowerValues::subAbsLower, "sub intensity populated");
          checks.checkEq (MainWindowUITests::durationValue (*window)->value (),
                          PowerValues::intervalOneSubSeconds,
                          "sub duration populated");

          // Repeat row: every editing control disabled.
          selectRow (*tree, model->index (0, 0, model->index (1, 0)));
          checks.checkEq (MainWindowUITests::selectedNodeType (*window),
                          NodeType::RepeatType, "repeat node type");
          checks.checkTrue (
              !MainWindowUITests::addSubIntervalButton (*window)->isEnabled (),
              "add sub disabled on repeat row");
          checks.checkTrue (
              !MainWindowUITests::removeSubIntervalButton (*window)
                   ->isEnabled (),
              "remove sub disabled on repeat row");
          checks.checkTrue (
              !MainWindowUITests::removeIntervalAction (*window)->isEnabled (),
              "remove interval disabled on repeat row");
        });

  // ---- Test 13: interval add/remove buttons and button states ----
  registry.add (
      "mainwindow.subIntervalButtons",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };
          auto *removeIntervalAction
              = MainWindowUITests::removeIntervalAction (*window);

          // Top-level add/remove via the toolbar actions.
          auto *addIntervalAction
              = findActionByText (*window, QStringLiteral ("&Add Interval"));
          checks.checkTrue (addIntervalAction != nullptr,
                            "add interval action found");
          addIntervalAction->trigger ();
          checks.checkEq (
              MainWindowUITests::workout (*window)->getIntervals ().size (), 4,
              "top-level interval added");
          checks.checkEq (MainWindowUITests::selectedPath (*window),
                          (std::vector<std::size_t>{ 3 }),
                          "new top-level row selected");
          checks.checkTrue (removeIntervalAction->isEnabled (),
                            "remove interval enabled for top-level");

          removeIntervalAction->trigger ();
          checks.checkEq (
              MainWindowUITests::workout (*window)->getIntervals ().size (), 3,
              "top-level interval removed");
          checks.checkTrue (MainWindowUITests::selectedPath (*window).empty (),
                            "selection cleared after remove");

          // Sub-interval add on interval 0 (one sub-interval).
          selectRow (*tree, model->index (0, 0));
          checks.checkTrue (
              MainWindowUITests::addSubIntervalButton (*window)->isEnabled (),
              "add sub enabled for interval");
          checks.checkTrue (
              !MainWindowUITests::removeSubIntervalButton (*window)
                   ->isEnabled (),
              "remove sub disabled at top level");

          MainWindowUITests::subIntervalIntensity (*window)->setValue (
              subAddIntensity);
          MainWindowUITests::subIntervalDuration (*window)->setValue (
              subAddDuration);
          MainWindowUITests::addSubIntervalButton (*window)->click ();

          const auto &intervals
              = MainWindowUITests::workout (*window)->getIntervals ();
          checks.checkEq ((*intervals.begin ()).getSubIntervals ().size (), 2,
                          "sub-interval added");
          checks.checkEq (model->rowCount (model->index (0, 0)), 2,
                          "tree rows grew");

          // Select the new sub-interval {0, 1} and remove it.
          selectRow (*tree, model->index (1, 0, model->index (0, 0)));
          checks.checkEq (MainWindowUITests::selectedPath (*window),
                          (std::vector<std::size_t>{ 0, 1 }),
                          "sub row selected");
          checks.checkTrue (
              MainWindowUITests::removeSubIntervalButton (*window)
                  ->isEnabled (),
              "remove sub enabled for sub row");
          checks.checkTrue (!removeIntervalAction->isEnabled (),
                            "remove interval disabled for sub row");
          MainWindowUITests::removeSubIntervalButton (*window)->click ();

          const auto intervalsAfterRemoval
              = MainWindowUITests::workout (*window)->getIntervals ();
          checks.checkEq (
              (*intervalsAfterRemoval.begin ()).getSubIntervals ().size (), 1,
              "sub-interval removed");
          checks.checkTrue (MainWindowUITests::selectedPath (*window).empty (),
                            "selection cleared after sub remove");
        });

  // Custom Signal emission only; Qt's own connection lifetime is not an
  // editor behavior test.
  registry.add ("signal.emission",
                [] (testing::FailureCollector &checks)
                  {
                    struct Counter
                    {
                      int calls{ 0 };
                      void handle (int value) { calls += value; }
                    };
                    Signal<int> signal;
                    Counter counter;
                    signal.connect (&counter, &Counter::handle);
                    signal.emitSignal (2);
                    signal.emitSignal (3);
                    checks.checkEq (counter.calls, emissionSum,
                                    "both emissions delivered");
                  });

  // ---- Test 15b: invalid power-zone rejection ----
  registry.add (
      "file.invalidZoneRejection",
      [] (testing::FailureCollector &checks)
        {
          // Files cannot carry out-of-range zones through the plan
          // format (PowerZone is normalised to Watts on write), so
          // the validation is exercised on in-memory workouts — the
          // same check openFile runs before loading.
          auto window{ std::make_unique<MainWindowUI> () };

          auto valid{ powerWorkout () };
          checks.checkTrue (
              MainWindowUITests::validatePowerZones (*window, valid)
                  .has_value (),
              "valid power zones accepted");

          auto invalid{ powerWorkout () };
          // Inject the out-of-range zones into the PowerZone interval
          // (third top-level row).
          const auto target
              = invalid.intervalAt (std::vector<std::size_t>{ 2 });
          checks.checkTrue (target.has_value (),
                            "intervalAt resolves the target");
          if (target)
            {
              target.value ()->setIntensity (Workouts::Intensity{
                  Workouts::IntensityPair{ zoneAboveRange, zoneAboveRange },
                  Workouts::IntensityUnit::PowerZone });
            }
          const auto zoneTooHigh
              = MainWindowUITests::validatePowerZones (*window, invalid);
          checks.checkTrue (!zoneTooHigh, "zone 8 rejected");
          if (!zoneTooHigh)
            {
              checks.checkTrue (zoneTooHigh.error ().contains ("out of range"),
                                "error message mentions the range");
            }

          const auto sameTarget
              = invalid.intervalAt (std::vector<std::size_t>{ 2 });
          if (sameTarget)
            {
              sameTarget.value ()->setIntensity (Workouts::Intensity{
                  Workouts::IntensityPair{ static_cast<std::uint16_t> (0),
                                           static_cast<std::uint16_t> (0) },
                  Workouts::IntensityUnit::PowerZone });
            }
          checks.checkTrue (
              !MainWindowUITests::validatePowerZones (*window, invalid),
              "zone 0 rejected");
        });

  registry.add (
      "view.logicalSegments",
      [] (testing::FailureCollector &checks)
        {
          using namespace Workouts;
          Workout workout{ "View regression", "Logical segment geometry." };
          workout.setFtp (200);

          Interval parent{ Intensity{ IntensityPair{ 100, 200 },
                                      IntensityUnit::Watts },
                           std::chrono::seconds{ 60 } };
          parent.addSubInterval (Interval{
              Intensity{ IntensityPair{ 200, 300 }, IntensityUnit::Watts },
              std::chrono::seconds{ 30 } });
          workout.addInterval (std::move (parent));

          Interval repeated{ Intensity{ IntensityPair{ 150, 250 },
                                        IntensityUnit::Watts },
                             std::chrono::seconds{ 45 } };
          repeated.addRepeat (Repeat{ .begin = -1, .end = -1, .times = 3 });
          workout.addInterval (std::move (repeated));

          WorkoutView view{ &workout, nullptr };
          view.resize (800, 600);
          view.setMaxPower (300);
          view.setMaxDuration (10);
          view.show ();
          QImage image{ view.size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view.render (&image);

          struct SelectionReceiver
          {
            const Interval *selected{ nullptr };
            void handle (const Interval *interval) { selected = interval; }
          } receiver;
          view.intervalSelected ().connect (&receiver,
                                            &SelectionReceiver::handle);

          const auto intervals{ workout.getIntervals () };
          checks.requireEq (intervals.size (), std::size_t{ 2 },
                            "two top-level intervals");
          checks.requireEq (intervals[0].getSubIntervals ().size (),
                            std::size_t{ 1 }, "one direct sub-interval");

          const auto click = [&view] (double minute, double watts)
            {
              // Independent geometry: the view uses 50 px left/bottom margins,
              // a 100 px top margin, and a 10 px right padding at this size.
              constexpr double left{ 50.0 };
              constexpr double right{ 790.0 };
              constexpr double top{ 100.0 };
              constexpr double bottom{ 550.0 };
              constexpr double maximumMinutes{ 10.0 };
              constexpr double maximumWatts{ 300.0 };
              const double x{ left
                              + (right - left) * minute / maximumMinutes };
              const double y{ bottom - (bottom - top) * watts / maximumWatts };
              QMouseEvent event{ QEvent::MouseButtonPress, QPointF{ x, y },
                                 QPointF{ x, y },          Qt::LeftButton,
                                 Qt::LeftButton,           Qt::NoModifier };
              QApplication::sendEvent (&view, &event);
            };

          click (0.5, 100);
          checks.checkTrue (receiver.selected == &intervals[0],
                            "parent interval is hit at its interior");
          click (1.25, 200);
          checks.checkTrue (receiver.selected
                                == &intervals[0].getSubIntervals ()[0],
                            "sub-interval is hit at its interior");
          click (1.75, 150);
          checks.checkTrue (receiver.selected == &intervals[1],
                            "repeated interval is hit in its first block");
          click (9.5, 150);
          checks.checkTrue (receiver.selected == nullptr,
                            "click beyond the logical duration misses");
        });

  registry.add (
      "view.selectionLifetime",
      [] (testing::FailureCollector &checks)
        {
          using namespace Workouts;
          Workout workout{ "Selection regression", "Duplicate intervals." };
          workout.setFtp (200);
          for (int index{ 0 }; index < 2; ++index)
            {
              static_cast<void> (index);
              workout.addInterval (Interval{
                  Intensity{ IntensityPair{ 100, 200 }, IntensityUnit::Watts },
                  std::chrono::seconds{ 60 } });
            }

          WorkoutView view{ &workout, nullptr };
          view.resize (800, 600);
          view.setMaxPower (300);
          view.setMaxDuration (2);
          view.show ();
          const auto intervals{ workout.getIntervals () };
          checks.requireEq (intervals.size (), std::size_t{ 2 },
                            "duplicate fixture has two intervals");

          constexpr double left{ 50.0 };
          constexpr double right{ 790.0 };
          constexpr double top{ 100.0 };
          constexpr double bottom{ 550.0 };
          const double x{ left + (right - left) * 1.5 / 10.0 };
          const double y{ bottom - (bottom - top) * 100.0 / 300.0 };
          QMouseEvent event{ QEvent::MouseButtonPress, QPointF{ x, y },
                             QPointF{ x, y },          Qt::LeftButton,
                             Qt::LeftButton,           Qt::NoModifier };
          QApplication::sendEvent (&view, &event);
          checks.checkTrue (WorkoutViewTests::selectedInterval (view)
                                == &intervals[1],
                            "selection uses the clicked interval identity");

          Workout replacement{ "Replacement", "Different workout." };
          replacement.addInterval (Interval{
              Intensity{ IntensityPair{ 100, 200 }, IntensityUnit::Watts },
              std::chrono::seconds{ 60 } });
          view.reload (&replacement);
          checks.checkTrue (
              WorkoutViewTests::selectedInterval (view) == nullptr,
              "reload clears selection from the previous workout");
          QImage image{ view.size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view.render (&image);
        });

  registry.add ("model.nullWorkout",
                [] (testing::FailureCollector &checks)
                  {
                    WorkoutModel model{ nullptr, Colors::zoneColors };
                    checks.checkEq (model.rowCount (), 0,
                                    "null workout produces an empty model");
                    model.reload (nullptr);
                    checks.checkEq (model.rowCount (), 0,
                                    "reloading a null workout stays empty");
                  });

  registry.add (
      "mainwindow.intensityPairPreservation",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };
          selectRow (*tree, model->index (0, 0));

          auto *unitBox{ MainWindowUITests::intensityUnitBox (*window) };
          const int percentIndex{ intensityUnitIndex (
              *unitBox, Workouts::IntensityUnit::PercentFTP) };
          checks.requireTrue (percentIndex >= 0,
                              "percent-FTP unit item exists");
          unitBox->setCurrentIndex (percentIndex);

          const auto selected
              = MainWindowUITests::workout (*window)->intervalAt (
                  std::vector<std::size_t>{ 0 });
          checks.requireTrue (selected.has_value (),
                              "selected interval remains available");
          const auto convertedIntensity{ selected.value ()->getIntensity () };
          checks.checkEq (convertedIntensity.getTarget (Workouts::Level::Low),
                          50, "low target converts to percent FTP");
          checks.checkEq (convertedIntensity.getTarget (Workouts::Level::High),
                          100, "high target is preserved during conversion");

          MainWindowUITests::intensityValue (*window)->setValue (60);
          const auto editedIntensity{ selected.value ()->getIntensity () };
          checks.checkEq (editedIntensity.getTarget (Workouts::Level::Low), 60,
                          "edit updates the low target");
          checks.checkEq (editedIntensity.getTarget (Workouts::Level::High),
                          100, "edit preserves the high target");
        });

  registry.add (
      "file.nestedHighZoneRejection",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          auto invalid{ powerWorkout () };
          const auto target
              = invalid.intervalAt (std::vector<std::size_t>{ 0, 0 });
          checks.requireTrue (target.has_value (), "nested interval exists");
          target.value ()->setIntensity (Workouts::Intensity{
              Workouts::IntensityPair{ 1, zoneAboveRange },
              Workouts::IntensityUnit::PowerZone });
          checks.checkTrue (
              !MainWindowUITests::validatePowerZones (*window, invalid),
              "high-only-invalid nested power zone is rejected");
        });

  registerWorkoutUnitTests ();
}

void registerWorkoutUnitTests ()
{
  auto &registry = testing::Registry::instance ();

  // ---- Test 16: unit controls live in the toolbar ----
  registry.add (
      "mainwindow.unitControlsInToolbar",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          auto *toolBar{ window->findChild<QToolBar *> () };
          checks.checkTrue (toolBar != nullptr, "toolbar exists");

          auto *typeBox{ MainWindowUITests::workoutTypeBox (*window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (*window) };
          auto *durationBox{ MainWindowUITests::durationUnitBox (*window) };
          auto *capacitySpin{ MainWindowUITests::ftpSpinBox (*window) };
          checks.checkTrue (typeBox != nullptr
                                && toolBar->isAncestorOf (typeBox),
                            "workout type combo is in the toolbar");
          checks.checkTrue (intensityBox != nullptr
                                && toolBar->isAncestorOf (intensityBox),
                            "intensity unit combo is in the toolbar");
          checks.checkTrue (durationBox != nullptr
                                && toolBar->isAncestorOf (durationBox),
                            "duration unit combo is in the toolbar");
          checks.checkTrue (capacitySpin != nullptr
                                && toolBar->isAncestorOf (capacitySpin),
                            "capacity spinbox is in the toolbar");

          // The interval panel no longer carries a "Units" group box.
          for (auto *group : window->findChildren<QGroupBox *> ())
            {
              checks.checkTrue (!group->title ().contains ("Units"),
                                "no Units group box remains");
            }
        });

  // ---- Test 17: intensity unit conversion via workoutlib ----
  registry.add (
      "mainwindow.intensityUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };
          auto *intensitySpin{ MainWindowUITests::intensityValue (*window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (*window) };
          auto *workout{ MainWindowUITests::workout (*window) };

          selectRow (*tree, model->index (0, 0));
          checks.checkEq (intensitySpin->value (), PowerValues::absLower,
                          "watts shown by default");
          checks.checkTrue (intensitySpin->suffix ().contains ("Watt"),
                            "suffix follows the unit");

          // 100 W at FTP 200 is 50 %FTP (getPercentFTP).
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PercentFTP));
          checks.checkEq (intensitySpin->value (), PowerValues::relLower,
                          "100 W converts to 50 %FTP");
          checks.checkTrue (intensitySpin->suffix ().contains ("%"),
                            "suffix follows the unit");
          const auto &intensity
              = workout->intervalAt (std::vector<std::size_t>{ 0 })
                    .value ()
                    ->getIntensity ();
          checks.checkEq (intensity.getTarget (Workouts::Level::Low),
                          PowerValues::relLower,
                          "model stores the converted value");
          checks.checkEq (intensity.getType (),
                          Workouts::IntensityUnit::PercentFTP,
                          "model unit follows the combo");

          // Switching back converts through getWatts: 50 %FTP -> 100 W.
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::Watts));
          checks.checkEq (intensitySpin->value (), PowerValues::absLower,
                          "50 %FTP converts back to 100 W");
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 0 })
                              .value ()
                              ->getIntensity ()
                              .getTarget (Workouts::Level::Low),
                          PowerValues::absLower, "model stores watts again");

          // 100 W is power zone 1: 50 %FTP lies in the 0-54 %FTP band
          // (getPowerZone). Zone -> watts is lossy (zone lower bound), so the
          // edit step below sets its value explicitly.
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PowerZone));
          checks.checkEq (intensitySpin->value (), topIntervalOnePowerZone,
                          "100 W is power zone 1");

          // Editing in %FTP writes through; the watts display converts.
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PercentFTP));
          intensitySpin->setValue (editedPercentFtp);
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 0 })
                              .value ()
                              ->getIntensity ()
                              .getTarget (Workouts::Level::Low),
                          editedPercentFtp, "60 %FTP written to the model");
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::Watts));
          checks.checkEq (intensitySpin->value (), editedPercentFtpWatts,
                          "60 %FTP displays as 120 W");

          // The sub-interval input converts too: 100 W -> 50 %FTP.
          auto *subIntensitySpin
              = MainWindowUITests::subIntervalIntensity (*window);
          subIntensitySpin->setValue (PowerValues::absLower);
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PercentFTP));
          checks.checkEq (subIntensitySpin->value (), PowerValues::relLower,
                          "sub-interval input converts to %FTP");
        });

  // ---- Test 18: duration unit conversion (fractional minutes) ----
  registry.add (
      "mainwindow.durationUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          MainWindowUITests::loadWorkout (*window, powerWorkout ());
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };
          auto *durationSpin{ MainWindowUITests::durationValue (*window) };
          auto *durationBox{ MainWindowUITests::durationUnitBox (*window) };
          auto *workout{ MainWindowUITests::workout (*window) };

          // Interval 1 lasts 45 seconds.
          selectRow (*tree, model->index (1, 0));
          checks.checkEq (durationSpin->value (),
                          PowerValues::intervalTwoSeconds,
                          "seconds shown by default");
          checks.checkTrue (durationSpin->suffix ().contains ("sec"),
                            "suffix follows the unit");

          // 45 s displayed as 0.75 min; the model keeps seconds.
          durationBox->setCurrentIndex (1);
          checks.checkEq (durationSpin->value (), durationInMinutes,
                          "45 s converts to 0.75 min");
          checks.checkTrue (durationSpin->suffix ().contains ("min"),
                            "suffix follows the unit");
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 1 })
                              .value ()
                              ->getDuration ()
                              .count (),
                          PowerValues::intervalTwoSeconds,
                          "model still stores seconds");

          // Editing 2.5 min writes 150 s to the model.
          durationSpin->setValue (durationMinutesEdit);
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 1 })
                              .value ()
                              ->getDuration ()
                              .count (),
                          durationMinutesEditSeconds,
                          "2.5 min stored as 150 s");

          // Seconds mode shows the new value.
          durationBox->setCurrentIndex (0);
          checks.checkEq (durationSpin->value (),
                          static_cast<double> (durationMinutesEditSeconds),
                          "150 s shown in seconds mode");

          // Rounding: 0.33 min is 19.8 s, which rounds up to 20 s (a
          // truncating conversion would wrongly store 19 s).
          durationBox->setCurrentIndex (1);
          durationSpin->setValue (roundingDurationMinutes);
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 1 })
                              .value ()
                              ->getDuration ()
                              .count (),
                          roundingDurationSeconds, "0.33 min rounds to 20 s");
          durationBox->setCurrentIndex (0);
          checks.checkEq (durationSpin->value (),
                          static_cast<double> (roundingDurationSeconds),
                          "20 s shown in seconds mode");
        });

  // ---- Test 19: workout type filters units and rebinds capacity ----
  registry.add (
      "mainwindow.workoutTypeBasis",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          auto *typeBox{ MainWindowUITests::workoutTypeBox (*window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (*window) };
          auto *capacitySpin{ MainWindowUITests::ftpSpinBox (*window) };
          auto *capacityLabel{ MainWindowUITests::capacityLabel (*window) };
          auto *workout{ MainWindowUITests::workout (*window) };

          // Explicit global state: no max heart rate is set.
          workout->setMaxHeartRate (0);
          const auto ftpBefore{ workout->getFtp () };

          // Power basis (default): power units only, capacity is FTP.
          checks.checkEq (typeBox->currentIndex (), 0,
                          "power basis is the default");
          checks.checkEq (intensityBox->count (), powerUnitCount,
                          "power basis offers power units only");
          checks.checkEq (capacitySpin->minimum (), ftpCapacityMin,
                          "FTP spinbox minimum");
          checks.checkEq (capacitySpin->maximum (), ftpCapacityMax,
                          "FTP spinbox maximum");
          checks.checkTrue (capacitySpin->suffix ().contains ("watt"),
                            "capacity suffix is watts");
          checks.checkTrue (capacityLabel->text ().contains ("FTP"),
                            "capacity label names FTP");

          // Heart rate basis without max HR: no HR units are offered and
          // the capacity spinbox rebinds to Max HR without writing back.
          typeBox->setCurrentIndex (1);
          checks.checkEq (intensityBox->count (), 0,
                          "no HR units without a max heart rate");
          checks.checkEq (capacitySpin->minimum (), heartRateCapacityMin,
                          "Max HR spinbox minimum");
          checks.checkEq (capacitySpin->maximum (), heartRateCapacityMax,
                          "Max HR spinbox maximum");
          checks.checkTrue (capacitySpin->suffix ().contains ("bpm"),
                            "capacity suffix is bpm");
          checks.checkTrue (capacityLabel->text ().contains ("HR"),
                            "capacity label names max heart rate");
          checks.checkEq (workout->getMaxHeartRate (), 0,
                          "rebinding does not write the max heart rate");
          checks.checkEq (workout->getFtp (), ftpBefore,
                          "FTP untouched in heart rate mode");

          // Setting the spinbox now writes the max heart rate and unlocks
          // the HR units.
          capacitySpin->setValue (maxHeartRateTarget);
          checks.checkEq (workout->getMaxHeartRate (), maxHeartRateTarget,
                          "spinbox writes the max heart rate");
          checks.checkEq (intensityBox->count (), heartRateUnitCount,
                          "HR units available once max HR is set");
          checks.checkTrue (intensityBox->itemData (0).isValid (),
                            "HR unit items carry data");
          checks.checkEq (workout->getFtp (), ftpBefore,
                          "FTP still untouched");
        });

  // ---- Test 20: type switch confirmation dialog ----
  registry.add (
      "mainwindow.workoutTypeConfirmation",
      [] (testing::FailureCollector &checks)
        {
          // Declining keeps the workout intact.
          {
            auto window{ std::make_unique<MainWindowUI> () };
            MainWindowUITests::loadWorkout (*window, powerWorkout ());
            auto *tree{ MainWindowUITests::treeView (*window) };
            auto *model{ MainWindowUITests::treeModel (*window) };
            selectRow (*tree, model->index (0, 0));

            const bool dialogShown
                = switchWorkoutType (*window, QDialogButtonBox::No);
            checks.checkTrue (dialogShown, "confirmation dialog shown");
            checks.checkEq (
                MainWindowUITests::workoutTypeBox (*window)->currentIndex (),
                0, "decline reverts the type combo");
            checks.checkEq (
                MainWindowUITests::workout (*window)->getIntervals ().size (),
                3, "intervals kept on decline");
            checks.checkEq (MainWindowUITests::selectedPath (*window),
                            (std::vector<std::size_t>{ 0 }),
                            "selection kept on decline");
          }

          // Accepting erases the intervals and the selection.
          {
            auto window{ std::make_unique<MainWindowUI> () };
            MainWindowUITests::loadWorkout (*window, powerWorkout ());
            auto *tree{ MainWindowUITests::treeView (*window) };
            auto *model{ MainWindowUITests::treeModel (*window) };
            selectRow (*tree, model->index (0, 0));

            const bool dialogShown
                = switchWorkoutType (*window, QDialogButtonBox::Yes);
            checks.checkTrue (dialogShown, "confirmation dialog shown");
            checks.checkEq (
                MainWindowUITests::workoutTypeBox (*window)->currentIndex (),
                1, "type combo switched");
            checks.checkEq (
                MainWindowUITests::workout (*window)->getIntervals ().size (),
                0, "intervals erased on accept");
            checks.checkTrue (
                MainWindowUITests::selectedPath (*window).empty (),
                "selection cleared on accept");
          }

          // No dialog when there are no intervals to lose.
          {
            auto window{ std::make_unique<MainWindowUI> () };
            const bool dialogShown
                = switchWorkoutType (*window, QDialogButtonBox::Yes);
            checks.checkTrue (!dialogShown, "no dialog without intervals");
            checks.checkEq (
                MainWindowUITests::workoutTypeBox (*window)->currentIndex (),
                1, "type switched");
          }
        });

  // ---- Test 21: heart-rate unit conversion (bpm <-> %maxHR <-> HR zone) ----
  registry.add (
      "mainwindow.heartRateUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          auto window{ std::make_unique<MainWindowUI> () };
          auto *typeBox{ MainWindowUITests::workoutTypeBox (*window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (*window) };
          auto *intensitySpin{ MainWindowUITests::intensityValue (*window) };
          auto *tree{ MainWindowUITests::treeView (*window) };
          auto *model{ MainWindowUITests::treeModel (*window) };

          // Heart-rate basis on the empty workout (no confirmation dialog);
          // setting the global max heart rate unlocks the HR units.
          MainWindowUITests::workout (*window)->setMaxHeartRate (
              HeartRateValues::maxHR);
          typeBox->setCurrentIndex (1);
          checks.checkEq (intensityBox->count (), heartRateUnitCount,
                          "HR units offered once max heart rate is set");

          // One 135-162 bpm interval; bpm is shown as-is (getHeartRateBPM).
          MainWindowUITests::loadWorkout (*window, heartRateWorkout ());
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (intensitySpin->value (), HeartRateValues::absLower,
                          "bpm shown as-is");

          // 135 bpm at a 180 max heart rate is 75 %maxHR (getPercentMaxHR).
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PercentMaxHR));
          checks.checkEq (intensitySpin->value (), HeartRateValues::relLower,
                          "135 bpm converts to 75 %maxHR");

          // 75 %maxHR is heart rate zone 3 (71-80 %) (getHeartRateZone).
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::HeartRateZone));
          checks.checkEq (intensitySpin->value (),
                          HeartRateValues::heartRateZone,
                          "75 %maxHR is heart rate zone 3");
        });
}