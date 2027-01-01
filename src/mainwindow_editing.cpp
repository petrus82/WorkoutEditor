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
 * @param highlightSubIndex The sub-interval whose frame is highlighted; the
 *        top-level interval and repeat rows pass nullopt.
 * @param highlightRepeatIndex The repeat whose frame is highlighted; the
 *        interval rows pass nullopt.
 * @post The low and high target spinboxes show the interval's targets
 *       converted to the current global unit and clamped, the duration
 *       spinbox shows the duration in the current display unit, and the
 *       sub-interval and repeat panels are populated. The differing-targets
 *       flag follows the two populated spinbox values. The m_populatingFields
 *       guard keeps the value-changed handlers from writing the populated
 *       values back.
 */
void MainWindowUI::populateIntervalPanel (
    Workouts::Interval *interval, std::optional<std::size_t> highlightSubIndex,
    std::optional<std::size_t> highlightRepeatIndex)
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

  populateSubIntervalPanels (interval, highlightSubIndex);
  populateRepeatPanels (interval, highlightRepeatIndex);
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
 * @brief Rebuilds the sub-interval panels from an interval's sub-intervals.
 *
 * @param interval The interval whose sub-intervals become panels; nullptr
 *        clears the panels.
 * @param highlightSubIndex The sub-interval whose frame carries the selected
 *        highlight; nullopt highlights none.
 * @post Every existing panel is removed and one panel is created per
 *       sub-interval, in the workout's sub-interval order. Each panel is a
 *       QFrame showing the sub-interval's low and high targets (converted to
 *       the current display unit) and duration (in the current duration unit)
 *       in its spinboxes and carries a remove button. The frame named by
 *       @p highlightSubIndex carries the "selected" dynamic property, which
 *       the frame stylesheet turns into the highlight. The panels are stacked
 *       in the container above the group's Add button. Population runs under
 *       m_populatingFields, so the spinbox handlers do not write the populated
 *       values back.
 */
void MainWindowUI::populateSubIntervalPanels (
    const Workouts::Interval *interval,
    std::optional<std::size_t> highlightSubIndex)
{
  // Remove and destroy every existing panel; the container's own layout stays.
  // takeAt transfers ownership of the layout item to the caller: the panel
  // widget is destroyed explicitly so the rebuild leaves no stale children,
  // and the item itself is owned by the caller. Neither QWidget nor
  // QLayoutItem carries the gsl::owner annotation, hence the justified
  // suppressions below (widget() is null for non-widget items, and deleting
  // a null pointer is a no-op).
  for (QLayoutItem *item{ m_subIntervalPanelLayout->takeAt (0) };
       item != nullptr; item = m_subIntervalPanelLayout->takeAt (0))
    {
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      delete item->widget ();
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      delete item;
    }
  m_subIntervalPanels.clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &subIntervals{ interval->getSubIntervals () };
  const bool inMinutes{ durationInMinutes () };
  const auto unit{ currentIntensityUnit () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      auto *panel = getQtObjectPtr<QFrame> (m_subIntervalPanelContainer);
      panel->setObjectName ("subIntervalPanelFrame");
      panel->setFrameShape (QFrame::NoFrame);
      // The selected sub-interval's frame carries the dynamic property the
      // stylesheet turns into the highlight (see frameStyleSheet).
      if (highlightSubIndex && *highlightSubIndex == index)
        {
          panel->setProperty ("selected", true);
        }
      auto *panelLayout = getQtObjectPtr<QGridLayout> (panel);
      panelLayout->setContentsMargins (groupBoxMargins);
      panelLayout->setVerticalSpacing (fieldSpacing);
      // Join the container's stack: the layout sizes the frame to its
      // controls and stretches it to the group's full width. Without this the
      // frame is an orphaned child rendered at its sizeHint (see the removal
      // loop above, which clears the layout, not the orphaned children).
      m_subIntervalPanelLayout->addWidget (panel);

      auto *titleLabel = getQtObjectPtr<QLabel> (
          tr ("Sub-interval %1").arg (index + 1), panel);
      panelLayout->addWidget (titleLabel, 0, 0, 1, 2);

      auto *lowSpin = getQtObjectPtr<QSpinBox> (panel);
      lowSpin->setRange (1, intensityMaxValue);
      lowSpin->setSuffix (" " + m_intensityUnitBox->currentText ());
      auto *highSpin = getQtObjectPtr<QSpinBox> (panel);
      highSpin->setRange (1, intensityMaxValue);
      highSpin->setSuffix (" " + m_intensityUnitBox->currentText ());
      auto *durationSpin = getQtObjectPtr<QDoubleSpinBox> (panel);
      configureDurationSpinbox (*durationSpin, inMinutes);

      // Populate from the sub-interval's data, converted to the display units.
      const auto &subInterval{ subIntervals.at (index) };
      auto intensity{ subInterval.getIntensity () };
      const auto rawLow{ intensity.getTarget (Workouts::Level::Low) };
      const auto rawHigh{ intensity.getTarget (Workouts::Level::High) };
      const auto displayedLow
          = unit ? convertIntensityToUnit (intensity, *unit,
                                           Workouts::Level::Low)
                       .value_or (rawLow)
                 : rawLow;
      const auto displayedHigh
          = unit ? convertIntensityToUnit (intensity, *unit,
                                           Workouts::Level::High)
                       .value_or (rawHigh)
                 : rawHigh;
      lowSpin->setValue (std::clamp<int> (static_cast<int> (displayedLow), 1,
                                          intensityMaxValue));
      highSpin->setValue (std::clamp<int> (static_cast<int> (displayedHigh), 1,
                                           intensityMaxValue));
      const auto seconds{ subInterval.getDuration ().count () };
      durationSpin->setValue (inMinutes ? static_cast<double> (seconds)
                                              / secondsPerMinute
                                        : static_cast<double> (seconds));

      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Low")), 1, 0);
      panelLayout->addWidget (lowSpin, 1, 1);
      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("High")), 2, 0);
      panelLayout->addWidget (highSpin, 2, 1);
      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Duration")), 3, 0);
      panelLayout->addWidget (durationSpin, 3, 1);

      // Glyph-only button: a plain minus character stands in for a word
      // label. It spans the panel grid's full width.
      auto *removeButton
          = getQtObjectPtr<QPushButton> (QStringLiteral ("-"), panel);
      panelLayout->addWidget (removeButton, 4, 0, 1, 2);

      // Wire the handlers; the captured index ties each panel to its own
      // sub-interval.
      QObject::connect (lowSpin, &QSpinBox::valueChanged, this,
                        [this, index] (int value)
                          { onSubIntervalPanelLowChanged (index, value); });
      QObject::connect (highSpin, &QSpinBox::valueChanged, this,
                        [this, index] (int value)
                          { onSubIntervalPanelHighChanged (index, value); });
      QObject::connect (
          durationSpin, &QDoubleSpinBox::valueChanged, this,
          [this, index] (double value)
            { onSubIntervalPanelDurationChanged (index, value); });
      QObject::connect (removeButton, &QPushButton::clicked, this,
                        [this, index]
                          { removeSubIntervalPanelAction (index); });

      m_subIntervalPanels.push_back (SubIntervalPanel{
          .frame = panel,
          .low = lowSpin,
          .high = highSpin,
          .duration = durationSpin,
          .remove = removeButton,
      });
    }
}

/**
 * @brief Syncs the panel's add/remove button states to the selection.
 *
 * @post The top-level remove is enabled only for a single selected interval,
 *       and the add buttons only for a selected interval. The sub-interval and
 *       repeat remove buttons live on their panels and are enabled whenever
 *       their panel exists, so they carry no selection-driven state here.
 */
void MainWindowUI::updateButtonStates ()
{
  const bool isInterval{ m_selectedNodeType == NodeType::IntervalType };
  m_removeIntervalAction->setEnabled (isInterval
                                      && m_selectedPath.size () == 1);
  m_addSubIntervalButton->setEnabled (isInterval);
  m_addRepeatButton->setEnabled (isInterval);
}

/**
 * @brief Writes the low target spinbox value to the panel's interval.
 *
 * @param value The new low intensity target in the current unit.
 * @post Runs only for user edits on a selected interval; population and
 *       transient zero values are guarded (zero is outside the editor's
 *       range and would draw a zero-height interval). Otherwise the high
 *       spinbox is raised with the new low value when it would fall below it
 *       (the high target never falls below the low one), both targets are
 *       written to the panel's interval (the top-level interval, even when a
 *       sub-interval is selected) in the current unit, the differing-targets
 *       flag follows the two spinbox values, the dirty state is marked, and
 *       the model and view are refreshed while the selection is preserved, so
 *       the sub-interval frames are not rebuilt and the highlight stays.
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
  const auto selected{ selectedPanelInterval () };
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
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes the high target spinbox value to the panel's interval.
 *
 * @param value The new high intensity target in the current unit.
 * @post Runs only for user edits on a selected interval; population and
 *       transient zero values are guarded. Otherwise the low spinbox is
 *       lowered with the new high value when it would exceed it (the high
 *       target never falls below the low one), both targets are written to
 *       the panel's interval (the top-level interval, even when a sub-interval
 *       is selected) in the current unit, the differing-targets flag follows
 *       the two spinbox values, the dirty state is marked, and the model and
 *       view are refreshed while the selection is preserved, so the
 *       sub-interval frames are not rebuilt and the highlight stays.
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
  const auto selected{ selectedPanelInterval () };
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
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes a sub-interval panel's low target to that sub-interval.
 *
 * @param index The sub-interval's index within the top-level interval's
 *        sub-intervals (the panels belong to the top-level interval).
 * @param value The new low intensity target in the current unit.
 * @post Runs only for user edits on a resolvable sub-interval; population and
 *       transient zero values are guarded (zero is outside the editor's
 * range). Otherwise the panel's high spinbox is raised with the new low value
 * when it would fall below it (the high target never falls below the low one),
 *       both targets are written to the sub-interval in the current unit, the
 *       dirty state is marked, and the model and view are refreshed while the
 *       selection is preserved so the panel being edited is not rebuilt.
 */
void MainWindowUI::onSubIntervalPanelLowChanged (std::size_t index, int value)
{
  // Clearing a spinbox can transiently report zero on some Qt versions;
  // zero is outside the editor's range.
  if (m_populatingFields || value <= 0 || index >= m_subIntervalPanels.size ())
    {
      return;
    }
  auto subPath{ selectedPanelPath () };
  if (subPath.empty ())
    {
      return;
    }
  subPath.push_back (index);
  const auto sub{ m_workout->intervalAt (subPath) };
  if (!sub)
    {
      return;
    }
  auto *subInterval{ sub.value () };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  // The high target never falls below the low one: raising the low value
  // above the panel's high value raises it with it. The guarded setValue
  // keeps the high handler from reacting on its own.
  if (value > m_subIntervalPanels.at (index).high->value ())
    {
      m_populatingFields = true;
      m_subIntervalPanels.at (index).high->setValue (value);
      m_populatingFields = false;
    }
  const auto highValue{ m_subIntervalPanels.at (index).high->value () };
  subInterval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (value),
                               static_cast<std::uint16_t> (highValue) },
      *unit });
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes a sub-interval panel's high target to that sub-interval.
 *
 * @param index The sub-interval's index within the top-level interval's
 *        sub-intervals (the panels belong to the top-level interval).
 * @param value The new high intensity target in the current unit.
 * @post Runs only for user edits on a resolvable sub-interval; population and
 *       transient zero values are guarded. Otherwise the panel's low spinbox
 * is lowered with the new high value when it would exceed it (the high target
 * never falls below the low one), both targets are written to the sub-interval
 * in the current unit, the dirty state is marked, and the model and view are
 * refreshed while the selection is preserved so the panel being edited is not
 * rebuilt.
 */
void MainWindowUI::onSubIntervalPanelHighChanged (std::size_t index, int value)
{
  // Clearing a spinbox can transiently report zero on some Qt versions;
  // zero is outside the editor's range.
  if (m_populatingFields || value <= 0 || index >= m_subIntervalPanels.size ())
    {
      return;
    }
  auto subPath{ selectedPanelPath () };
  if (subPath.empty ())
    {
      return;
    }
  subPath.push_back (index);
  const auto sub{ m_workout->intervalAt (subPath) };
  if (!sub)
    {
      return;
    }
  auto *subInterval{ sub.value () };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  // The high target never falls below the low one: lowering the high value
  // below the panel's low value lowers it with it. The guarded setValue
  // keeps the low handler from reacting on its own.
  if (value < m_subIntervalPanels.at (index).low->value ())
    {
      m_populatingFields = true;
      m_subIntervalPanels.at (index).low->setValue (value);
      m_populatingFields = false;
    }
  const auto lowValue{ m_subIntervalPanels.at (index).low->value () };
  subInterval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (lowValue),
                               static_cast<std::uint16_t> (value) },
      *unit });
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes a sub-interval panel's duration to that sub-interval.
 *
 * @param index The sub-interval's index within the top-level interval's
 *        sub-intervals (the panels belong to the top-level interval).
 * @param value The new duration in the current display unit.
 * @post Runs only for user edits on a resolvable sub-interval (population is
 *       guarded). The value is converted to seconds (the model unit), written
 * to the sub-interval, the dirty state is marked, and the model and view are
 *       refreshed while the selection is preserved so the panel being edited
 * is not rebuilt.
 */
void MainWindowUI::onSubIntervalPanelDurationChanged (std::size_t index,
                                                      double value)
{
  if (m_populatingFields || index >= m_subIntervalPanels.size ())
    {
      return;
    }
  auto subPath{ selectedPanelPath () };
  if (subPath.empty ())
    {
      return;
    }
  subPath.push_back (index);
  const auto sub{ m_workout->intervalAt (subPath) };
  if (!sub)
    {
      return;
    }
  const bool inMinutes{ durationInMinutes () };
  const auto seconds = inMinutes ? std::lround (value * secondsPerMinute)
                                 : static_cast<long long> (value);
  sub.value ()->setDuration (std::chrono::seconds (seconds));
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes the duration spinbox value to the panel's interval.
 *
 * @param value The new duration in the current display unit.
 * @post Runs only for user edits on a selected interval (population is
 *       guarded). The value is converted to seconds (the model unit), written
 *       to the panel's interval (the top-level interval, even when a
 *       sub-interval is selected), the dirty state is marked, and the model
 *       and view are refreshed while the selection is preserved, so the
 *       sub-interval frames are not rebuilt and the highlight stays.
 */
void MainWindowUI::onDurationChanged (double value)
{
  if (m_populatingFields || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedPanelInterval () };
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
  refreshModelAndViewPreservingSelection ();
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
 * @brief Appends a sub-interval with the default values to the panel's
 *        interval.
 *
 * @post Without a resolvable panel interval or a resolvable intensity unit
 *       nothing happens. Otherwise a sub-interval with the standard intensity
 *       in both targets (current unit) and the default duration is added to
 *       the panel's interval (the top-level interval, even when a sub-interval
 *       is selected), the dirty state is marked, the model and view are
 *       refreshed, and the previous selection is re-established so the
 *       sub-interval panels are rebuilt and the new sub-interval's editable
 *       panel appears.
 */
void MainWindowUI::addSubIntervalAction ()
{
  using namespace Workouts;
  const auto selected{ selectedPanelInterval () };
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
  const auto previousPath{ m_selectedPath };
  // The new sub-interval starts at the standard intensity in both targets and
  // the default duration; its panel then lets the user edit them.
  interval->addSubInterval (Interval{
      Intensity{ IntensityPair{ defaultIntensity, defaultIntensity }, *unit },
      std::chrono::seconds (defaultDurationSeconds) });
  markDirty ();
  refreshModelAndView ();
  // Re-establish the selection so the sub-interval panels are rebuilt and the
  // new sub-interval's editable panel appears.
  restoreSelectionAfterSubChange (previousPath);
}

/**
 * @brief Removes the sub-interval at the given index from the selected
 *        interval.
 *
 * @param index The sub-interval's index within the top-level interval's
 *        sub-intervals (the panels belong to the top-level interval).
 * @post Without a resolvable panel interval or with an out-of-range index
 *       nothing happens. Otherwise the sub-interval is removed from the
 * panel's interval, the dirty state is marked, the model and view are
 * refreshed, and the previous selection is re-established so the sub-interval
 * panels are rebuilt without the removed one (falling back to the top-level
 * row when the removed sub-interval was the selection).
 */
void MainWindowUI::removeSubIntervalPanelAction (std::size_t index)
{
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto previousPath{ m_selectedPath };
  // Handle a failed removal defensively to honour the nodiscard contract.
  if (const auto removed{ interval->removeSubInterval (index) }; !removed)
    {
      return;
    }
  markDirty ();
  refreshModelAndView ();
  // Re-establish the selection so the sub-interval panels are rebuilt without
  // the removed one.
  restoreSelectionAfterSubChange (previousPath);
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

/**
 * @brief Reloads the tree and plot from the workout while preserving the
 *        current selection.
 *
 * @post The tree model and the plot are reloaded from the workout. The
 *       tree-selection signal is blocked across the reload and the selected
 * row is restored silently, so the selection state and the interval panel are
 *       left untouched: the panel is not repopulated and its sub-interval
 *       and repeat panels are not rebuilt. A selected repeat row is restored
 *       by scanning the interval row's children for the repeat carrying the
 *       selected index, falling back to the interval row when that row no
 *       longer exists. Used by the panel edits, which must not tear down the
 *       panel being edited. The New, save and statistics states are refreshed
 *       as in refreshModelAndView.
 */
void MainWindowUI::refreshModelAndViewPreservingSelection ()
{
  const bool isIntervalSelection = m_selectedNodeType == NodeType::IntervalType
                                   && !m_selectedPath.empty ();
  const bool isRepeatSelection
      = m_selectedNodeType == NodeType::RepeatType && !m_selectedPath.empty ();
  std::optional<Workouts::Interval *> keptInterval;
  if (isIntervalSelection)
    {
      keptInterval = selectedInterval ();
    }
  else if (isRepeatSelection)
    {
      // A repeat row binds to its owning interval, which anchors the repeat
      // row lookup below.
      keptInterval = selectedPanelInterval ();
    }
  {
    QSignalBlocker blocker{ m_treeView->selectionModel () };
    m_workoutTreeModel->reload (m_workout.get ());
    m_workoutView->reload (m_workout.get ());
    if (keptInterval && *keptInterval != nullptr)
      {
        auto *keptItem{ m_workoutTreeModel->itemForInterval (*keptInterval) };
        if (isRepeatSelection && keptItem != nullptr && m_selectedRepeatIndex)
          {
            // The repeat rows are children of the interval row; find the one
            // carrying the selected repeat's index.
            for (int row{ 0 }; row < keptItem->rowCount (); ++row)
              {
                auto *child{ keptItem->child (row) };
                if (WorkoutModel::nodeType (child) == NodeType::RepeatType
                    && WorkoutModel::repeatIndexOf (child)
                           == m_selectedRepeatIndex)
                  {
                    keptItem = child;
                    break;
                  }
              }
          }
        if (keptItem != nullptr)
          {
            const auto index{ m_workoutTreeModel->indexFromItem (keptItem) };
            m_treeView->selectionModel ()->select (
                index, QItemSelectionModel::ClearAndSelect
                           | QItemSelectionModel::Rows);
          }
      }
  }
  updateNewActionState ();
  updateSaveActionState ();
  updateWorkoutStatistics ();
}
