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
 * @brief Drives the selection state from the tree selection.
 *
 * @post An empty selection clears the interval selection; otherwise the
 *       selected tree row's interval (or the workout root) becomes the
 *       selection and the right panel and button states follow.
 */
void MainWindowUI::onTreeSelectionChanged ()
{
  const auto indexes{ m_treeView->selectionModel ()->selectedIndexes () };
  if (indexes.isEmpty ())
    {
      clearIntervalSelection ();
      return;
    }
  auto *item{ m_workoutTreeModel->itemFromIndex (indexes.first ()) };
  selectInterval (WorkoutModel::pathOf (item), WorkoutModel::nodeType (item),
                  WorkoutModel::repeatIndexOf (item));
}

/**
 * @brief Drives the selection state from a plot click.
 *
 * @param interval The interval under the cursor; nullptr when the click
 *        misses, which clears the selection.
 * @post A resolvable interval is selected in the tree and becomes the
 *       selection; a null interval or an unresolvable row clears the
 *       selection instead.
 */
void MainWindowUI::onViewIntervalSelected (const Workouts::Interval *interval)
{
  if (interval == nullptr)
    {
      clearIntervalSelection ();
      return;
    }
  auto *item{ m_workoutTreeModel->itemForInterval (interval) };
  if (item == nullptr)
    {
      clearIntervalSelection ();
      return;
    }
  selectItemInTree (item);
  selectInterval (WorkoutModel::pathOf (item), WorkoutModel::nodeType (item));
}

/**
 * @brief Makes the given path and node kind the current selection.
 *
 * @param path The interval path (top-level index followed by sub-interval
 *        indices); taken by move.
 * @param nodeType The kind of the selected node.
 * @param repeatIndex The repeat row's repeat index; stored for a repeat row,
 *        nullopt otherwise.
 * @post The selection is recorded; the workout root shows the workout panel
 *       (name, notes and statistics) instead of the interval panel. An
 *       interval row binds the interval panel to the top-level interval — a
 *       selected sub-interval shows its parent's values — and a repeat row to
 *       its owning interval; the selected sub-interval's frame is highlighted
 *       when the row is a nested interval row, and the selected repeat's frame
 *       when the row is a repeat row carrying a resolvable repeat index. The
 *       button states are refreshed.
 */
void MainWindowUI::selectInterval (std::vector<std::size_t> path,
                                   NodeType nodeType,
                                   std::optional<std::size_t> repeatIndex)
{
  m_selectedPath = std::move (path);
  m_selectedNodeType = nodeType;
  // optional<size_t> is trivially copyable; a plain assignment is the move.
  m_selectedRepeatIndex = repeatIndex;

  if (nodeType == NodeType::WorkoutType)
    {
      // The workout root: show the workout panel (name, notes and
      // statistics) instead of the interval panel.
      populateWorkoutPanel ();
      m_rightPanelStack->setCurrentIndex (workoutPanelIndex);
    }
  else
    {
      const auto panelInterval{ selectedPanelInterval () };
      if (panelInterval)
        {
          // A nested interval row highlights its sub-interval's frame and a
          // repeat row the selected repeat's frame; the top-level interval
          // row highlights none.
          std::optional<std::size_t> highlightSubIndex;
          std::optional<std::size_t> highlightRepeatIndex;
          if (nodeType == NodeType::IntervalType
              && m_selectedPath.size () >= 2)
            {
              highlightSubIndex = m_selectedPath.at (1);
            }
          else if (nodeType == NodeType::RepeatType)
            {
              highlightRepeatIndex = m_selectedRepeatIndex;
            }
          populateIntervalPanel (panelInterval.value (), highlightSubIndex,
                                 highlightRepeatIndex);
        }
      m_rightPanelStack->setCurrentIndex (intervalPanelIndex);
    }
  updateButtonStates ();
}

/**
 * @brief Clears the selection and returns to the initial view.
 *
 * @post The path is cleared, the node kind resets to the workout root, the
 *       panel stack shows the initial view, and the button states are
 *       refreshed.
 */
void MainWindowUI::clearIntervalSelection ()
{
  m_selectedPath.clear ();
  m_selectedNodeType = NodeType::WorkoutType;
  m_selectedRepeatIndex.reset ();
  m_rightPanelStack->setCurrentIndex (initialViewIndex);
  updateButtonStates ();
}

/**
 * @brief Selects a tree row for its model item.
 *
 * @param item The item to select; nullptr is ignored.
 * @post When @p item is valid, its row becomes the tree's sole selection
 *       (clear-and-select, whole rows).
 */
void MainWindowUI::selectItemInTree (QStandardItem *item)
{
  if (item == nullptr)
    {
      return;
    }
  const auto index{ m_workoutTreeModel->indexFromItem (item) };
  m_treeView->selectionModel ()->select (
      index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
}

/**
 * @brief Selects a top-level tree row by index.
 *
 * @param row The 0-based top-level interval row.
 * @post When the row's index is valid, it becomes the tree's sole selection;
 *       an invalid index is ignored.
 */
void MainWindowUI::selectTopLevelRow (std::size_t row)
{
  const auto index{ m_workoutTreeModel->intervalIndex (row) };
  if (index.isValid ())
    {
      m_treeView->selectionModel ()->select (
          index,
          QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
}

/**
 * @brief Resolves the currently selected interval.
 *
 * @return The selected interval, or nullopt when the selection is not an
 *         interval or the path no longer resolves in the workout.
 */
std::optional<Workouts::Interval *> MainWindowUI::selectedInterval ()
{
  if (m_selectedPath.empty () || m_selectedNodeType != NodeType::IntervalType)
    {
      return std::nullopt;
    }
  const auto interval{ m_workout->intervalAt (m_selectedPath) };
  if (!interval)
    {
      return std::nullopt;
    }
  return interval.value ();
}

/**
 * @brief Resolves the interval the interval panel is bound to.
 *
 * @return The bound interval, or nullopt without a resolvable selection.
 * @post Nothing is modified. A repeat row carries its owning interval's path
 *       and binds to that interval; an interval row binds to the top-level
 *       interval, so a selected sub-interval shows its parent's values.
 */
std::optional<Workouts::Interval *> MainWindowUI::selectedPanelInterval ()
{
  const auto panelPath{ selectedPanelPath () };
  if (panelPath.empty ())
    {
      return std::nullopt;
    }
  const auto interval{ m_workout->intervalAt (panelPath) };
  if (!interval)
    {
      return std::nullopt;
    }
  return interval.value ();
}

/**
 * @brief Reads the path of the interval the interval panel is bound to.
 *
 * @return The bound interval's path; empty without a resolvable selection.
 * @post Nothing is modified. A repeat row carries its owning interval's path;
 *       an interval row reduces to its top-level interval's path, so the
 *       sub-interval panels belong to the top-level interval.
 */
std::vector<std::size_t> MainWindowUI::selectedPanelPath ()
{
  if (m_selectedPath.empty ())
    {
      return {};
    }
  if (m_selectedNodeType == NodeType::RepeatType)
    {
      return m_selectedPath;
    }
  if (m_selectedNodeType != NodeType::IntervalType)
    {
      return {};
    }
  return { m_selectedPath.front () };
}

/**
 * @brief Re-establishes the selection after a sub-interval add or remove.
 *
 * @param previousPath The selection's path before the change; taken by move.
 * @post The previous row is re-selected when its path still resolves (its
 *       panel rebuilds with the highlight); otherwise the top-level
 *       interval's row is selected, because the previous row may have been
 *       the removed sub-interval. An empty path selects nothing.
 */
void MainWindowUI::restoreSelectionAfterSubChange (
    std::vector<std::size_t> previousPath)
{
  if (previousPath.empty ())
    {
      return;
    }
  const auto interval{ m_workout->intervalAt (previousPath) };
  if (interval && *interval != nullptr)
    {
      if (auto *item{ m_workoutTreeModel->itemForInterval (*interval) };
          item != nullptr)
        {
          selectItemInTree (item);
          return;
        }
    }
  // The previous row no longer resolves (its sub-interval was removed):
  // fall back to the top-level interval's row.
  selectTopLevelRow (previousPath.front ());
}
