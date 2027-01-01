module mainwindow;

import std;
import Qt;
import workoutlib;
import workoutmodel;
import workoutcommon;
import workoutview;
import color;
import settings;
import qobjectptr;

using namespace Qt::StringLiterals;
using namespace QColorConstants;
using namespace Colors;

/**
 * @brief Synchronizes all workout controls to the current workout.
 *
 * @post The intensity basis, the capacity spinbox, the intensity unit combo
 *       (reset to the default display unit) and the duration unit combo are
 *       re-synced with signals blocked, the plot's time axis follows the
 *       duration unit, the intensity suffixes are refreshed, and
 *       m_previousIntensityUnit tracks the resolved current unit.
 */
void MainWindowUI::synchronizeWorkoutControls ()
{
  m_intensityBasis = basisForWorkout (*m_workout);
  {
    QSignalBlocker blocker{ m_workoutTypeBox };
    m_workoutTypeBox->setCurrentIndex (
        static_cast<int> (std::to_underlying (m_intensityBasis)));
  }
  rebindCapacitySpinbox ();
  populateIntensityUnitBox ();
  {
    QSignalBlocker blocker{ m_durationUnitBox };
    // Files carry no units: reset to the default display unit.
    m_durationUnitBox->setCurrentIndex (minutesDurationUnitIndex);
  }
  // The combo reset above blocks its signal, so sync the plot directly.
  m_workoutView->setTimeAxisInMinutes (durationInMinutes ());
  m_previousIntensityUnit
      = currentIntensityUnit ().value_or (m_previousIntensityUnit);
  updateIntensitySuffixes ();
}

/**
 * @brief Fills the interval panel from the selected interval.
 *
 * @param interval The interval to display; nullptr is ignored.
 * @post The low and high target spinboxes show the interval's targets
 *       converted to the current global unit and clamped, the duration
 *       spinbox shows the duration in the current display unit, and the
 *       sub-interval list and repeat controls are populated. The
 *       differing-targets flag follows the two populated spinbox values. The
 *       m_populatingFields guard keeps the value-changed handlers from writing
 *       the populated values back.
 */
void MainWindowUI::populateIntervalPanel (Workouts::Interval *interval)
{
  if (interval == nullptr)
    {
      return;
    }
  m_populatingFields = true;

  // Units are workout-wide: convert both targets into the current global
  // unit through the workoutlib getters; a failed conversion falls back to
  // the stored value.
  auto intensity{ interval->getIntensity () };
  const auto rawLow{ intensity.getTarget (Workouts::Level::Low) };
  const auto rawHigh{ intensity.getTarget (Workouts::Level::High) };
  const auto unit{ currentIntensityUnit () };
  const auto displayedLow
      = unit ? convertIntensityToUnit (intensity, *unit, Workouts::Level::Low)
                   .value_or (rawLow)
             : rawLow;
  const auto displayedHigh
      = unit ? convertIntensityToUnit (intensity, *unit, Workouts::Level::High)
                   .value_or (rawHigh)
             : rawHigh;
  m_intensityValueLow->setValue (
      std::clamp<int> (static_cast<int> (displayedLow), 1, intensityMaxValue));
  m_intensityValueHigh->setValue (std::clamp<int> (
      static_cast<int> (displayedHigh), 1, intensityMaxValue));

  // Duration display follows the global duration unit; the model always
  // stores seconds.
  const bool inMinutes{ durationInMinutes () };
  const auto seconds{ interval->getDuration ().count () };
  m_durationValue->setValue (inMinutes ? static_cast<double> (seconds)
                                             / secondsPerMinute
                                       : static_cast<double> (seconds));

  populateSubIntervalList (interval);
  populateRepeatControls (interval);
  m_populatingFields = false;
  // The flag tracks the two spinbox values: a populated interval whose
  // targets differ asks for the save guard on pair-less formats.
  m_intensityTargetsDiffer
      = m_intensityValueLow->value () != m_intensityValueHigh->value ();
}

/**
 * @brief Fills the workout panel from the workout.
 *
 * @post The name and notes editors show the workout's name and notes, and
 *       the statistics labels are refreshed. The guard keeps textChanged
 *       from writing the populated values back into the workout.
 */
void MainWindowUI::populateWorkoutPanel ()
{
  m_populatingFields = true;
  m_workoutNameEdit->setText (QString::fromStdString (m_workout->getName ()));
  m_workoutNotesEdit->setPlainText (
      QString::fromStdString (m_workout->getNotes ()));
  m_populatingFields = false;
  updateWorkoutStatistics ();
}

/**
 * @brief Writes the name edit back to the workout.
 *
 * @param name The new workout name.
 * @post Runs only for user edits (population is guarded): the workout's name
 *       is updated, the tree root row is kept in sync, and the dirty state
 *       is marked.
 */
void MainWindowUI::onWorkoutNameChanged (const QString &name)
{
  if (m_populatingFields)
    {
      return;
    }
  m_workout->setName (name.toStdString ());
  if (auto *root{ m_workoutTreeModel->workoutItem () }; root != nullptr)
    {
      root->setText (name);
    }
  markDirty ();
}

/**
 * @brief Writes the notes edit back to the workout.
 *
 * @post Runs only for user edits (population is guarded): the workout's
 *       notes are updated and the dirty state is marked.
 */
void MainWindowUI::onWorkoutNotesChanged ()
{
  if (m_populatingFields)
    {
      return;
    }
  m_workout->setNotes (m_workoutNotesEdit->toPlainText ().toStdString ());
  markDirty ();
}

/**
 * @brief Refreshes the statistics labels from the workout.
 *
 * @post The duration label always shows the total duration as HH:MM:SS;
 *       Bike Stress Score and Bike Intensity stay placeholders ("—") while the
 * library cannot compute them (heart-rate workout, empty workout).
 */
void MainWindowUI::updateWorkoutStatistics ()
{
  m_statDurationLabel->setText (
      formatDuration (m_workout->getTotalDuration ()));

  const auto bikeStressScore{ m_workout->getBikeStressScore () };
  m_statBikeStressScoreLabel->setText (
      bikeStressScore ? QString::number (bikeStressScore.value ())
                      : QStringLiteral ("—"));

  const auto bikeIntensity{ m_workout->getBikeIntensity () };
  m_statBikeIntensityLabel->setText (
      bikeIntensity ? QString::number (bikeIntensity.value (), 'f',
                                       bikeIntensityDecimals)
                    : QStringLiteral ("—"));
}

/**
 * @brief Formats a duration as HH:MM:SS.
 *
 * @param duration The duration to format.
 * @return The duration as "HH:MM:SS", the format the statistics labels use.
 */
QString MainWindowUI::formatDuration (std::chrono::seconds duration)
{
  const auto totalSeconds{ duration.count () };
  const auto hours{ totalSeconds / secondsPerHour };
  const auto minutes{ (totalSeconds % secondsPerHour) / secondsPerMinute };
  const auto seconds{ totalSeconds % secondsPerMinute };
  return QString::fromStdString (
      std::format ("{:02}:{:02}:{:02}", hours, minutes, seconds));
}

/**
 * @brief Lists the selected interval's sub-intervals in the panel's list view.
 *
 * @param interval The interval whose sub-intervals are listed; nullptr
 *        clears the list.
 * @post The list holds one non-editable entry per sub-interval.
 */
void MainWindowUI::populateSubIntervalList (const Workouts::Interval *interval)
{
  m_subIntervalListModel->clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &subIntervals{ interval->getSubIntervals () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      QStandardItem *item
          = new QStandardItem (tr ("Sub-interval %1").arg (index + 1));
      item->setEditable (false);
      m_subIntervalListModel->appendRow (item);
    }
}

/**
 * @brief Syncs the panel's add/remove button states to the selection.
 *
 * @post The top-level remove is enabled only for a single selected interval,
 *       the sub-interval remove only for a nested selection (path length
 *       >= 2), and the add buttons only for a selected interval; the repeat
 *       remove additionally requires a repeat list selection.
 */
void MainWindowUI::updateButtonStates ()
{
  const bool isInterval{ m_selectedNodeType == NodeType::IntervalType };
  m_removeIntervalAction->setEnabled (isInterval
                                      && m_selectedPath.size () == 1);
  m_removeSubIntervalButton->setEnabled (isInterval
                                         && m_selectedPath.size () >= 2);
  m_addSubIntervalButton->setEnabled (isInterval);
  m_addRepeatButton->setEnabled (isInterval);
  m_removeRepeatButton->setEnabled (isInterval && hasRepeatSelection ());
}

/**
 * @brief Writes the low target spinbox value to the selected interval.
 *
 * @param value The new low intensity target in the current unit.
 * @post Runs only for user edits on a selected interval; population and
 *       transient zero values are guarded (zero is outside the editor's
 *       range and would draw a zero-height interval). Otherwise the high
 *       spinbox is raised with the new low value when it would fall below it
 *       (the high target never falls below the low one), both targets are
 *       written in the current unit, the differing-targets flag follows the
 *       two spinbox values, the dirty state is marked, the model and view are
 *       refreshed, and the interval's tree row is re-selected.
 */
void MainWindowUI::onIntensityLowChanged (int value)
{
  // Clearing a spinbox can transiently report zero on some Qt versions.
  // Zero is outside the editor's range and would draw a zero-height
  // interval.
  if (m_populatingFields || value <= 0 || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  // The high target never falls below the low one: raising the low value
  // above the high spinbox raises the high value with it. The guarded setValue
  // keeps the high handler from writing back on its own.
  if (value > m_intensityValueHigh->value ())
    {
      m_populatingFields = true;
      m_intensityValueHigh->setValue (value);
      m_populatingFields = false;
    }
  const auto highValue{ m_intensityValueHigh->value () };
  interval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (value),
                               static_cast<std::uint16_t> (highValue) },
      *unit });
  m_intensityTargetsDiffer = value != highValue;
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Writes the high target spinbox value to the selected interval.
 *
 * @param value The new high intensity target in the current unit.
 * @post Runs only for user edits on a selected interval; population and
 *       transient zero values are guarded. Otherwise the low spinbox is
 *       lowered with the new high value when it would exceed it (the high
 *       target never falls below the low one), both targets are written in the
 *       current unit, the differing-targets flag follows the two spinbox
 *       values, the dirty state is marked, the model and view are refreshed,
 *       and the interval's tree row is re-selected.
 */
void MainWindowUI::onIntensityHighChanged (int value)
{
  // Clearing a spinbox can transiently report zero on some Qt versions;
  // zero is outside the editor's range.
  if (m_populatingFields || value <= 0 || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  // The high target never falls below the low one: lowering the high value
  // below the low spinbox lowers the low value with it. The guarded setValue
  // keeps the low handler from writing back on its own.
  if (value < m_intensityValueLow->value ())
    {
      m_populatingFields = true;
      m_intensityValueLow->setValue (value);
      m_populatingFields = false;
    }
  const auto lowValue{ m_intensityValueLow->value () };
  interval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (lowValue),
                               static_cast<std::uint16_t> (value) },
      *unit });
  m_intensityTargetsDiffer = lowValue != value;
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Writes the duration spinbox value to the selected interval.
 *
 * @param value The new duration in the current display unit.
 * @post Runs only for user edits on a selected interval (population is
 *       guarded). The value is converted to seconds (the model unit),
 *       written to the interval, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void MainWindowUI::onDurationChanged (double value)
{
  if (m_populatingFields || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const bool inMinutes{ durationInMinutes () };
  const auto seconds = inMinutes ? std::lround (value * secondsPerMinute)
                                 : static_cast<long long> (value);
  interval->setDuration (std::chrono::seconds (seconds));
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Appends a top-level interval with the default values.
 *
 * @post Without a resolvable intensity unit nothing happens. Otherwise a new
 *       interval with the default intensity in the current unit and the
 *       default duration is appended, the dirty state is marked, the model
 *       and view are refreshed, and the new row is selected.
 */
void MainWindowUI::addTopLevelIntervalAction ()
{
  using namespace Workouts;
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  m_workout->addInterval (Interval{
      Intensity{ IntensityPair{ defaultIntensity, defaultIntensity }, *unit },
      std::chrono::seconds (defaultDurationSeconds) });
  markDirty ();
  refreshModelAndView ();
  selectTopLevelRow (m_workout->getIntervals ().size () - 1);
}

/**
 * @brief Removes the selected top-level interval.
 *
 * @post Only a single selected top-level interval is removed; other
 *       selections are ignored. On removal the dirty state is marked, the
 *       model and view are refreshed, and the selection is cleared.
 */
void MainWindowUI::removeTopLevelIntervalAction ()
{
  if (m_selectedNodeType != NodeType::IntervalType
      || m_selectedPath.size () != 1)
    {
      return;
    }
  const auto interval{ m_workout->intervalAt (m_selectedPath) };
  if (!interval)
    {
      return;
    }
  auto *target{ interval.value () };
  // removeIntervals takes a half-open iterator range; step past the
  // removed interval with the iterator's own increment rather than raw
  // pointer arithmetic.
  auto first{ Workouts::Intervals::iterator{ target } };
  auto last{ first };
  ++last;
  m_workout->removeIntervals (first, last);
  markDirty ();
  refreshModelAndView ();
  clearIntervalSelection ();
}

/**
 * @brief Appends a sub-interval built from the panel's inputs.
 *
 * @post Without a selected interval or a resolvable intensity unit nothing
 *       happens. Otherwise a sub-interval with the input intensity in the
 *       current unit and the input duration (converted to seconds) is added
 *       to the selected interval, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void MainWindowUI::addSubIntervalAction ()
{
  using namespace Workouts;
  if (m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  const bool inMinutes{ durationInMinutes () };
  const auto seconds
      = inMinutes
            ? std::lround (m_subIntervalDuration->value () * secondsPerMinute)
            : static_cast<long long> (m_subIntervalDuration->value ());
  interval->addSubInterval (Interval{
      Intensity{
          IntensityPair{
              static_cast<std::uint16_t> (m_subIntervalIntensity->value ()),
              static_cast<std::uint16_t> (m_subIntervalIntensity->value ()) },
          *unit },
      std::chrono::seconds (seconds) });
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Removes the selected sub-interval.
 *
 * @post Only a nested selection (path length >= 2) removes a sub-interval;
 *       other selections are ignored. The index is resolved from the
 *       selection, so removal cannot fail (handled defensively to honour the
 *       nodiscard contract). On removal the dirty state is marked, the model
 *       and view are refreshed, and the selection is cleared.
 */
void MainWindowUI::removeSubIntervalAction ()
{
  if (m_selectedNodeType != NodeType::IntervalType
      || m_selectedPath.size () < 2)
    {
      return;
    }
  auto parentPath{ m_selectedPath };
  parentPath.pop_back ();
  const std::size_t subIndex{ m_selectedPath.back () };
  const auto parent{ m_workout->intervalAt (parentPath) };
  if (!parent)
    {
      return;
    }
  // The index was just resolved from the selection, so removal cannot fail;
  // handle the error defensively to honour the nodiscard contract.
  if (const auto removed{ parent.value ()->removeSubInterval (subIndex) };
      !removed)
    {
      return;
    }
  markDirty ();
  refreshModelAndView ();
  clearIntervalSelection ();
}

/**
 * @brief Reloads the tree and plot from the current workout.
 *
 * @post Both views show the current workout, the New button's state stays in
 *       sync with the input existence, the save actions follow the dirty
 *       state (recorded via markDirty, reset via markClean), and the
 *       statistics labels are refreshed. Every data change funnels through
 *       here.
 */
void MainWindowUI::refreshModelAndView ()
{
  m_workoutTreeModel->reload (m_workout.get ());
  m_workoutView->reload (m_workout.get ());
  // Every data change funnels through here, so the New button's state
  // stays in sync with the input existence.
  updateNewActionState ();
  // The save actions follow the dirty state, which mutations record via
  // markDirty and adopt/save reset via markClean.
  updateSaveActionState ();
  // The statistics labels follow every data change as well.
  updateWorkoutStatistics ();
}
