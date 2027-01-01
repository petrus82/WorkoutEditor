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
 * @brief Populates the repeat boundary combos and resets the times.
 *
 * @param interval The interval whose sub-intervals become boundary anchors.
 * @post The parent interval is always a valid anchor (index -1) and offered
 *       first, followed by one entry per sub-interval; the item data carries
 *       the anchor index that Repeat::begin/end expect, the times spinbox is
 *       reset to defaultRepeatTimes, and the repeat list is populated.
 */
void MainWindowUI::populateRepeatControls (Workouts::Interval *interval)
{
  m_repeatBegin->clear ();
  m_repeatEnd->clear ();
  const auto parentText{ tr ("Parent interval") };
  m_repeatBegin->addItem (parentText, parentRepeatIndex);
  m_repeatEnd->addItem (parentText, parentRepeatIndex);
  const auto &subIntervals{ interval->getSubIntervals () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      const auto text{ tr ("Sub-interval %1").arg (index + 1) };
      m_repeatBegin->addItem (text, static_cast<int> (index));
      m_repeatEnd->addItem (text, static_cast<int> (index));
    }
  m_repeatTimes->setValue (defaultRepeatTimes);
  populateRepeatList (interval);
}

/**
 * @brief Lists the selected interval's repeats.
 *
 * @param interval The interval whose repeats are listed; nullptr clears the
 *        list.
 * @post The list holds one non-editable entry per repeat, in the workout's
 *       repeat order, so the selected row is the repeat's index.
 */
void MainWindowUI::populateRepeatList (const Workouts::Interval *interval)
{
  m_repeatListModel->clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &repeats{ interval->getRepeats () };
  for (const auto &repeat : repeats)
    {
      auto *item{ new QStandardItem (tr ("Repeat %0x").arg (repeat.times)) };
      item->setEditable (false);
      m_repeatListModel->appendRow (item);
    }
}

/**
 * @brief Tests whether the repeat list has a selection.
 *
 * @return true when the repeat list exists and has a selection; false when
 *         either is missing.
 */
bool MainWindowUI::hasRepeatSelection () const
{
  if (m_repeatList == nullptr)
    {
      return false;
    }
  const auto *selection{ m_repeatList->selectionModel () };
  return selection != nullptr && selection->hasSelection ();
}

/**
 * @brief Mirrors the selected repeat row into the panel controls.
 *
 * @post When the panel's interval resolves and a repeat row is selected, the
 *       boundary combos and times spinbox mirror that repeat's anchors and
 *       count; the list rows follow the workout's repeat order, so the
 *       selected row is the repeat's index. The button states are refreshed
 *       in every case.
 */
void MainWindowUI::onRepeatListSelectionChanged ()
{
  const auto selected{ selectedPanelInterval () };
  if (selected && hasRepeatSelection ())
    {
      const auto *selection{ m_repeatList->selectionModel () };
      const auto indexes{ selection->selectedIndexes () };
      const auto row{ indexes.first ().row () };
      const auto rowIndex{ static_cast<std::size_t> (row) };
      const auto &repeats{ (*selected)->getRepeats () };
      if (rowIndex < repeats.size ())
        {
          applyRepeatToControls (repeats.at (rowIndex));
        }
    }
  updateButtonStates ();
}

/**
 * @brief Selects the combo item carrying a repeat boundary anchor.
 *
 * @param box The boundary combo to update.
 * @param anchor The anchor index stored in the repeat's boundary.
 * @post The combo selects the item carrying @p anchor; an anchor missing
 *       from the combos (a sub-interval removed after the repeat was
 *       stored) falls back to the parent, which is always offered first.
 */
void MainWindowUI::selectRepeatAnchor (QComboBox &box, std::ptrdiff_t anchor)
{
  const int row{ box.findData (static_cast<int> (anchor)) };
  box.setCurrentIndex (row >= 0 ? row : firstBoundaryComboRow);
}

/**
 * @brief Writes a stored repeat's boundaries and times into the panel widgets.
 *
 * @param repeat The repeat to mirror.
 * @post The boundary combos select the items carrying the repeat's anchors
 *       and the times spinbox shows the repeat count.
 */
void MainWindowUI::applyRepeatToControls (const Workouts::Repeat &repeat)
{
  selectRepeatAnchor (*m_repeatBegin, repeat.begin);
  selectRepeatAnchor (*m_repeatEnd, repeat.end);
  m_repeatTimes->setValue (static_cast<int> (repeat.times));
}

/**
 * @brief Adds the panel-configured repeat to the panel's interval.
 *
 * @post Without a resolvable panel interval nothing happens. The boundary
 *       anchors come from the combos' item data: -1 is the parent interval,
 *       0.. are sub-interval indices. A begin above end would make the library
 *       throw, so such a selection is ignored (the combos only offer anchors
 *       within the interval's sub-interval range). Otherwise the repeat is
 *       added to the panel's interval, the dirty state is marked, the model
 *       and view are refreshed, and the interval is re-selected so the panel
 *       reflects the new repeat.
 */
void MainWindowUI::addRepeatAction ()
{
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto begin{ m_repeatBegin->currentData ().toInt () };
  const auto end{ m_repeatEnd->currentData ().toInt () };
  const auto times{ static_cast<unsigned int> (m_repeatTimes->value ()) };
  // A begin above end would make the library throw; ignore such a
  // selection instead. The combos only offer anchors within the
  // interval's sub-interval range, so no further validation is needed.
  if (begin > end)
    {
      return;
    }
  interval->addRepeat (Workouts::Repeat{
      .begin = begin,
      .end = end,
      .times = times,
  });
  markDirty ();
  refreshModelAndView ();
  // Re-select the interval so the panel reflects the new repeat.
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Removes the repeat selected in the panel's repeat list.
 *
 * @post Without a resolvable panel interval or a repeat list selection
 *       nothing happens. The list rows follow the workout's repeat order, so
 *       the row is the repeat's index; removeRepeat throws on an invalid index
 *       and the bounds check rules that out. On removal the dirty state is
 *       marked, the model and view are refreshed, and the interval is
 *       re-selected so the panel reflects the removal.
 */
void MainWindowUI::removeRepeatAction ()
{
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  auto *const selection{ m_repeatList->selectionModel () };
  if (selection == nullptr || !selection->hasSelection ())
    {
      return;
    }
  const auto indexes{ selection->selectedIndexes () };
  if (indexes.isEmpty ())
    {
      return;
    }
  // The list rows follow the workout's repeat order, so the row is the
  // repeat's index. removeRepeat throws on an invalid index; the bounds
  // check rules that out.
  const auto rowIndex{ indexes.first ().row () };
  const auto repeatIndex{ static_cast<std::size_t> (rowIndex) };
  if (repeatIndex >= interval->getRepeats ().size ())
    {
      return;
    }
  interval->removeRepeat (static_cast<std::ptrdiff_t> (repeatIndex));
  markDirty ();
  refreshModelAndView ();
  // Re-select the interval so the panel reflects the removal.
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}
