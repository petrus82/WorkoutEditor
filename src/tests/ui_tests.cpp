module ui_tests;

import std;
import Qt;
import testregistry;
import runner_tests;
import fixture_tests;
import ui_test_fixtures;
import workout_type_tests;
import file_workflow_tests;
import repeat_tests;
import axis_tests;
import settings_tests;
import low_high_tests;
import mainwindow;
import workoutmodel;
import workoutview;
import workoutcommon;
import workoutlib;
import color;
import interval;
import signal;
import qobjectptr;

namespace
{

using namespace Workouts;

// View tests.
const constexpr int testViewWidth{ 800 };
const constexpr int testViewHeight{ 600 };
const constexpr double plotMaxPower{ 300.0 };
const constexpr double plotMaxDuration{ 60.0 };
const constexpr int expectedDefaultFtpWatts{ 200 };
const constexpr int retypedPercentFtp{ 65 };
const constexpr int retypedPercentFtpWatts{ 130 };
const constexpr double sampleFraction{ 0.5 };
const constexpr double belowClampFloor{ 5.0 };
const constexpr double clampFloor{ 10.0 };
const constexpr double roundingInput{ 24.0 };
const constexpr double roundedDuration{ 20.0 };

// FTP test (FTP is global state: pick a target guaranteed to differ from
// the spinbox's initial value).
const constexpr int ftpLowTarget{ 250 };
const constexpr int ftpHighTarget{ 300 };

// Signal test: the two emissions sum to this.
const constexpr int emissionSum{ 5 };

// Zone invariant and invalid-zone test.
const constexpr std::ptrdiff_t expectedZoneCount{ 7 };
const constexpr std::uint16_t zoneAboveRange{ 8 };

// Unit-conversion fixtures. Power workout: FTP 200 (PowerValues::ftp),
// interval zero 100-200 W. 100 W is 50 %FTP and lies in power zone 1
// (0-54 %FTP); interval one spans 50-100 %FTP and displays as 50 %FTP in
// the default percent-FTP unit. Editing interval zero to 60 %FTP writes
// 120 W. The default duration unit is minutes: interval one (45 s) shows
// 0.75 min and its sub-interval (30 s, 110 W = 55 %FTP) shows 0.5 min.
const constexpr int topIntervalOnePowerZone{ 1 };
const constexpr int subIntervalOneDisplayedPercentFtp{ 55 };
const constexpr double subIntervalDurationMinutes{ 0.5 }; // 30 s
// Interval zero (100-200 W at FTP 200 W) displays as 50 %FTP and its 60 s
// duration as 1.00 min; selecting its sub-interval row keeps the top-level
// boxes on the parent's values while the sub-interval's frame shows its own.
const constexpr int intervalZeroDisplayedLowPercentFtp{ 50 };
const constexpr double intervalZeroDurationMinutes{ 1.0 };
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

// View-regression fixtures: the logical-segment workout's extra watt
// bounds and durations, the hit-test click minutes, an out-of-range model
// row and the null-workout click position.
const constexpr int segmentSubHighWatts{ 300 };
const constexpr int segmentRepeatedLowWatts{ 150 };
const constexpr int segmentRepeatedHighWatts{ 250 };
const constexpr int segmentMaxDuration{ 10 };
const constexpr double parentHitMinute{ 0.5 };
const constexpr double subHitMinute{ 1.25 };
const constexpr double repeatedHitMinute{ 1.75 };
const constexpr double beyondHitMinute{ 9.5 };
const constexpr int invalidModelRow{ 99 };
const constexpr int nullWorkoutClick{ 100 };

// ---- Helpers ----

void selectRow (QTreeView &view, const QModelIndex &index)
{
  view.selectionModel ()->select (index, QItemSelectionModel::ClearAndSelect
                                             | QItemSelectionModel::Rows);
}

struct ExpectedTreeNode
{
  QString text;
  std::vector<ExpectedTreeNode> children;
};

// Index of a top-level interval row: the workout itself is the single
// top-level row and every interval hangs below it.
QModelIndex intervalIndex (const WorkoutModel &model, int row)
{ return model.index (row, 0, model.index (0, 0)); }

void checkTree (const WorkoutModel &model, const QModelIndex &parent,
                const std::vector<ExpectedTreeNode> &expected,
                testing::FailureCollector &checks)
{
  checks.requireEq (model.rowCount (parent), expected.size (),
                    "complete tree row count");
  for (std::size_t row{ 0 }; row < expected.size (); ++row)
    {
      const auto index{ model.index (static_cast<int> (row), 0, parent) };
      checks.checkEq (model.data (index, Qt::DisplayRole).toString (),
                      expected.at (row).text, "tree node text");
      checkTree (model, index, expected.at (row).children, checks);
    }
}

// Fetches a widget pointer and records a failure if it is null. Defined in
// this translation unit so the clang analyzer treats the null check as a
// barrier and stops warning about later dereferences: unlike the registry's
// module-boundary requireNotNull, the analyzer inlines this helper and sees
// the throw, so the returned pointer is provably non-null.
template <typename Widget>
Widget *checkedWidget (testing::FailureCollector &checks, Widget *widget,
                       std::string_view description)
{
  if (widget == nullptr)
    {
      checks.fail (std::string{ description });
      throw testing::FatalFailure{};
    }
  return widget;
}

} // namespace

// Registers the workout-wide unit and type-basis tests. Split out of
// registerUiTests to keep its cognitive complexity in check; called at the
// end of registerUiTests so registration order is preserved.
void registerWorkoutUnitTests ();

/**
 * @brief Registers all UI test suites with the shared test registry.
 *
 * Registers the runner, fixture, workout-type, file-workflow, repeat, axis,
 * and settings suites plus the main-window UI tests, including the workout
 * unit and type-basis tests split into registerWorkoutUnitTests. Called
 * explicitly by the runner (no static-initializer self-registration) so
 * linkage order cannot drop tests.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerUiTests ()
{
  auto &registry = testing::Registry::instance ();

  registerRunnerTests ();
  registerFixtureTests ();

  // Regression guard: the WorkoutModel constructor must forward its parent
  // to the QStandardItemModel base. Dropping the parent leaves the model
  // orphaned — it is never deleted with the window. The parent assertion
  // catches that in any build; the construct-and-destroy path additionally
  // lets LSan flag the leak in sanitizer builds.
  registry.add ("model.parentForwarding",
                [] (testing::FailureCollector &checks)
                  {
                    GlobalStateGuard globalStateGuard;
                    ZoneColorsFixture zoneColors;
                    auto workout{ makePowerWorkout () };
                    QMainWindow window;
                    auto *model = getQtObjectPtr<WorkoutModel> (
                        &workout, zoneColors.zoneColors (), &window);
                    checks.checkTrue (
                        model->parent () == &window,
                        "model is parented to the given QObject");

                    auto *tree = getQtObjectPtr<QTreeView> (&window);
                    tree->setModel (model);
                    checks.requireTrue (tree != nullptr, "tree view created");

                    // window, model and tree are destroyed at scope end; the
                    // model must be freed with the window (no leak under
                    // LSan).
                  });

  registry.add (
      "model.treeStructure",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };

          // The workout itself is the single top-level row; every
          // interval hangs below it.
          checks.checkEq (model.rowCount (), 1, "workout root row");
          const auto workoutIndex{ model.index (0, 0) };
          checks.checkEq (
              model.data (workoutIndex, Qt::DisplayRole).toString (),
              QStringLiteral ("Test workout"), "root row text");
          checks.checkEq (model.rowCount (workoutIndex), 3,
                          "three intervals below the workout");

          // Interval 0 carries one sub-interval row.
          const auto firstInterval{ model.index (0, 0, workoutIndex) };
          checks.checkEq (model.rowCount (firstInterval), 1,
                          "one sub-interval row under interval 1");
          checks.checkEq (
              model.data (model.index (0, 0, firstInterval), Qt::DisplayRole)
                  .toString (),
              QStringLiteral ("Interval 1"), "first sub row text");

          // Interval 1 carries one repeat row.
          const auto secondInterval{ model.index (1, 0, workoutIndex) };
          checks.checkEq (model.rowCount (secondInterval), 1,
                          "one repeat row under interval 2");
          checks.checkEq (
              model.data (model.index (0, 0, secondInterval), Qt::DisplayRole)
                  .toString (),
              QStringLiteral ("Repeat 3x"), "repeat row text");

          // Interval 2 has no children.
          const auto thirdInterval{ model.index (2, 0, workoutIndex) };
          checks.checkEq (model.rowCount (thirdInterval), 0,
                          "no children under interval 3");
        });

  registry.add (
      "model.pathRoundTrip",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          const auto &intervals{ workout.getIntervals () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };

          std::size_t row{ 0 };
          for (const auto &interval : intervals)
            {
              const auto index{
                intervalIndex (model, static_cast<int> (row)),
              };
              auto *item{ model.itemFromIndex (index) };
              checks.requireTrue (item != nullptr, "item exists");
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
          auto *subItem = model.itemFromIndex (
              model.index (0, 0, intervalIndex (model, 0)));
          checks.requireTrue (subItem != nullptr, "sub item exists");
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
                  == model.itemFromIndex (intervalIndex (model, 1)),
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

  registry.add (
      "model.zoneColors",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          checks.checkEq (Colors::powerZoneCount, expectedZoneCount,
                          "exactly seven power zones");

          auto workout{ makePowerWorkout () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };

          // The PowerZone interval is the third top-level interval; the model
          // derives the row colour from the intensity's power zone.
          const auto index{ intervalIndex (model, 2) };
          const auto decoration
              = model.data (index, Qt::DecorationRole).value<QColor> ();
          const auto expected{
            Colors::defaultZoneColor (
                static_cast<Workouts::PWZ> (PowerValues::powerZone)),
          };
          checks.checkTrue (
              decoration == expected,
              std::format ("power zone {} maps to its default colour",
                           static_cast<int> (PowerValues::powerZone)));

          // A saved colour overrides the default for its zone.
          const auto savedColor{ QColorConstants::DarkRed };
          zoneColors.zoneColors ().setZoneColor (
              static_cast<Workouts::PWZ> (PowerValues::powerZone), savedColor);
          model.onDataChanged ();
          // The rebuild deletes the old rows, so the row index must be
          // resolved anew against the rebuilt tree.
          const auto savedIndex{ intervalIndex (model, 2) };
          const auto savedDecoration
              = model.data (savedIndex, Qt::DecorationRole).value<QColor> ();
          checks.checkTrue (savedDecoration == savedColor,
                            "a saved colour overrides the default");
        });

  registry.add ("model.repeatRows",
                [] (testing::FailureCollector &checks)
                  {
                    GlobalStateGuard globalStateGuard;
                    ZoneColorsFixture zoneColors;
                    auto workout{ makePowerWorkout () };
                    WorkoutModel model{ &workout, zoneColors.zoneColors () };

                    const auto repeatIndex{
                      model.index (0, 0, intervalIndex (model, 1)),
                    };
                    auto *repeatItem{ model.itemFromIndex (repeatIndex) };
                    checks.requireTrue (repeatItem != nullptr,
                                        "repeat item exists");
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

  registry.add (
      "model.recursionGuard",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };
          int emissions{ 0 };
          QObject::connect (
              &model, &QStandardItemModel::dataChanged, &model,
              [&model, &emissions] (const QModelIndex &, const QModelIndex &)
                {
                  ++emissions;
                  // Explicitly request another rebuild from inside
                  // dataChanged; the production guard must suppress
                  // the nested rebuild while the tree is cleared.
                  model.onDataChanged ();
                });

          checks.checkTrue (model.setData (model.index (0, 0),
                                           QVariant{ "changed" },
                                           Qt::DisplayRole),
                            "real dataChanged emission is accepted");
          checks.checkTrue (emissions > 0,
                            "dataChanged reached connected slots");
          const std::vector<ExpectedTreeNode> expected{
            ExpectedTreeNode{
                QString{ "Test workout" },
                {
                    ExpectedTreeNode{
                        QString{ "Interval 1" },
                        { ExpectedTreeNode{ QString{ "Interval 1" }, {} } },
                    },
                    ExpectedTreeNode{
                        QString{ "Interval 2" },
                        { ExpectedTreeNode{ QString{ "Repeat 3x" }, {} } },
                    },
                    ExpectedTreeNode{ QString{ "Interval 3" }, {} },
                },
            },
          };
          checkTree (model, QModelIndex{}, expected, checks);
        });

  registry.add (
      "model.workoutRootNode",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };

          // The workout itself is the single top-level row; every
          // top-level interval hangs below it.
          checks.checkEq (model.rowCount (), 1, "one top-level row");
          const auto rootIndex{ model.index (0, 0) };
          auto *rootItem{ model.itemFromIndex (rootIndex) };
          checks.requireTrue (rootItem != nullptr, "root item exists");
          checks.checkEq (model.data (rootIndex, Qt::DisplayRole).toString (),
                          QStringLiteral ("Test workout"),
                          "root shows the workout name");
          checks.checkEq (WorkoutModel::nodeType (rootItem),
                          NodeType::WorkoutType, "root node type");
          checks.checkTrue (WorkoutModel::pathOf (rootItem).empty (),
                            "root has no interval path");
          checks.checkEq (model.rowCount (rootIndex), 3,
                          "three intervals below the workout");
          checks.checkTrue (!rootItem->isEditable (),
                            "root row is not editable");

          // Reloading after a rename updates the root text.
          workout.setName ("Renamed workout");
          model.reload (&workout);
          checks.checkEq (
              model.data (model.index (0, 0), Qt::DisplayRole).toString (),
              QStringLiteral ("Renamed workout"), "root follows the name");
        });

  registry.add (
      "view.plotMapping",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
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

          // Independent interior geometry, not derived from plotArea().
          constexpr double left{ 50.0 };
          constexpr double right{ 790.0 };
          constexpr double top{ 100.0 };
          constexpr double bottom{ 550.0 };
          // Midpoints are found by halving a range with this divisor.
          constexpr double midpointDivisor{ 2.0 };
          checks.checkTrue (
              nearlyEqual (view.getX (plotMaxDuration / midpointDivisor),
                           (left + right) / midpointDivisor),
              "interior x mapping uses independent geometry");
          checks.checkTrue (
              nearlyEqual (view.getY (plotMaxPower / midpointDivisor),
                           (top + bottom) / midpointDivisor),
              "interior y mapping uses independent geometry");
        });

  registry.add ("view.setterClamping",
                [] (testing::FailureCollector &checks)
                  {
                    GlobalStateGuard globalStateGuard;
                    ZoneColorsFixture zoneColors;
                    auto workout{ makePowerWorkout () };
                    WorkoutView view{ &workout, zoneColors.zoneColors (),
                                      nullptr };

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

  registry.add (
      "mainwindow.smoke",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;

          checks.checkTrue (window.findChild<QMenuBar *> () != nullptr,
                            "menu bar exists");
          checks.checkTrue (window.findChild<QToolBar *> () != nullptr,
                            "toolbar exists");
          checks.checkTrue (window.findChild<QSplitter *> () != nullptr,
                            "splitter exists");
          checks.checkTrue (window.findChild<QTreeView *> () != nullptr,
                            "tree view exists");
          checks.checkTrue (window.findChild<QStackedWidget *> () != nullptr,
                            "right panel stack exists");
          // WorkoutView has no Q_OBJECT, so it is located through
          // the test hook rather than findChild.
          checks.checkTrue (MainWindowUITests::workoutView (window) != nullptr,
                            "workout view exists");

          const auto actions{ window.findChildren<QAction *> () };
          checks.checkTrue (!actions.isEmpty (), "actions exist");
          checks.checkTrue (window.findChild<QAction *> ("openAction")
                                != nullptr,
                            "open action exists");
          checks.checkTrue (window.findChild<QAction *> ("saveAction")
                                != nullptr,
                            "save action exists");
          checks.checkTrue (window.findChild<QAction *> ("addIntervalAction")
                                != nullptr,
                            "add interval action exists");
          checks.checkTrue (
              window.findChild<QAction *> ("removeIntervalAction") != nullptr,
              "remove interval action exists");

          auto *stack{ MainWindowUITests::panelStack (window) };
          checks.requireTrue (stack != nullptr, "panel stack reachable");
          checks.checkTrue (stack->currentWidget () == stack->widget (0),
                            "initial view shown first");
        });

  // The window icon loads from the compiled resource: a null icon would mean
  // the qrc entry or the SVG image plugin is missing at runtime.
  registry.add ("mainwindow.windowIcon",
                [] (testing::FailureCollector &checks)
                  {
                    GlobalStateGuard globalStateGuard;
                    MainWindowUI window;
                    checks.checkTrue (!window.windowIcon ().isNull (),
                                      "window icon loaded from the resource");
                  });

  registry.add (
      "mainwindow.ftpUpdate",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *ftpSpin
              = checkedWidget (checks, MainWindowUITests::ftpSpinBox (window),
                               "FTP spinbox exists");

          const int initialFtp{ ftpSpin->value () };
          const int targetFtp
              = initialFtp == ftpLowTarget ? ftpHighTarget : ftpLowTarget;
          ftpSpin->setValue (targetFtp);

          checks.checkEq (static_cast<int> (Workouts::Workout::getFtp ()),
                          targetFtp, "workout FTP updated");
          checks.checkEq (ftpSpin->value (), targetFtp,
                          "spinbox shows the new FTP");
          checks.checkTrue (MainWindowUITests::workoutView (window) != nullptr,
                            "view survived the repaint");
        });

  registry.add (
      "mainwindow.viewSelection",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          const auto &intervals
              = MainWindowUITests::workout (window)->getIntervals ();

          // Selecting the second top-level interval from the view.
          MainWindowUITests::workoutView (window)
              ->intervalSelected ()
              .emitSignal (&*std::next (intervals.begin ()));

          checks.checkEq (
              MainWindowUITests::panelStack (window)->currentIndex (),
              MainWindowUITests::intervalPanelIndex (),
              "stack switched to the interval panel");
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 1 }),
                          "selection path set");
          checks.checkEq (MainWindowUITests::selectedNodeType (window),
                          NodeType::IntervalType, "node type is interval");
          checks.checkTrue (!MainWindowUITests::treeView (window)
                                 ->selectionModel ()
                                 ->selectedIndexes ()
                                 .isEmpty (),
                            "tree row selected");

          // Toggling off (nullptr) clears the selection.
          MainWindowUITests::workoutView (window)
              ->intervalSelected ()
              .emitSignal (nullptr);
          checks.checkTrue (MainWindowUITests::selectedPath (window).empty (),
                            "selection cleared");
          auto *stack{ MainWindowUITests::panelStack (window) };
          checks.checkTrue (stack->currentWidget () == stack->widget (0),
                            "stack back on the initial view");
        });

  registry.add (
      "mainwindow.treeSelection",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };

          // Top-level row 1: relLower-relUpper %FTP / intervalTwoSeconds.
          // The default units are percent FTP and minutes, so the panel
          // shows the low target as-is and 45 s as 0.75 min.
          selectRow (*tree, intervalIndex (*model, 1));
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 1 }),
                          "path from tree selection");
          checks.checkEq (MainWindowUITests::selectedNodeType (window),
                          NodeType::IntervalType, "node type is interval");
          checks.checkEq (
              MainWindowUITests::intensityValueLow (window)->value (),
              PowerValues::relLower, "intensity populated");
          checks.checkEq (MainWindowUITests::durationValue (window)->value (),
                          durationInMinutes, "duration populated");

          // Sub-interval row {0, 0}: the top-level boxes stay on the parent's
          // values (100-200 W -> 50 %FTP, 60 s -> 1.00 min), while the
          // sub-interval's own frame shows its targets (110 W -> 55 %FTP,
          // 30 s -> 0.5 min).
          selectRow (*tree, model->index (0, 0, intervalIndex (*model, 0)));
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "sub interval path");
          checks.checkEq (
              MainWindowUITests::intensityValueLow (window)->value (),
              intervalZeroDisplayedLowPercentFtp, "parent low populated");
          checks.checkEq (MainWindowUITests::durationValue (window)->value (),
                          intervalZeroDurationMinutes,
                          "parent duration populated");
          auto *subFrameLow
              = MainWindowUITests::subIntervalPanelLow (window, 0);
          auto *subFrameDuration
              = MainWindowUITests::subIntervalPanelDuration (window, 0);
          checks.requireTrue (subFrameLow != nullptr
                                  && subFrameDuration != nullptr,
                              "the sub-interval's frame controls exist");
          checks.checkEq (subFrameLow->value (),
                          subIntervalOneDisplayedPercentFtp,
                          "sub frame low populated");
          checks.checkEq (subFrameDuration->value (),
                          subIntervalDurationMinutes,
                          "sub frame duration populated");

          // Repeat row: every editing control disabled.
          selectRow (*tree, model->index (0, 0, intervalIndex (*model, 1)));
          checks.checkEq (MainWindowUITests::selectedNodeType (window),
                          NodeType::RepeatType, "repeat node type");
          checks.checkTrue (
              !MainWindowUITests::addSubIntervalButton (window)->isEnabled (),
              "add sub disabled on repeat row");
          checks.checkTrue (
              !MainWindowUITests::removeIntervalAction (window)->isEnabled (),
              "remove interval disabled on repeat row");
        });

  // Clicking the workout row itself opens the workout panel; interval
  // editing stays disabled while the workout node is selected.
  registry.add (
      "mainwindow.workoutNodeSelection",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };
          auto *stack{ MainWindowUITests::panelStack (window) };
          checks.requireTrue (tree != nullptr && model != nullptr
                                  && stack != nullptr,
                              "tree, model and panel stack exist");

          // Selecting the workout root opens the workout panel.
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (stack->currentIndex (),
                          MainWindowUITests::workoutPanelIndex (),
                          "stack switched to the workout panel");
          checks.checkTrue (MainWindowUITests::selectedPath (window).empty (),
                            "workout node has no interval path");
          checks.checkEq (MainWindowUITests::selectedNodeType (window),
                          NodeType::WorkoutType, "node type is workout");
          checks.checkTrue (
              !MainWindowUITests::addSubIntervalButton (window)->isEnabled (),
              "add sub disabled on workout node");
          checks.checkTrue (
              !MainWindowUITests::removeIntervalAction (window)->isEnabled (),
              "remove interval disabled on workout node");

          // Selecting an interval switches to the interval panel again.
          selectRow (*tree, intervalIndex (*model, 0));
          checks.checkEq (stack->currentIndex (),
                          MainWindowUITests::intervalPanelIndex (),
                          "stack back on the interval panel");
        });

  // The statistics labels are fed from the workout: total duration from
  // Workout::getTotalDuration, Bike Stress Score and Bike Intensity from the
  // library getters. One hour at exactly FTP is hand-computable: NP = FTP,
  // Bike Intensity = 1.00, Bike Stress Score = Bike Intensity² · 3600 / 3600 ·
  // 100 = 100.
  registry.add (
      "mainwindow.workoutStatistics",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *tree
              = checkedWidget (checks, MainWindowUITests::treeView (window),
                               "tree view exists");
          auto *model
              = checkedWidget (checks, MainWindowUITests::treeModel (window),
                               "tree model exists");
          auto *durationLabel = checkedWidget (
              checks, MainWindowUITests::statDurationLabel (window),
              "duration label exists");
          auto *bikeStressScoreLabel = checkedWidget (
              checks, MainWindowUITests::statBikeStressScoreLabel (window),
              "Bike Stress Score label exists");
          auto *bikeIntensityLabel = checkedWidget (
              checks, MainWindowUITests::statBikeIntensityLabel (window),
              "Bike Intensity label exists");

          // Empty workout: zero duration, no statistics.
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (durationLabel->text (), QStringLiteral ("00:00:00"),
                          "empty workout duration");
          checks.checkEq (bikeStressScoreLabel->text (), QStringLiteral ("—"),
                          "empty workout has no Bike Stress Score");
          checks.checkEq (bikeIntensityLabel->text (), QStringLiteral ("—"),
                          "empty workout has no Bike Intensity");

          // One hour at exactly FTP.
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makeStatisticsWorkout ())
                  .has_value (),
              "statistics workout loaded");
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (durationLabel->text (), QStringLiteral ("01:00:00"),
                          "one hour duration");
          checks.checkEq (bikeStressScoreLabel->text (),
                          QStringLiteral ("100"), "Bike Stress Score is 100");
          checks.checkEq (bikeIntensityLabel->text (), QStringLiteral ("1.00"),
                          "Bike Intensity is 1.00");

          // Statistics refresh after an edit: the added 60 s interval at
          // the default 100 %FTP (200 W at FTP 200) brings the total to
          // 3660 s; the Bike Stress Score becomes Bike Intensity² · 3660 /
          // 3600 · 100 = 102.
          auto *addIntervalAction
              = window.findChild<QAction *> ("addIntervalAction");
          checks.requireTrue (addIntervalAction != nullptr,
                              "add interval action found");
          addIntervalAction->trigger ();
          checks.checkEq (durationLabel->text (), QStringLiteral ("01:01:00"),
                          "duration refreshed after edit");
          checks.checkEq (bikeStressScoreLabel->text (),
                          QStringLiteral ("102"),
                          "Bike Stress Score refreshed after edit");

          // Heart-rate workout: the duration stays available, the power
          // statistics do not.
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makeHeartRateWorkout ())
                  .has_value (),
              "heart-rate workout loaded");
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (durationLabel->text (), QStringLiteral ("00:01:00"),
                          "heart-rate duration still shown");
          checks.checkEq (bikeStressScoreLabel->text (), QStringLiteral ("—"),
                          "heart-rate workout has no Bike Stress Score");
          checks.checkEq (bikeIntensityLabel->text (), QStringLiteral ("—"),
                          "heart-rate workout has no Bike Intensity");
        });

  // The name and notes fields mirror the workout: selecting the workout
  // node populates them, edits write back, and the tree root row follows
  // the name.
  registry.add (
      "mainwindow.workoutNameNotesEditing",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *tree
              = checkedWidget (checks, MainWindowUITests::treeView (window),
                               "tree view exists");
          auto *model
              = checkedWidget (checks, MainWindowUITests::treeModel (window),
                               "tree model exists");
          auto *nameEdit = checkedWidget (
              checks, MainWindowUITests::workoutNameEdit (window),
              "workout name edit exists");
          auto *notesEdit = checkedWidget (
              checks, MainWindowUITests::workoutNotesEdit (window),
              "workout notes edit exists");

          // Selecting the workout node populates the fields from the
          // workout.
          selectRow (*tree, model->index (0, 0));
          checks.checkEq (nameEdit->text (), QStringLiteral ("My workout"),
                          "name populated");
          checks.checkEq (notesEdit->toPlainText (),
                          QStringLiteral ("My workout notes."),
                          "notes populated");

          // Editing the name writes back to the workout and updates the
          // tree root row.
          nameEdit->setText ("Renamed workout");
          checks.checkEq (QString::fromStdString (
                              MainWindowUITests::workout (window)->getName ()),
                          QStringLiteral ("Renamed workout"),
                          "name written to workout");
          checks.checkEq (
              model->data (model->index (0, 0), Qt::DisplayRole).toString (),
              QStringLiteral ("Renamed workout"), "tree root follows name");

          // Editing the notes writes back to the workout.
          notesEdit->setPlainText ("New notes.");
          checks.checkEq (
              QString::fromStdString (
                  MainWindowUITests::workout (window)->getNotes ()),
              QStringLiteral ("New notes."), "notes written to workout");
        });

  registry.add (
      "mainwindow.subIntervalButtons",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };
          auto *removeIntervalAction
              = MainWindowUITests::removeIntervalAction (window);

          // Top-level add/remove via the toolbar actions.
          auto *addIntervalAction
              = window.findChild<QAction *> ("addIntervalAction");
          checks.requireTrue (addIntervalAction != nullptr,
                              "add interval action found");
          addIntervalAction->trigger ();
          checks.checkEq (
              MainWindowUITests::workout (window)->getIntervals ().size (), 4,
              "top-level interval added");
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 3 }),
                          "new top-level row selected");
          checks.checkTrue (removeIntervalAction->isEnabled (),
                            "remove interval enabled for top-level");

          removeIntervalAction->trigger ();
          checks.checkEq (
              MainWindowUITests::workout (window)->getIntervals ().size (), 3,
              "top-level interval removed");
          checks.checkTrue (MainWindowUITests::selectedPath (window).empty (),
                            "selection cleared after remove");

          // Sub-interval add/remove via the parent's panels. Interval 0 starts
          // with one sub-interval, so selecting it shows one panel.
          selectRow (*tree, intervalIndex (*model, 0));
          checks.checkTrue (
              MainWindowUITests::addSubIntervalButton (window)->isEnabled (),
              "add sub enabled for interval");
          checks.checkEq (MainWindowUITests::subIntervalPanelCount (window), 1,
                          "the existing sub-interval shows one panel");

          // Add appends a sub-interval with the defaults and shows its panel.
          MainWindowUITests::addSubIntervalButton (window)->click ();

          const auto &intervals
              = MainWindowUITests::workout (window)->getIntervals ();
          checks.checkEq ((*intervals.begin ()).getSubIntervals ().size (), 2,
                          "sub-interval added");
          checks.checkEq (model->rowCount (intervalIndex (*model, 0)), 2,
                          "tree rows grew");
          checks.checkEq (MainWindowUITests::subIntervalPanelCount (window), 2,
                          "both sub-intervals show panels");

          // Selecting the new sub-interval's row makes it the selection; the
          // top-level interval remove action is disabled for a sub row.
          selectRow (*tree, model->index (1, 0, intervalIndex (*model, 0)));
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 0, 1 }),
                          "sub row selected");
          checks.checkTrue (!removeIntervalAction->isEnabled (),
                            "remove interval disabled for sub row");

          // Re-select the parent and remove the second sub-interval through
          // its panel's remove button; the parent stays selected and its
          // panels rebuild without the removed one.
          selectRow (*tree, intervalIndex (*model, 0));
          auto *panelRemoveButton
              = MainWindowUITests::subIntervalPanelRemoveButton (window, 1);
          checks.requireTrue (panelRemoveButton != nullptr,
                              "the second panel's remove button exists");
          panelRemoveButton->click ();

          const auto intervalsAfterRemoval
              = MainWindowUITests::workout (window)->getIntervals ();
          checks.checkEq (
              (*intervalsAfterRemoval.begin ()).getSubIntervals ().size (), 1,
              "sub-interval removed");
          checks.checkEq (MainWindowUITests::selectedPath (window),
                          (std::vector<std::size_t>{ 0 }),
                          "the parent stays selected after the remove");
          checks.checkEq (MainWindowUITests::subIntervalPanelCount (window), 1,
                          "the panels rebuild without the removed sub");
        });

  // Custom Signal emission only; Qt's own connection lifetime is not an
  // editor behavior test.
  registry.add ("signal.emission",
                [] (testing::FailureCollector &checks)
                  {
                    GlobalStateGuard globalStateGuard;
                    struct Counter
                    {
                      int calls{ 0 };
                      void handle (int value) { calls += value; }
                    };
                    Signal<int> signal;
                    Counter firstCounter;
                    Counter secondCounter;
                    signal.connect (&firstCounter, &Counter::handle);
                    signal.connect (&secondCounter, &Counter::handle);
                    signal.emitSignal (2);
                    signal.emitSignal (3);
                    checks.checkEq (firstCounter.calls, emissionSum,
                                    "first receiver receives both emissions");
                    checks.checkEq (secondCounter.calls, emissionSum,
                                    "second receiver receives both emissions");
                  });

  registry.add (
      "file.invalidZoneRejection",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          // Files cannot carry out-of-range zones through the plan
          // format (PowerZone is normalised to Watts on write), so
          // the validation is exercised on in-memory workouts — the
          // same check openFile runs before loading.
          MainWindowUI window;

          auto valid{ makePowerWorkout () };
          checks.checkTrue (
              MainWindowUITests::validatePowerZones (window, valid)
                  .has_value (),
              "valid power zones accepted");

          auto invalid{ makePowerWorkout () };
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
              = MainWindowUITests::validatePowerZones (window, invalid);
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
              !MainWindowUITests::validatePowerZones (window, invalid),
              "zone 0 rejected");
        });

  registry.add (
      "view.logicalSegments",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          using namespace Workouts;
          Workout workout{ "View regression", "Logical segment geometry." };
          Workouts::Workout::setFtp (PowerValues::ftp);

          Interval parent{ Intensity{ IntensityPair{ PowerValues::absLower,
                                                     PowerValues::absUpper },
                                      IntensityUnit::Watts },
                           std::chrono::seconds{
                               PowerValues::intervalOneSeconds } };
          parent.addSubInterval (Interval{
              Intensity{
                  IntensityPair{ PowerValues::absUpper, segmentSubHighWatts },
                  IntensityUnit::Watts },
              std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
          workout.addInterval (std::move (parent));

          Interval repeated{
            Intensity{ IntensityPair{ segmentRepeatedLowWatts,
                                      segmentRepeatedHighWatts },
                       IntensityUnit::Watts },
            std::chrono::seconds{ PowerValues::intervalTwoSeconds }
          };
          repeated.addRepeat (Repeat{ .begin = -1, .end = -1, .times = 3 });
          workout.addInterval (std::move (repeated));

          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);
          view.setMaxPower (plotMaxPower);
          view.setMaxDuration (segmentMaxDuration);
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
          checks.requireEq (spanAt (intervals, 0).getSubIntervals ().size (),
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
              const double pointX{
                left + ((right - left) * minute / maximumMinutes),
              };
              const double pointY{
                bottom - ((bottom - top) * watts / maximumWatts),
              };
              QMouseEvent event{ QEvent::MouseButtonPress,
                                 QPointF{ pointX, pointY },
                                 QPointF{ pointX, pointY },
                                 Qt::LeftButton,
                                 Qt::LeftButton,
                                 Qt::NoModifier };
              QApplication::sendEvent (&view, &event);
            };

          click (parentHitMinute, PowerValues::absLower);
          checks.checkTrue (receiver.selected == intervals.data (),
                            "parent interval is hit at its interior");
          click (subHitMinute, PowerValues::absUpper);
          checks.checkTrue (
              receiver.selected
                  == spanAt (intervals, 0).getSubIntervals ().data (),
              "sub-interval is hit at its interior");
          click (repeatedHitMinute, segmentRepeatedLowWatts);
          checks.checkTrue (receiver.selected == &spanAt (intervals, 1),
                            "repeated interval is hit in its first block");
          click (beyondHitMinute, segmentRepeatedLowWatts);
          checks.checkTrue (receiver.selected == nullptr,
                            "click beyond the logical duration misses");
          click (parentHitMinute, PowerValues::absLower);
          checks.checkTrue (receiver.selected == intervals.data (),
                            "parent can be selected before toggling");
          click (parentHitMinute, PowerValues::absLower);
          checks.checkTrue (receiver.selected == nullptr,
                            "clicking the selected interval toggles it off");
        });

  registry.add (
      "view.selectionLifetime",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          using namespace Workouts;
          Workout workout{ "Selection regression", "Duplicate intervals." };
          Workouts::Workout::setFtp (PowerValues::ftp);
          for (int index{ 0 }; index < 2; ++index)
            {
              static_cast<void> (index);
              workout.addInterval (Interval{
                  Intensity{ IntensityPair{ PowerValues::absLower,
                                            PowerValues::absUpper },
                             IntensityUnit::Watts },
                  std::chrono::seconds{ PowerValues::intervalOneSeconds } });
            }

          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);
          view.setMaxPower (plotMaxPower);
          view.setMaxDuration (2);
          view.show ();
          const auto intervals{ workout.getIntervals () };
          checks.requireEq (intervals.size (), std::size_t{ 2 },
                            "duplicate fixture has two intervals");

          constexpr double left{ 50.0 };
          constexpr double right{ 790.0 };
          constexpr double top{ 100.0 };
          constexpr double bottom{ 550.0 };
          const double pointX{ left + ((right - left) * 1.5 / 10.0) };
          const double pointY{ bottom - ((bottom - top) * 100.0 / 300.0) };
          QMouseEvent event{ QEvent::MouseButtonPress,
                             QPointF{ pointX, pointY },
                             QPointF{ pointX, pointY },
                             Qt::LeftButton,
                             Qt::LeftButton,
                             Qt::NoModifier };
          QApplication::sendEvent (&view, &event);
          checks.checkTrue (WorkoutViewTests::selectedInterval (view)
                                == &spanAt (intervals, 1),
                            "selection uses the clicked interval identity");

          Workout replacement{ "Replacement", "Different workout." };
          replacement.addInterval (Interval{
              Intensity{ IntensityPair{ PowerValues::absLower,
                                        PowerValues::absUpper },
                         IntensityUnit::Watts },
              std::chrono::seconds{ PowerValues::intervalOneSeconds } });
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
                    GlobalStateGuard globalStateGuard;
                    ZoneColorsFixture zoneColors;
                    WorkoutModel model{ nullptr, zoneColors.zoneColors () };
                    checks.checkEq (model.rowCount (), 0,
                                    "null workout produces an empty model");
                    model.reload (nullptr);
                    checks.checkEq (model.rowCount (), 0,
                                    "reloading a null workout stays empty");
                  });

  registry.add (
      "model.invalidPathsAndMetadata",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          ZoneColorsFixture zoneColors;
          auto workout{ makePowerWorkout () };
          WorkoutModel model{ &workout, zoneColors.zoneColors () };
          const auto subPath{ std::vector<std::size_t>{ 0, 0 } };
          const auto subIndex{ model.index (0, 0, intervalIndex (model, 0)) };
          const auto subInterval{ workout.intervalAt (subPath) };
          checks.requireTrue (subInterval.has_value (),
                              "nested interval resolves for reverse lookup");
          checks.checkTrue (model.itemForInterval (subInterval.value ())
                                == model.itemFromIndex (subIndex),
                            "nested reverse lookup finds the exact item");
          checks.checkTrue (
              model.getInterval (model.index (invalidModelRow, 0)) == nullptr,
              "invalid model path yields no interval");

          QStandardItem missingMetadata;
          checks.checkTrue (WorkoutModel::pathOf (&missingMetadata).empty (),
                            "missing path metadata yields an empty path");
          checks.checkEq (WorkoutModel::nodeType (&missingMetadata),
                          NodeType::WorkoutType,
                          "missing node metadata yields the default type");
          checks.checkTrue (model.getInterval (&missingMetadata) == nullptr,
                            "missing path metadata yields no interval");

          WorkoutModel nullModel{ nullptr, zoneColors.zoneColors () };
          checks.checkTrue (nullModel.getInterval (QModelIndex{}) == nullptr,
                            "null workout and invalid index are safe");
          checks.checkTrue (nullModel.getInterval (&missingMetadata)
                                == nullptr,
                            "null workout rejects missing metadata safely");
        });

  registry.add (
      "view.nullWorkout",
      [] (testing::FailureCollector &checks)
        {
          ZoneColorsFixture zoneColors;
          WorkoutView view{ nullptr, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);
          QImage image{ view.size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view.render (&image);
          QMouseEvent event{ QEvent::MouseButtonPress,
                             QPointF{ nullWorkoutClick, nullWorkoutClick },
                             QPointF{ nullWorkoutClick, nullWorkoutClick },
                             Qt::LeftButton,
                             Qt::LeftButton,
                             Qt::NoModifier };
          QApplication::sendEvent (&view, &event);
          checks.checkTrue (WorkoutViewTests::selectedPath (view).empty (),
                            "null workout cannot produce a selection");
          view.reload (nullptr);
          view.render (&image);
          checks.checkTrue (WorkoutViewTests::selectedPath (view).empty (),
                            "null reload remains empty");
        });

  registry.add (
      "mainwindow.intensityPairPreservation",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };
          selectRow (*tree, intervalIndex (*model, 0));

          auto *unitBox{ MainWindowUITests::intensityUnitBox (window) };
          const int wattsIndex{
            intensityUnitIndex (*unitBox, Workouts::IntensityUnit::Watts),
          };
          const int percentIndex{
            intensityUnitIndex (*unitBox, Workouts::IntensityUnit::PercentFTP),
          };
          checks.requireTrue (wattsIndex >= 0 && percentIndex >= 0,
                              "watts and percent-FTP unit items exist");
          // Percent FTP is the default unit, so switching to it alone is a
          // no-op; route through watts so the conversion actually runs.
          unitBox->setCurrentIndex (wattsIndex);
          unitBox->setCurrentIndex (percentIndex);

          const auto selected
              = MainWindowUITests::workout (window)->intervalAt (
                  std::vector<std::size_t>{ 0 });
          checks.requireTrue (selected.has_value (),
                              "selected interval remains available");
          const auto convertedIntensity{ selected.value ()->getIntensity () };
          checks.checkEq (convertedIntensity.getTarget (Workouts::Level::Low),
                          PowerValues::relLower,
                          "low target converts to percent FTP");
          checks.checkEq (convertedIntensity.getTarget (Workouts::Level::High),
                          PowerValues::relUpper,
                          "high target is preserved during conversion");

          MainWindowUITests::intensityValueLow (window)->setValue (
              editedPercentFtp);
          const auto editedIntensity{ selected.value ()->getIntensity () };
          checks.checkEq (editedIntensity.getTarget (Workouts::Level::Low),
                          editedPercentFtp, "edit updates the low target");
          checks.checkEq (editedIntensity.getTarget (Workouts::Level::High),
                          PowerValues::relUpper,
                          "edit preserves the high target");
        });

  registry.add (
      "file.nestedHighZoneRejection",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto invalid{ makePowerWorkout () };
          const auto target
              = invalid.intervalAt (std::vector<std::size_t>{ 0, 0 });
          checks.requireTrue (target.has_value (), "nested interval exists");
          target.value ()->setIntensity (Workouts::Intensity{
              Workouts::IntensityPair{ 1, zoneAboveRange },
              Workouts::IntensityUnit::PowerZone });
          checks.checkTrue (
              !MainWindowUITests::validatePowerZones (window, invalid),
              "high-only-invalid nested power zone is rejected");
        });

  registry.add (
      "view.structuralEditLifetime",
      [] (testing::FailureCollector &checks)
        {
          ZoneColorsFixture zoneColors;
          using namespace Workouts;
          Workout workout{ "Structural selection", "Edit and repaint." };
          Workouts::Workout::setFtp (PowerValues::ftp);
          workout.addInterval (Interval{
              Intensity{ IntensityPair{ PowerValues::absLower,
                                        PowerValues::absUpper },
                         IntensityUnit::Watts },
              std::chrono::seconds{ PowerValues::intervalOneSeconds } });
          WorkoutView view{ &workout, zoneColors.zoneColors (), nullptr };
          view.resize (testViewWidth, testViewHeight);
          view.setMaxPower (plotMaxPower);
          view.setMaxDuration (segmentMaxDuration);
          view.show ();

          const auto paint = [&view]
            {
              QImage image{ view.size (), QImage::Format_ARGB32 };
              image.fill (Qt::white);
              view.render (&image);
            };
          constexpr double left{ 50.0 };
          constexpr double right{ 790.0 };
          constexpr double top{ 100.0 };
          constexpr double bottom{ 550.0 };
          const double pointX{ left + ((right - left) * 0.5 / 10.0) };
          const double pointY{ bottom - ((bottom - top) * 100.0 / 300.0) };
          QMouseEvent event{ QEvent::MouseButtonPress,
                             QPointF{ pointX, pointY },
                             QPointF{ pointX, pointY },
                             Qt::LeftButton,
                             Qt::LeftButton,
                             Qt::NoModifier };
          QApplication::sendEvent (&view, &event);
          checks.checkEq (WorkoutViewTests::selectedPath (view),
                          (std::vector<std::size_t>{ 0 }),
                          "parent interval is selected before editing");

          const auto target{
            workout.intervalAt (std::vector<std::size_t>{ 0 }),
          };
          checks.requireTrue (target.has_value (),
                              "selected parent remains available");
          target.value ()->addSubInterval (Interval{
              Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                        PowerValues::subAbsUpper },
                         IntensityUnit::Watts },
              std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
          view.reload (&workout);
          paint ();
          checks.checkEq (WorkoutViewTests::selectedPath (view),
                          (std::vector<std::size_t>{ 0 }),
                          "add preserves a valid selection path");

          const auto removeTarget{
            workout.intervalAt (std::vector<std::size_t>{ 0 }),
          };
          checks.requireTrue (removeTarget.has_value (),
                              "parent remains available for removal");
          auto first{ Intervals::iterator{ removeTarget.value () } };
          auto last{ first };
          ++last;
          workout.removeIntervals (first, last);
          view.reload (&workout);
          paint ();
          checks.checkTrue (WorkoutViewTests::selectedPath (view).empty (),
                            "remove clears an invalid selection path");
        });

  registerWorkoutUnitTests ();
  registerWorkoutTypeTests ();
  registerFileWorkflowTests ();
  registerRepeatTests ();
  registerAxisTests ();
  registerSettingsTests ();
  registerLowHighTests ();
}

namespace
{
void checkIntensitySpinboxClearAndRetype (testing::FailureCollector &checks)
{
  MainWindowFixture fixture;
  checks.checkEq (Workouts::Workout::getFtp (), expectedDefaultFtpWatts,
                  "new workout defaults to 200 W FTP");
  checks.checkEq (fixture.capacitySpinBox ()->value (),
                  expectedDefaultFtpWatts, "FTP spinbox shows the default");
  fixture.addIntervalAction ()->trigger ();
  if (!fixture.selectIntensityUnit (Workouts::IntensityUnit::PercentFTP))
    {
      checks.fail ("percent-FTP unit selected");
      return;
    }
  if (!fixture.selectDurationUnit (true))
    {
      checks.fail ("minutes selected");
      return;
    }

  auto *intensitySpin = fixture.intensityValueLow ();
  if (intensitySpin == nullptr)
    {
      checks.fail ("intensity spinbox exists");
      return;
    }
  auto *editor = intensitySpin->findChild<QLineEdit *> ();
  if (editor == nullptr)
    {
      checks.fail ("intensity spinbox line edit exists");
      return;
    }
  const auto sendKey
      = [] (QSpinBox *spinBox, int key, const QString &text = QString{})
    {
      QKeyEvent event (QEvent::KeyPress, key, Qt::NoModifier, text);
      QApplication::sendEvent (spinBox, &event);
    };

  editor->selectAll ();
  sendKey (intensitySpin, Qt::Key_Backspace);
  sendKey (intensitySpin, Qt::Key_6, QStringLiteral ("6"));
  sendKey (intensitySpin, Qt::Key_5, QStringLiteral ("5"));

  checks.checkEq (intensitySpin->value (), retypedPercentFtp,
                  "retyped intensity is shown");
  const std::vector<std::size_t> intervalPath (1, 0);
  const auto *interval = fixture.interval (intervalPath);
  if (interval == nullptr)
    {
      checks.fail ("interval exists");
      return;
    }
  const auto &intensity = interval->getIntensity ();
  if (intensity.getType () != Workouts::IntensityUnit::PercentFTP)
    {
      checks.fail ("interval uses percent-FTP");
      return;
    }
  checks.checkEq (intensity.getTarget (Workouts::Level::Low),
                  retypedPercentFtp, "retyped intensity is stored");
  const auto watts = intensity.getWatts ();
  if (!watts)
    {
      checks.fail ("stored intensity converts to watts");
      return;
    }
  const auto wattage = watts.value ();
  checks.checkEq (wattage, retypedPercentFtpWatts,
                  "65 %FTP at 200 W FTP is 130 W");

  auto *view = fixture.workoutView ();
  if (view == nullptr)
    {
      checks.fail ("workout view exists");
      return;
    }
  view->resize (testViewWidth, testViewHeight);
  view->setMaxPower (plotMaxPower);
  view->setMaxDuration (plotMaxDuration);
  QImage image (view->size (), QImage::Format_ARGB32);
  image.fill (Qt::white);
  view->render (&image);
  const auto sampleX = view->getX (sampleFraction);
  const auto sampleY
      = view->getY (wattage)
        + ((view->getY (0.0) - view->getY (wattage)) * sampleFraction);
  checks.checkTrue (
      image.pixelColor (QPoint (qRound (sampleX), qRound (sampleY)))
          != QColor (Qt::white),
      "rendered interval is visible");
}

void checkNonPositiveIntensityEditIgnored (testing::FailureCollector &checks)
{
  MainWindowFixture fixture;
  fixture.addIntervalAction ()->trigger ();
  if (!fixture.selectIntensityUnit (Workouts::IntensityUnit::PercentFTP))
    {
      checks.fail ("percent-FTP unit selected");
      return;
    }
  auto *intensitySpin = fixture.intensityValueLow ();
  if (intensitySpin == nullptr)
    {
      checks.fail ("intensity spinbox exists");
      return;
    }
  const std::vector<std::size_t> intervalPath (1, 0);
  const auto *interval = fixture.interval (intervalPath);
  if (interval == nullptr)
    {
      checks.fail ("interval exists");
      return;
    }
  if (interval->getIntensity ().getType ()
      != Workouts::IntensityUnit::PercentFTP)
    {
      checks.fail ("interval uses percent-FTP");
      return;
    }
  const auto initialLow
      = interval->getIntensity ().getTarget (Workouts::Level::Low);
  const auto initialHigh
      = interval->getIntensity ().getTarget (Workouts::Level::High);

  // An empty spinbox edit can deliver a non-positive value on Qt versions
  // with different keyboard-tracking behavior. It must not be written to the
  // model or trigger a repopulation.
  intensitySpin->valueChanged (0);
  checks.checkEq (intensitySpin->value (), initialLow,
                  "zero signal leaves the spinbox unchanged");
  checks.checkEq (interval->getIntensity ().getTarget (Workouts::Level::Low),
                  initialLow, "zero signal preserves the low target");
  checks.checkEq (interval->getIntensity ().getTarget (Workouts::Level::High),
                  initialHigh, "zero signal preserves the high target");

  intensitySpin->setValue (retypedPercentFtp);
  checks.checkEq (interval->getIntensity ().getTarget (Workouts::Level::Low),
                  retypedPercentFtp, "subsequent valid edit is still stored");
}
} // namespace

/**
 * @brief Registers the workout-wide unit and type-basis tests.
 *
 * Split out of registerUiTests to keep its cognitive complexity in check;
 * called at the end of registerUiTests so registration order is preserved.
 *
 * @post The suite's tests are registered under their names in
 *       testing::Registry::instance().
 */
void registerWorkoutUnitTests ()
{
  auto &registry = testing::Registry::instance ();

  registry.add (
      "mainwindow.unitControlsInToolbar",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *toolBar = checkedWidget (
              checks, window.findChild<QToolBar *> (), "toolbar exists");
          auto *typeBox = checkedWidget (
              checks, MainWindowUITests::workoutTypeBox (window),
              "workout type combo exists");
          auto *intensityBox = checkedWidget (
              checks, MainWindowUITests::intensityUnitBox (window),
              "intensity unit combo exists");
          auto *durationBox = checkedWidget (
              checks, MainWindowUITests::durationUnitBox (window),
              "duration unit combo exists");
          auto *capacitySpin
              = checkedWidget (checks, MainWindowUITests::ftpSpinBox (window),
                               "capacity spinbox exists");

          checks.requireTrue (toolBar->isAncestorOf (typeBox),
                              "workout type combo is in the toolbar");
          checks.requireTrue (toolBar->isAncestorOf (intensityBox),
                              "intensity unit combo is in the toolbar");
          checks.requireTrue (toolBar->isAncestorOf (durationBox),
                              "duration unit combo is in the toolbar");
          checks.requireTrue (toolBar->isAncestorOf (capacitySpin),
                              "capacity spinbox is in the toolbar");

          // The interval panel no longer carries a "Units" group box.
          for (auto *group : window.findChildren<QGroupBox *> ())
            {
              checks.checkTrue (!group->title ().contains ("Units"),
                                "no Units group box remains");
            }
        });

  registry.add (
      "mainwindow.intensityUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };
          auto *intensitySpin{ MainWindowUITests::intensityValueLow (window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (window) };
          auto *workout{ MainWindowUITests::workout (window) };

          selectRow (*tree, intervalIndex (*model, 0));
          // Percent FTP is the default unit: 100 W at FTP 200 shows as 50.
          checks.checkEq (intensitySpin->value (), PowerValues::relLower,
                          "%FTP shown by default");
          checks.checkTrue (intensitySpin->suffix ().contains ("%"),
                            "suffix follows the unit");

          // Switching to watts converts through getWatts: 50 %FTP -> 100 W.
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::Watts));
          checks.checkEq (intensitySpin->value (), PowerValues::absLower,
                          "50 %FTP converts to 100 W");
          checks.checkTrue (intensitySpin->suffix ().contains ("Watt"),
                            "suffix follows the unit");
          const auto &intensity
              = workout->intervalAt (std::vector<std::size_t>{ 0 })
                    .value ()
                    ->getIntensity ();
          checks.checkEq (intensity.getTarget (Workouts::Level::Low),
                          PowerValues::absLower,
                          "model stores the converted value");
          checks.checkEq (intensity.getType (), Workouts::IntensityUnit::Watts,
                          "model unit follows the combo");

          // Switching back converts through getPercentFTP: 100 W -> 50 %FTP.
          intensityBox->setCurrentIndex (intensityUnitIndex (
              *intensityBox, Workouts::IntensityUnit::PercentFTP));
          checks.checkEq (intensitySpin->value (), PowerValues::relLower,
                          "100 W converts to 50 %FTP");
          checks.checkTrue (intensitySpin->suffix ().contains ("%"),
                            "suffix follows the unit");
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 0 })
                              .value ()
                              ->getIntensity ()
                              .getTarget (Workouts::Level::Low),
                          PowerValues::relLower, "model stores %FTP again");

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
        });

  registry.add ("mainwindow.intensitySpinboxClearAndRetype",
                checkIntensitySpinboxClearAndRetype);

  registry.add ("mainwindow.nonPositiveIntensityEditIgnored",
                checkNonPositiveIntensityEditIgnored);

  registry.add (
      "mainwindow.durationUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makePowerWorkout ())
                  .has_value (),
              "workout loaded");
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };
          auto *durationSpin{ MainWindowUITests::durationValue (window) };
          auto *durationBox{ MainWindowUITests::durationUnitBox (window) };
          auto *workout{ MainWindowUITests::workout (window) };

          // Interval 1 lasts 45 seconds; minutes is the default unit, so
          // it shows as 0.75 min while the model keeps seconds.
          selectRow (*tree, intervalIndex (*model, 1));
          checks.checkEq (durationSpin->value (), durationInMinutes,
                          "0.75 min shown by default");
          checks.checkTrue (durationSpin->suffix ().contains ("min"),
                            "suffix follows the unit");
          checks.checkEq (workout->intervalAt (std::vector<std::size_t>{ 1 })
                              .value ()
                              ->getDuration ()
                              .count (),
                          PowerValues::intervalTwoSeconds,
                          "model still stores seconds");

          // Seconds mode shows 45 s.
          durationBox->setCurrentIndex (0);
          checks.checkEq (
              durationSpin->value (),
              static_cast<double> (PowerValues::intervalTwoSeconds),
              "45 s shown in seconds mode");
          checks.checkTrue (durationSpin->suffix ().contains ("sec"),
                            "suffix follows the unit");

          // Back to minutes for the edit steps below.
          durationBox->setCurrentIndex (1);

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

  registry.add (
      "mainwindow.workoutTypeBasis",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *typeBox{ MainWindowUITests::workoutTypeBox (window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (window) };
          auto *capacitySpin{ MainWindowUITests::ftpSpinBox (window) };
          auto *capacityLabel{ MainWindowUITests::capacityLabel (window) };

          // Explicit global state: no max heart rate is set.
          Workouts::Workout::setMaxHeartRate (0);
          const auto ftpBefore{ Workouts::Workout::getFtp () };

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
          checks.checkEq (Workouts::Workout::getMaxHeartRate (), 0,
                          "rebinding does not write the max heart rate");
          checks.checkEq (Workouts::Workout::getFtp (), ftpBefore,
                          "FTP untouched in heart rate mode");

          // Setting the spinbox now writes the max heart rate and unlocks
          // the HR units.
          capacitySpin->setValue (maxHeartRateTarget);
          checks.checkEq (Workouts::Workout::getMaxHeartRate (),
                          maxHeartRateTarget,
                          "spinbox writes the max heart rate");
          checks.checkEq (intensityBox->count (), heartRateUnitCount,
                          "HR units available once max HR is set");
          checks.checkTrue (intensityBox->itemData (0).isValid (),
                            "HR unit items carry data");
          checks.checkEq (Workouts::Workout::getFtp (), ftpBefore,
                          "FTP still untouched");
        });

  registry.add (
      "mainwindow.heartRateUnitConversion",
      [] (testing::FailureCollector &checks)
        {
          GlobalStateGuard globalStateGuard;
          MainWindowUI window;
          auto *typeBox{ MainWindowUITests::workoutTypeBox (window) };
          auto *intensityBox{ MainWindowUITests::intensityUnitBox (window) };
          auto *intensitySpin{ MainWindowUITests::intensityValueLow (window) };
          auto *tree{ MainWindowUITests::treeView (window) };
          auto *model{ MainWindowUITests::treeModel (window) };

          // Heart-rate basis on the empty workout (no confirmation dialog);
          // setting the global max heart rate unlocks the HR units.
          Workouts::Workout::setMaxHeartRate (HeartRateValues::maxHR);
          typeBox->setCurrentIndex (1);
          checks.checkEq (intensityBox->count (), heartRateUnitCount,
                          "HR units offered once max heart rate is set");

          // One 135-162 bpm interval; bpm is shown as-is (getHeartRateBPM).
          checks.requireTrue (
              MainWindowUITests::loadWorkout (window, makeHeartRateWorkout ())
                  .has_value (),
              "heart-rate workout loaded");
          selectRow (*tree, intervalIndex (*model, 0));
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
