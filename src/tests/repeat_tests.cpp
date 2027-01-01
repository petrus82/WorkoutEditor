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

// Times of the second listed repeat in the highlight fixture.
constexpr unsigned int repeatTimesFive{ 5 };

// The default times of a repeat added with the prototype Add button; the app
// default is private, so the tests mirror the value.
constexpr unsigned int addedRepeatTimes{ 1 };

// Expected sequence lengths (Interval::count() returns ptrdiff_t).
constexpr std::ptrdiff_t expectedSequenceLength{ 4 };
constexpr std::ptrdiff_t expectedSingleSequenceLength{ 1 };
constexpr std::ptrdiff_t expectedDoubleSequenceLength{ 2 };

// View geometry shared with the other UI view tests.
constexpr int testViewWidth{ 800 };
constexpr int testViewHeight{ 600 };

// Window geometry for the equal-width layout test: wide enough to show the
// splitter beside the tree.
constexpr int testWindowWidth{ 1200 };
constexpr int testWindowHeight{ 800 };

// Click positions inside the drawn bars (minutes) and the second-copy probe
// positions used to prove or disprove repetition.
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

// The dynamic property the selected repeat frame carries; the panel styles it
// through the matching stylesheet selector.
constexpr std::string_view repeatFrameSelectedProperty{ "selected" };

// Whether the repeat frame at @p index carries the selected highlight.
bool frameIsHighlighted (MainWindowFixture &fixture, std::size_t index)
{
  const auto *frame{ fixture.repeatPanelFrame (index) };
  return frame != nullptr
         && frame->property (repeatFrameSelectedProperty.data ()).toBool ();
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

// Parent (60 s) with one sub-interval (30 s) and one repeat spanning
// parent..sub-interval at 2x.
Workouts::Workout makeRepeatedParentWithRepeatWorkout ()
{
  Workout workout{ "Repeat sequence", "Parent-sub repeat." };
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
  workout.addInterval (std::move (parent));
  return workout;
}

// Two 60 s intervals, each carrying a parent..parent repeat: interval 0 at
// 2x and interval 1 at 1x.
Workouts::Workout makeRepeatedPairWorkout ()
{
  Workout workout{ "Repeat times", "Times semantics." };
  Workout::setFtp (PowerValues::ftp);
  for (int index{ 0 }; index < 2; ++index)
    {
      Interval interval{ Intensity{ IntensityPair{ PowerValues::absLower,
                                                   PowerValues::absUpper },
                                    IntensityUnit::Watts },
                         std::chrono::seconds{
                             PowerValues::intervalOneSeconds } };
      interval.addRepeat (Repeat{
          .begin = parentRepeatIndex,
          .end = parentRepeatIndex,
          .times = index == 0 ? repeatTimesDouble : repeatTimesSingle,
      });
      workout.addInterval (std::move (interval));
    }
  return workout;
}
} // namespace

/**
 * @brief Registers the repeat-panel tests with the shared test registry.
 *
 * Covers the repeat frames' boundary availability, the default repeat written
 * by the prototype Add button, repeat times semantics, the displayed sequence
 * in the view, the tree display of repeat rows, the selected repeat's frame
 * highlight driven by the tree selection, the frame edits' write-back (with
 * the invalid begin/end guard), the frame remove button, the frames'
 * parenting and glyph buttons, their full-width layout and equal widths, and
 * the panels' clearing on a workout-type change.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerRepeatTests ()
{
  auto &registry{ testing::Registry::instance () };

  // Each repeat frame's Begin/End combos offer the parent interval (always)
  // and the owning interval's sub-intervals.
  registry.add (
      "repeat.frameBoundaryAvailability",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");

          // Interval 0 has one sub-interval: parent plus that sub-interval
          // are offered as boundaries.
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          auto *addButton{ fixture.addRepeatButton () };
          checks.requireNotNull (addButton, "the add button exists");
          addButton->click ();
          auto *beginBox{ fixture.repeatPanelBegin (0) };
          auto *endBox{ fixture.repeatPanelEnd (0) };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr,
                              "the frame's boundary combos exist");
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

          // Interval 2 has no sub-intervals: the parent stays available as
          // the only boundary.
          checks.requireTrue (fixture.selectInterval ({ 2 }),
                              "interval 2 selected");
          addButton->click ();
          beginBox = fixture.repeatPanelBegin (0);
          endBox = fixture.repeatPanelEnd (0);
          checks.requireTrue (beginBox != nullptr && endBox != nullptr,
                              "the frame's boundary combos exist");
          checks.checkEq (beginBox->count (), 1,
                          "no sub-interval: parent only for begin");
          checks.checkEq (endBox->count (), 1,
                          "no sub-interval: parent only for end");
          checks.checkTrue (beginBox->findData (parentRepeatIndex) >= 0,
                            "parent always available for begin");
          checks.checkTrue (endBox->findData (parentRepeatIndex) >= 0,
                            "parent always available for end");
        });

  // The prototype Add button appends the default repeat (parent..parent at
  // the default times) and its frame mirrors those defaults.
  registry.add (
      "repeat.addCreatesFrameWithDefaults",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          checks.checkEq (fixture.repeatPanelCount (), 0,
                          "no repeat frame before the add");

          auto *addButton{ fixture.addRepeatButton () };
          checks.requireNotNull (addButton, "the add button exists");
          addButton->click ();

          checks.checkEq (fixture.repeatPanelCount (), 1,
                          "one repeat frame after the add");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireNotNull (interval, "interval 0 exists");
          const auto &repeats{ interval->getRepeats () };
          checks.requireEq (repeats.size (), std::size_t{ 1 },
                            "one repeat stored in the workout");
          checks.checkEq (repeats.at (0).begin, parentRepeatIndex,
                          "begin defaults to the parent anchor");
          checks.checkEq (repeats.at (0).end, parentRepeatIndex,
                          "end defaults to the parent anchor");
          checks.checkEq (repeats.at (0).times, addedRepeatTimes,
                          "times defaults to one");

          auto *beginBox{ fixture.repeatPanelBegin (0) };
          auto *endBox{ fixture.repeatPanelEnd (0) };
          auto *timesSpin{ fixture.repeatPanelTimes (0) };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr,
                              "the frame's controls exist");
          checks.checkEq (beginBox->currentData ().toInt (), parentRepeatIndex,
                          "the frame's begin shows the parent anchor");
          checks.checkEq (endBox->currentData ().toInt (), parentRepeatIndex,
                          "the frame's end shows the parent anchor");
          checks.checkEq (timesSpin->value (),
                          static_cast<int> (addedRepeatTimes),
                          "the frame's times shows one");
        });

  // Without sub-intervals, times=2 repeats exactly twice and times=1 shows
  // the sequence exactly once.
  registry.add (
      "repeat.timesSemantics",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeRepeatedPairWorkout ()).has_value (),
              "workout loaded");
          auto *view{ fixture.workoutView () };
          checks.requireNotNull (view, "the view exists");
          view->resize (testViewWidth, testViewHeight);

          // Interval 0: parent-only repeat with times=2.
          const auto *first{ fixture.interval ({ 0 }) };
          checks.requireNotNull (first, "interval 0 exists");
          checks.checkEq (first->count (), expectedDoubleSequenceLength,
                          "times=2 expands the sequence to two");
          checks.checkEq (first->getRepeatCount (), repeatTimesDouble,
                          "repeat count is 2");
          // The second copy is displayed: interval 0 spans 1 min, so
          // 1.5 min lies inside the repeated parent.
          clickInPlot (*view, secondCopyMinute, PowerValues::absLower);
          checks.checkTrue (WorkoutViewTests::selectedInterval (*view)
                                == first,
                            "second copy of the parent is displayed");

          // Interval 1: times=1 must not repeat.
          const auto *second{ fixture.interval ({ 1 }) };
          checks.requireNotNull (second, "interval 1 exists");
          checks.checkEq (second->count (), expectedSingleSequenceLength,
                          "times=1 keeps a single element");
          checks.checkEq (second->getRepeatCount (), repeatTimesSingle,
                          "repeat count is 1");
          // Interval 1 spans [1, 2) min: its single copy is hit, a position
          // past it misses.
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
              fixture.loadWorkout (makeRepeatedParentWithRepeatWorkout ())
                  .has_value (),
              "workout loaded");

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
          checks.requireNotNull (view, "the view exists");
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

  // The tree shows the parent interval with its sub-interval and the repeat
  // row carrying the correct data, including the repeat's index.
  registry.add (
      "repeat.treeDisplay",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeRepeatedParentWithRepeatWorkout ())
                  .has_value (),
              "workout loaded");

          auto *model{ fixture.treeModel () };
          checks.requireNotNull (model, "the tree model exists");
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
          checks.requireNotNull (subItem, "the sub-interval item exists");
          checks.checkEq (WorkoutModel::pathOf (subItem),
                          (std::vector<std::size_t>{ 0, 0 }),
                          "sub-interval path");
          checks.checkEq (WorkoutModel::nodeType (subItem),
                          NodeType::IntervalType, "sub-interval node type");
          checks.checkTrue (
              !WorkoutModel::repeatIndexOf (subItem).has_value (),
              "sub-interval rows carry no repeat index");

          const auto repeatIndex{ model->index (1, 0, parentIndex) };
          checks.checkEq (
              model->data (repeatIndex, Qt::DisplayRole).toString (),
              QStringLiteral ("Repeat 2x"), "repeat row text");
          auto *repeatItem{ model->itemFromIndex (repeatIndex) };
          checks.requireNotNull (repeatItem, "the repeat item exists");
          checks.checkEq (WorkoutModel::pathOf (repeatItem),
                          (std::vector<std::size_t>{ 0 }),
                          "repeat row carries the parent path");
          checks.checkEq (WorkoutModel::nodeType (repeatItem),
                          NodeType::RepeatType, "repeat node type");
          checks.checkEq (
              WorkoutModel::repeatIndexOf (repeatItem)
                  .value_or (std::numeric_limits<std::size_t>::max ()),
              std::size_t{ 0 }, "repeat row carries its index");
        });

  // Selecting a repeat's tree row highlights its frame; the interval row and
  // the other repeat's frame stay unhighlighted.
  registry.add (
      "repeat.framesHighlightSelectedRepeat",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          checks.checkEq (fixture.repeatPanelCount (), 2,
                          "both repeats have a frame");
          checks.checkTrue (!frameIsHighlighted (fixture, 0),
                            "no frame is highlighted for the interval row");
          checks.checkTrue (!frameIsHighlighted (fixture, 1),
                            "no frame is highlighted for the interval row");

          checks.requireTrue (fixture.selectRepeatNode ({ 0 }, 0),
                              "first repeat row selected");
          checks.checkEq (fixture.selectedNodeType (), NodeType::RepeatType,
                          "the repeat row is selected");
          checks.checkTrue (frameIsHighlighted (fixture, 0),
                            "the selected repeat's frame is highlighted");
          checks.checkTrue (!frameIsHighlighted (fixture, 1),
                            "the other frame stays unhighlighted");

          checks.requireTrue (fixture.selectRepeatNode ({ 0 }, 1),
                              "second repeat row selected");
          checks.checkTrue (!frameIsHighlighted (fixture, 0),
                            "the first frame loses the highlight");
          checks.checkTrue (frameIsHighlighted (fixture, 1),
                            "the selected repeat's frame is highlighted");

          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "back to the interval row");
          checks.checkTrue (!frameIsHighlighted (fixture, 0),
                            "no frame is highlighted for the interval row");
          checks.checkTrue (!frameIsHighlighted (fixture, 1),
                            "no frame is highlighted for the interval row");
        });

  // Editing a repeat frame's controls writes the repeat's data back; the
  // times edit also updates the tree row's label.
  registry.add (
      "repeat.frameEditUpdatesRepeatData",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectRepeatNode ({ 0 }, 0),
                              "first repeat row selected");

          // The first repeat is parent..sub-interval at 2x. Raise its begin
          // to the sub-interval: begin 0 <= end 0 stays valid.
          auto *beginBox{ fixture.repeatPanelBegin (0) };
          checks.requireNotNull (beginBox, "the frame's begin combo exists");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, firstSubIntervalIndex),
              "sub-interval selected as begin");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireNotNull (interval, "interval 0 exists");
          const auto &repeats{ interval->getRepeats () };
          checks.checkEq (repeats.at (0).begin, firstSubIntervalIndex,
                          "the edited begin is stored");
          checks.checkEq (repeats.at (0).end, firstSubIntervalIndex,
                          "the end is untouched");

          // Raise the times to 5: the tree row's label follows.
          auto *timesSpin{ fixture.repeatPanelTimes (0) };
          checks.requireNotNull (timesSpin,
                                 "the frame's times spinbox exists");
          timesSpin->setValue (static_cast<int> (repeatTimesFive));
          checks.checkEq (repeats.at (0).times, repeatTimesFive,
                          "the edited times is stored");

          auto *model{ fixture.treeModel () };
          checks.requireNotNull (model, "the tree model exists");
          const auto parentIndex{ model->index (0, 0, model->index (0, 0)) };
          bool timesLabelSeen{ false };
          for (int row{ 0 }; row < model->rowCount (parentIndex); ++row)
            {
              const auto text = model
                                    ->data (model->index (row, 0, parentIndex),
                                            Qt::DisplayRole)
                                    .toString ();
              if (text == QStringLiteral ("Repeat 5x"))
                {
                  timesLabelSeen = true;
                }
            }
          checks.checkTrue (timesLabelSeen,
                            "the repeat row label follows the edited times");
        });

  // An edit whose begin would sit above the end is ignored: the stored
  // repeat keeps its valid boundaries.
  registry.add (
      "repeat.frameBeginAboveEndIsIgnored",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectRepeatNode ({ 0 }, 0),
                              "first repeat row selected");

          // The first repeat is parent..sub-interval. Raise its begin to the
          // sub-interval first: begin 0 <= end 0 stays valid.
          auto *beginBox{ fixture.repeatPanelBegin (0) };
          checks.requireNotNull (beginBox, "the frame's begin combo exists");
          checks.requireTrue (
              selectRepeatBoundary (*beginBox, firstSubIntervalIndex),
              "sub-interval selected as begin");
          const auto *interval{ fixture.interval ({ 0 }) };
          checks.requireNotNull (interval, "interval 0 exists");
          const auto &repeats{ interval->getRepeats () };
          checks.checkEq (repeats.at (0).begin, firstSubIntervalIndex,
                          "the valid begin edit is stored");

          // Lower the end to the parent: begin 0 above end -1 is invalid, so
          // the edit is ignored and the end stays at the sub-interval.
          auto *endBox{ fixture.repeatPanelEnd (0) };
          checks.requireNotNull (endBox, "the frame's end combo exists");
          checks.requireTrue (
              selectRepeatBoundary (*endBox, parentRepeatIndex),
              "parent selected as end");
          checks.checkEq (repeats.at (0).end, firstSubIntervalIndex,
                          "the invalid end edit is ignored");
        });

  // The frame's remove button removes that repeat from the workout, the tree
  // row disappears, and the selection falls back to the owning interval row.
  registry.add (
      "repeat.frameRemoveRemovesTheRepeat",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 1 }),
                              "interval 1 selected");
          checks.checkEq (fixture.repeatPanelCount (), 1,
                          "the existing repeat has a frame");
          checks.requireTrue (fixture.selectRepeatNode ({ 1 }, 0),
                              "repeat row selected");
          checks.checkTrue (frameIsHighlighted (fixture, 0),
                            "the selected repeat's frame is highlighted");

          auto *removeButton{ fixture.repeatPanelRemoveButton (0) };
          checks.requireNotNull (removeButton,
                                 "the frame's remove button exists");
          removeButton->click ();

          const auto *interval{ fixture.interval ({ 1 }) };
          checks.requireNotNull (interval, "interval 1 exists");
          checks.checkEq (interval->getRepeats ().size (), std::size_t{ 0 },
                          "repeat removed from the workout");
          checks.checkEq (interval->count (), expectedSingleSequenceLength,
                          "sequence collapses to one element");
          auto *model{ fixture.treeModel () };
          checks.requireNotNull (model, "the tree model exists");
          checks.checkEq (
              model->rowCount (model->index (1, 0, model->index (0, 0))), 0,
              "tree repeat row removed");
          checks.checkEq (fixture.selectedNodeType (), NodeType::IntervalType,
                          "the selection falls back to the interval row");
        });

  // The repeat frames are real widgets stacked in the group's container: each
  // is parented into the container and carries its own boundary combos, times
  // spinbox and remove button.
  registry.add (
      "repeat.framesAreParentedAndCarryControls",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          auto *container{ fixture.repeatPanelContainer () };
          auto *frame{ fixture.repeatPanelFrame (0) };
          checks.requireTrue (container != nullptr && frame != nullptr,
                              "the container and the frame exist");
          checks.checkTrue (frame->parentWidget () == container,
                            "the frame is parented into the container");

          auto *beginBox{ fixture.repeatPanelBegin (0) };
          auto *endBox{ fixture.repeatPanelEnd (0) };
          auto *timesSpin{ fixture.repeatPanelTimes (0) };
          auto *removeButton{ fixture.repeatPanelRemoveButton (0) };
          checks.requireTrue (beginBox != nullptr && endBox != nullptr
                                  && timesSpin != nullptr
                                  && removeButton != nullptr,
                              "the frame's controls exist");
          checks.checkTrue (beginBox->parentWidget () == frame,
                            "the begin combo belongs to the frame");
          checks.checkTrue (endBox->parentWidget () == frame,
                            "the end combo belongs to the frame");
          checks.checkTrue (timesSpin->parentWidget () == frame,
                            "the times spinbox belongs to the frame");
          checks.checkTrue (removeButton->parentWidget () == frame,
                            "the remove button belongs to the frame");
        });

  // The repeat group's add and remove buttons are glyph-only: a plain plus
  // and minus character stand in for a word or a themed icon.
  registry.add (
      "repeat.buttonsAreGlyphOnly",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          auto *addButton{ fixture.addRepeatButton () };
          auto *removeButton{ fixture.repeatPanelRemoveButton (0) };
          checks.requireTrue (addButton != nullptr && removeButton != nullptr,
                              "the add and remove buttons exist");
          checks.checkEq (addButton->text (), QStringLiteral ("+"),
                          "the add button carries the plus glyph");
          checks.checkEq (removeButton->text (), QStringLiteral ("-"),
                          "the remove button carries the minus glyph");
        });

  // The repeat frame's remove button spans the frame grid's full width.
  registry.add (
      "repeat.removeButtonSpansPanelGridWidth",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          auto *frame{ fixture.repeatPanelFrame (0) };
          checks.requireNotNull (frame, "the repeat frame exists");
          auto *frameLayout{ qobject_cast<QGridLayout *> (frame->layout ()) };
          checks.requireNotNull (frameLayout,
                                 "the frame lays its controls in a grid");
          auto *removeButton{ fixture.repeatPanelRemoveButton (0) };
          checks.requireNotNull (removeButton, "the remove button exists");

          int removeIndex{ gridItemIndex (*frameLayout, *removeButton) };
          checks.requireTrue (removeIndex >= 0,
                              "the remove button is laid out in the grid");
          int row{ 0 };
          int column{ 0 };
          int rowSpan{ 0 };
          int columnSpan{ 0 };
          frameLayout->getItemPosition (removeIndex, &row, &column, &rowSpan,
                                        &columnSpan);
          checks.checkEq (column, 0,
                          "the remove button starts in the grid's first "
                          "column");
          checks.checkEq (columnSpan, frameLayout->columnCount (),
                          "the remove button spans the frame's full width");
        });

  // The repeat group lays its controls in a grid: the add button sits in a
  // prototype repeat frame (same object name, hence the same styling as the
  // frames) below a full-width spacer, and the button spans the frame's full
  // width.
  registry.add (
      "repeat.addButtonIsFullWidthSeparatedBySpacer",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          auto *addButton{ fixture.addRepeatButton () };
          checks.requireNotNull (addButton, "the add button exists");

          // The add button lives in a prototype repeat frame: carrying the
          // same object name as the frames, so it renders with the identical
          // frame styling and the same visual standing.
          auto *prototypeFrame
              = qobject_cast<QFrame *> (addButton->parentWidget ());
          checks.requireNotNull (prototypeFrame,
                                 "the add button lives in a prototype frame");
          checks.checkEq (prototypeFrame->objectName (),
                          QStringLiteral ("repeatPanelFrame"),
                          "the prototype frame carries the frame styling");

          auto *group
              = qobject_cast<QGroupBox *> (prototypeFrame->parentWidget ());
          checks.requireNotNull (
              group, "the prototype frame's parent is the group box");
          auto *groupLayout{ qobject_cast<QGridLayout *> (group->layout ()) };
          checks.requireNotNull (groupLayout,
                                 "the group lays its controls in a grid");

          // The prototype frame spans the group grid's full width and sits
          // below the repeat frame container.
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
          auto *container{ fixture.repeatPanelContainer () };
          checks.requireNotNull (container, "the frame container exists");
          int containerIndex{ gridItemIndex (*groupLayout, *container) };
          checks.requireTrue (containerIndex >= 0,
                              "the frame container is laid out in the group "
                              "grid");
          int containerRow{ 0 };
          int containerColumn{ 0 };
          int containerRowSpan{ 0 };
          int containerColumnSpan{ 0 };
          groupLayout->getItemPosition (containerIndex, &containerRow,
                                        &containerColumn, &containerRowSpan,
                                        &containerColumnSpan);
          checks.checkTrue (frameRow > containerRow,
                            "the prototype frame sits below the frame stack");

          // The add button spans the prototype frame's grid's full width.
          auto *prototypeLayout
              = qobject_cast<QGridLayout *> (prototypeFrame->layout ());
          checks.requireNotNull (prototypeLayout,
                                 "the prototype frame lays its button in a "
                                 "grid");
          int buttonIndex{ gridItemIndex (*prototypeLayout, *addButton) };
          checks.requireTrue (buttonIndex >= 0,
                              "the add button is laid out in the frame grid");
          int buttonRow{ 0 };
          int buttonColumn{ 0 };
          int buttonRowSpan{ 0 };
          int buttonColumnSpan{ 0 };
          prototypeLayout->getItemPosition (buttonIndex, &buttonRow,
                                            &buttonColumn, &buttonRowSpan,
                                            &buttonColumnSpan);
          checks.checkEq (buttonColumnSpan, prototypeLayout->columnCount (),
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
  // its frame's margins) render at the same width once the window is shown.
  registry.add (
      "repeat.addAndRemoveButtonsHaveEqualWidth",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");

          // Show at a fixed size so the layout settles deterministically.
          auto &window{ fixture.window () };
          window.setWindowState (Qt::WindowNoState);
          window.resize (testWindowWidth, testWindowHeight);
          window.show ();
          QApplication::processEvents ();

          auto *addButton{ fixture.addRepeatButton () };
          auto *removeButton{ fixture.repeatPanelRemoveButton (0) };
          checks.requireTrue (addButton != nullptr && removeButton != nullptr,
                              "the add and remove buttons exist");
          checks.checkEq (addButton->width (), removeButton->width (),
                          "the add and remove buttons render at the same "
                          "width");
        });

  // Switching the workout basis erases the intervals; the repeat frames go
  // with them.
  registry.add (
      "repeat.framesClearedOnWorkoutTypeChange",
      [] (testing::FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makeTwoRepeatWorkout ()).has_value (),
              "workout loaded");
          checks.requireTrue (fixture.selectInterval ({ 0 }),
                              "interval 0 selected");
          checks.checkEq (fixture.repeatPanelCount (), 2,
                          "both repeats have a frame");

          // The basis switch erases the intervals; the frames go with them.
          const auto result{
            fixture.switchWorkoutType (QDialogButtonBox::Yes),
          };
          checks.checkTrue (result.dialogSeen && result.clicked
                                && !result.failed,
                            "the basis change is confirmed");
          checks.checkEq (fixture.repeatPanelCount (), 0,
                          "the repeat frames are cleared");
        });
}