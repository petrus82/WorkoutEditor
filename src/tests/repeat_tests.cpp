module repeat_tests;

import std;
import Qt;
import testregistry;
import ui_test_fixtures;
import workoutmodel;
import workoutview;
import workoutcommon;
import workoutlib;
import interval;

namespace
{
using namespace Workouts;

// Repeat boundary anchors: -1 is the parent interval, 0.. the sub-intervals.
constexpr int parentRepeatIndex{ -1 };
constexpr int firstSubIntervalIndex{ 0 };

// Times semantics: 2 repeats the sequence, 1 shows it exactly once.
constexpr unsigned int repeatTimesDouble{ 2 };
constexpr unsigned int repeatTimesSingle{ 1 };

// Times of the second listed repeat in the widget-mirroring fixture.
constexpr unsigned int repeatTimesFive{ 5 };

// Repeat-list rows addressed by the selection tests.
constexpr int firstRepeatRow{ 0 };
constexpr int secondRepeatRow{ 1 };

// Expected sequence lengths (Interval::count() returns ptrdiff_t).
constexpr std::ptrdiff_t expectedSequenceLength{ 4 };
constexpr std::ptrdiff_t expectedSingleSequenceLength{ 1 };
constexpr std::ptrdiff_t expectedDoubleSequenceLength{ 2 };

// View geometry shared with the other UI view tests.
constexpr int testViewWidth{ 800 };
constexpr int testViewHeight{ 600 };

// Click positions inside the drawn bars (minutes) and the second-copy
// probe positions used to prove or disprove repetition.
constexpr double firstElementMinute{ 0.5 };
constexpr double secondElementMinute{ 1.25 };
constexpr double thirdElementMinute{ 1.75 };
constexpr double fourthElementMinute{ 2.75 };
constexpr double secondCopyMinute{ 1.5 };
constexpr double intervalOneMiddleMinute{ 2.5 };
constexpr double pastSingleCopyMinute{ 3.5 };

// Sends a left click into the plot at the given minute, halfway up the bar
// of the interval drawn at that position.
void clickInPlot (WorkoutView &view, double minute, double watts)
{
  const double clickX{ view.getX (minute) };
  const double barTop{ view.getY (watts) };
  const double barBottom{ view.getY (0.0) };
  // Halfway up the bar, safely inside the drawn rectangle.
  const double clickY{ barTop + ((barBottom - barTop) * 0.5) };
  QMouseEvent event{
    QEvent::MouseButtonPress,
    QPointF{ clickX, clickY },
    QPointF{ clickX, clickY },
    Qt::LeftButton,
    Qt::LeftButton,
    Qt::NoModifier,
  };
  QApplication::sendEvent (&view, &event);
}

// Parent (60 s) with one sub-interval (30 s), loaded through the fixture.
Workouts::Workout makeRepeatedParentWorkout ()
{
  Workout workout{ "Repeat sequence", "Parent-sub sequence." };
  Workout::setFtp (PowerValues::ftp);
  Interval parent{ Intensity{ IntensityPair{ PowerValues::absLower,
                                             PowerValues::absUpper },
                              IntensityUnit::Watts },
                   std::chrono::seconds{ PowerValues::intervalOneSeconds } };
  parent.addSubInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                          PowerValues::subAbsUpper },
                           IntensityUnit::Watts },
                std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
  workout.addInterval (std::move (parent));
  return workout;
}

// Parent (60 s) with one sub-interval (30 s) and two distinct repeats:
// parent..sub-interval at 2x, then sub-interval..sub-interval at 5x.
Workouts::Workout makeTwoRepeatWorkout ()
{
  Workout workout{ "Repeat list", "Two selectable repeats." };
  Workout::setFtp (PowerValues::ftp);
  Interval parent{ Intensity{ IntensityPair{ PowerValues::absLower,
                                             PowerValues::absUpper },
                              IntensityUnit::Watts },
                   std::chrono::seconds{ PowerValues::intervalOneSeconds } };
  parent.addSubInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                          PowerValues::subAbsUpper },
                           IntensityUnit::Watts },
                std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
  parent.addRepeat (Repeat{
      .begin = parentRepeatIndex,
      .end = firstSubIntervalIndex,
      .times = repeatTimesDouble,
  });
  parent.addRepeat (Repeat{
      .begin = firstSubIntervalIndex,
      .end = firstSubIntervalIndex,
      .times = repeatTimesFive,
  });
  workout.addInterval (std::move (parent));
  return workout;
}

// Two plain 60 s intervals without sub-intervals or repeats.
Workouts::Workout makePlainIntervalPair ()
{
  Workout workout{ "Repeat times", "Times semantics." };
  Workout::setFtp (PowerValues::ftp);
  for (int index{ 0 }; index < 2; ++index)
    {
      workout.addInterval (
          Interval{ Intensity{ IntensityPair{ PowerValues::absLower,
                                              PowerValues::absUpper },
                               IntensityUnit::Watts },
                    std::chrono::seconds{ PowerValues::intervalOneSeconds } });
    }
  return workout;
}
} // namespace

/**
 * @brief Registers the repeat-panel tests with the shared test registry.
 *
 * Covers boundary availability, write-back of repeats to the workout, repeat
 * times semantics, list selection updating the widgets, the displayed
 * sequence in the view, and the tree display of repeats.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerRepeatTests ()
{
  auto &registry{ testing::Registry::instance () };

  // The Begin/End combos offer the parent interval (always) and the
  // sub-intervals of the selected interval.
  registry.add (
      "repeat.beginEndAvailability",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          checks.requireTrue (beginBox != nullptr, "begin combo exists");
          checks.requireTrue (endBox != nullptr, "end combo exists");

          // Interval 0 has one sub-interval: parent plus that
          // sub-interval are offered as boundaries.
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          checks.checkEq (beginBox->count (), 2,
                          "parent plus one sub-interval offered");
          checks.checkEq (endBox->count (), 2,
                          "parent plus one sub-interval offered");
          checks.checkTrue (beginBox->findData (parentRepeatIndex) >= 0,
                            "parent interval available for begin");
          checks.checkTrue (endBox->findData (parentRepeatIndex) >= 0,
                            "parent interval available for end");
          checks.checkTrue (beginBox->findData (firstSubIntervalIndex) >= 0,
                            "sub-interval offered for begin");
          checks.checkTrue (endBox->findData (firstSubIntervalIndex) >= 0,
                            "sub-interval offered for end");
          auto *subList{ fixture.subIntervalList () };
          checks.requireTrue (subList != nullptr, "sub-interval list exists");
          checks.checkEq (subList->model ()->rowCount (), 1,
                          "sub-interval list populated");

          // Interval 2 has no sub-intervals: the parent stays
          // available as the only boundary.
          checks.requireTrue (fixture.selectInterval ({ 2 }),
                              "interval 2 selected");
          checks.checkEq (beginBox->count (), 1,
                          "no sub-interval: parent only for begin");
          checks.checkEq (endBox->count (), 1,
                          "no sub-interval: parent only for end");
          checks.checkTrue (beginBox->findData (parentRepeatIndex) >= 0,
                            "parent always available for begin");
          checks.checkTrue (endBox->findData (parentRepeatIndex) >= 0,
                            "parent always available for end");
          checks.checkEq (subList->model ()->rowCount (), 0,
                          "sub-interval list emptied");
        });

  // Begin, End and Times set in the panel are written to the workout.
  registry.add (
      "repeat.addWritesToWorkout",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          auto *timesSpin{ fixture.repeatTimes () };
          auto *addButton{ fixture.addRepeatButton () };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr
                                  && addButton != nullptr,
                              "repeat panel widgets exist");

          checks.requireTrue (
              selectRepeatBoundary (*beginBox, parentRepeatIndex),
              "parent selected as begin");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, firstSubIntervalIndex),
              "sub-interval selected as end");
          timesSpin->setValue (repeatTimesDouble);
          addButton->click ();

          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          const auto &repeats{ interval->getRepeats () };
          checks.requireEq (repeats.size (), std::size_t{ 1 },
                            "one repeat stored in the workout");
          checks.checkEq (repeats.at (0).begin, parentRepeatIndex,
                          "begin written to the workout");
          checks.checkEq (repeats.at (0).end, firstSubIntervalIndex,
                          "end written to the workout");
          checks.checkEq (repeats.at (0).times, repeatTimesDouble,
                          "times written to the workout");
        });

  // Without sub-intervals, times=2 repeats exactly twice and times=1 shows
  // the sequence exactly once.
  registry.add (
      "repeat.timesSemantics",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePlainIntervalPair ()).has_value (),
              "workout loaded");
          auto *view{ fixture.workoutView () };
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          auto *timesSpin{ fixture.repeatTimes () };
          auto *addButton{ fixture.addRepeatButton () };
          checks.requireTrue (view != nullptr, "view exists");
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr
                                  && addButton != nullptr,
                              "repeat panel widgets exist");
          view->resize (testViewWidth, testViewHeight);

          // Interval 0: parent-only repeat with times=2.
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, parentRepeatIndex),
              "parent selected as begin");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, parentRepeatIndex),
              "parent selected as end");
          timesSpin->setValue (repeatTimesDouble);
          addButton->click ();

          const auto *first{ fixture.interval ({ 0 }) };
          checks.requireTrue (first != nullptr, "interval 0 exists");
          checks.checkEq (first->count (), expectedDoubleSequenceLength,
                          "times=2 expands the sequence to two");
          checks.checkEq (first->getRepeatCount (), repeatTimesDouble,
                          "repeat count is 2");
          // The second copy is displayed: interval 0 spans 2 min,
          // so 1.5 min lies inside the repeated parent.
          clickInPlot (*view, secondCopyMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == first,
                            "second copy of the parent is displayed");

          // Interval 1: times=1 must not repeat.
          checks.requireTrue (fixture.selectInterval ({ 1 }),
                              "interval 1 selected");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, parentRepeatIndex),
              "parent selected as begin");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, parentRepeatIndex),
              "parent selected as end");
          timesSpin->setValue (repeatTimesSingle);
          addButton->click ();

          const auto *second{ fixture.interval ({ 1 }) };
          checks.requireTrue (second != nullptr, "interval 1 exists");
          checks.checkEq (second->count (), expectedSingleSequenceLength,
                          "times=1 keeps a single element");
          checks.checkEq (second->getRepeatCount (), repeatTimesSingle,
                          "repeat count is 1");
          // Interval 1 spans [2, 3) min: its single copy is hit,
          // a position past it misses.
          clickInPlot (*view, intervalOneMiddleMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == second,
                            "the single copy is displayed");
          clickInPlot (*view, pastSingleCopyMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == nullptr,
                            "no repeated copy is displayed");
        });

  // Parent + sub-interval with begin=parent, end=sub-interval and times=2
  // displays parent-subInterval-parent-subInterval in the view.
  registry.add (
      "repeat.sequenceInView",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeRepeatedParentWorkout ()).has_value (),
              "workout loaded");
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          auto *timesSpin{ fixture.repeatTimes () };
          auto *addButton{ fixture.addRepeatButton () };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr
                                  && addButton != nullptr,
                              "repeat panel widgets exist");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent selected");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, parentRepeatIndex),
              "parent selected as begin");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, firstSubIntervalIndex),
              "sub-interval selected as end");
          timesSpin->setValue (repeatTimesDouble);
          addButton->click ();

          const auto *parentInterval{ fixture.interval ({ 0 }) };
          const auto *subInterval{ fixture.interval ({ 0, 0 }) };
          checks.requireTrue (parentInterval != nullptr
                                  && subInterval != nullptr,
                              "parent and sub-interval exist");
          const auto &repeats{ parentInterval->getRepeats () };
          checks.requireEq (repeats.size (), std::size_t{ 1 },
                            "repeat stored in the workout");
          checks.checkEq (repeats.at (0).begin, parentRepeatIndex,
                          "begin is the parent interval");
          checks.checkEq (repeats.at (0).end, firstSubIntervalIndex,
                          "end is the sub-interval");
          checks.checkEq (repeats.at (0).times, repeatTimesDouble,
                          "times is 2");
          checks.checkEq (parentInterval->count (), expectedSequenceLength,
                          "sequence expands to four elements");

          auto *view{ fixture.workoutView () };
          checks.requireTrue (view != nullptr, "view exists");
          view->resize (testViewWidth, testViewHeight);
          view->show ();
          QImage image{ view->size (), QImage::Format_ARGB32 };
          image.fill (Qt::white);
          view->render (&image);

          clickInPlot (*view, firstElementMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == parentInterval,
                            "first element is the parent");
          clickInPlot (*view, secondElementMinute, PowerValues::subAbsLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == subInterval,
                            "second element is the sub-interval");
          clickInPlot (*view, thirdElementMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == parentInterval,
                            "third element repeats the parent");
          clickInPlot (*view, fourthElementMinute, PowerValues::subAbsLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == subInterval,
                            "fourth element repeats the sub-interval");
        });

  // The tree shows the parent interval with its sub-interval and the
  // repeat row carrying the correct data.
  registry.add (
      "repeat.treeDisplay",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeRepeatedParentWorkout ()).has_value (),
              "workout loaded");
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          auto *timesSpin{ fixture.repeatTimes () };
          auto *addButton{ fixture.addRepeatButton () };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr
                                  && addButton != nullptr,
                              "repeat panel widgets exist");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "parent selected");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, parentRepeatIndex),
              "parent selected as begin");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, firstSubIntervalIndex),
              "sub-interval selected as end");
          timesSpin->setValue (repeatTimesDouble);
          addButton->click ();

          auto *model{ fixture.treeModel () };
          checks.requireTrue (model != nullptr, "tree model exists");
          checks.checkEq (model->rowCount (QModelIndex{}), 1,
                          "one top-level row (the workout)");
          const auto parentIndex{ model->index (0, 0, model->index (0, 0)) };
          checks.checkEq (
              model->data (parentIndex, Qt::DisplayRole).toString (),
              QStringLiteral ("Interval 1"), "parent row text");
          checks.checkEq (model->rowCount (parentIndex), 2,
                          "sub-interval and repeat rows");

          const auto subIndex{ model->index (0, 0, parentIndex) };
          checks.checkEq (model->data (subIndex, Qt::DisplayRole).toString (),
                          QStringLiteral ("Interval 1"),
                          "sub-interval row text");
          auto *subItem{ model->itemFromIndex (subIndex) };
          checks.requireTrue (subItem != nullptr, "sub-interval item exists");
          checks.checkEq (WorkoutModel::pathOf (subItem),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "sub-interval path");
          checks.checkEq (WorkoutModel::nodeType (subItem),
                          NodeType::IntervalType, "sub-interval node type");

          const auto repeatIndex{ model->index (1, 0, parentIndex) };
          checks.checkEq (
              model->data (repeatIndex, Qt::DisplayRole).toString (),
              QStringLiteral ("Repeat 2x"), "repeat row text");
          auto *repeatItem{ model->itemFromIndex (repeatIndex) };
          checks.requireTrue (repeatItem != nullptr, "repeat item exists");
          checks.checkEq (WorkoutModel::pathOf (repeatItem),
                          (std::vector<std::size_t>{ 0 }),
                          "repeat row carries the parent path");
          checks.checkEq (WorkoutModel::nodeType (repeatItem),
                          NodeType::RepeatType, "repeat node type");

          // The interval panel's repeat list mirrors the repeat.
          auto *repeatList{ fixture.repeatList () };
          checks.requireTrue (repeatList != nullptr, "repeat list exists");
          auto *listModel{ repeatList->model () };
          checks.checkEq (listModel->rowCount (), 1,
                          "repeat list shows one repeat");
          checks.checkEq (
              listModel->data (listModel->index (0, 0), Qt::DisplayRole)
                  .toString (),
              QStringLiteral ("Repeat 2x"), "repeat list text");
        });

  // Clicking a repeat row mirrors the repeat's boundaries and times into
  // the Begin/End/Times widgets.
  registry.add (
      "repeat.listSelectionUpdatesWidgets",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          auto *beginBox{ fixture.repeatBegin () };
          auto *endBox{ fixture.repeatEnd () };
          auto *timesSpin{ fixture.repeatTimes () };
          auto *repeatList{ fixture.repeatList () };
          auto *removeButton{ fixture.removeRepeatButton () };
          checks.requireTrue (
              beginBox != nullptr && endBox != nullptr && timesSpin != nullptr
                  && repeatList != nullptr && removeButton != nullptr,
              "repeat panel widgets exist");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          // A fresh interval selection offers the default anchors and times.
          checks.checkEq (beginBox->currentData ().toInt (), parentRepeatIndex,
                          "begin defaults to the parent anchor");
          checks.checkEq (endBox->currentData ().toInt (), parentRepeatIndex,
                          "end defaults to the parent anchor");
          checks.checkEq (timesSpin->value (),
                          static_cast<int> (repeatTimesSingle),
                          "times defaults to one");

          auto *listModel{ repeatList->model () };
          checks.requireTrue (listModel != nullptr,
                              "repeat list model exists");
          checks.checkEq (listModel->rowCount (), 2, "both repeats listed");
          checks.checkTrue (!removeButton->isEnabled (),
                            "remove disabled without a selection");

          // Selecting the first row mirrors parent..sub-interval at 2x.
          checks.requireTrue (selectRepeatRow (*repeatList, firstRepeatRow),
                              "first repeat row selected");
          checks.checkEq (beginBox->currentData ().toInt (), parentRepeatIndex,
                          "begin mirrors the selected repeat");
          checks.checkEq (endBox->currentData ().toInt (),
                          firstSubIntervalIndex,
                          "end mirrors the selected repeat");
          checks.checkEq (timesSpin->value (),
                          static_cast<int> (repeatTimesDouble),
                          "times mirrors the selected repeat");
          checks.checkTrue (removeButton->isEnabled (),
                            "remove enabled with a selection");

          // Selecting the second row mirrors sub-interval..sub-interval at 5x.
          checks.requireTrue (selectRepeatRow (*repeatList, secondRepeatRow),
                              "second repeat row selected");
          checks.checkEq (beginBox->currentData ().toInt (),
                          firstSubIntervalIndex,
                          "begin mirrors the second repeat");
          checks.checkEq (endBox->currentData ().toInt (),
                          firstSubIntervalIndex,
                          "end mirrors the second repeat");
          checks.checkEq (timesSpin->value (),
                          static_cast<int> (repeatTimesFive),
                          "times mirrors the second repeat");
        });

  // Removing a selected repeat from the list removes it from the workout.
  registry.add (
      "repeat.removeRepeat",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");
          // Interval 1 carries Repeat{begin=-1, end=-1, times=3}.
          checks.requireTrue (fixture.selectInterval ({ 1 }),
                              "interval 1 selected");
          auto *repeatList{ fixture.repeatList () };
          auto *removeButton{ fixture.removeRepeatButton () };
          checks.requireTrue (repeatList != nullptr && removeButton != nullptr,
                              "repeat widgets exist");
          auto *listModel{ repeatList->model () };
          checks.checkEq (listModel->rowCount (), 1, "existing repeat listed");
          checks.checkTrue (!removeButton->isEnabled (),
                            "remove disabled without a selection");

          checks.requireTrue (selectRepeatRow (*repeatList, firstRepeatRow),
                              "repeat row selected");
          checks.checkTrue (removeButton->isEnabled (),
                            "remove enabled with a selection");

          removeButton->click ();

          const auto *interval{ fixture.interval ({ 1 }) };
          checks.requireTrue (interval != nullptr, "interval exists");
          checks.checkEq (interval->getRepeats ().size (), std::size_t{ 0 },
                          "repeat removed from the workout");
          checks.checkEq (interval->count (), expectedSingleSequenceLength,
                          "sequence collapses to one element");
          checks.checkEq (listModel->rowCount (), 0, "repeat list cleared");
          checks.checkTrue (!removeButton->isEnabled (),
                            "remove disabled after removal");
          auto *model{ fixture.treeModel () };
          checks.requireTrue (model != nullptr, "tree model exists");
          checks.checkEq (
              model->rowCount (model->index (1, 0, model->index (0, 0))), 0,
              "tree repeat row removed");
        });
}
