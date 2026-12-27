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
  selectInterval (WorkoutModel::pathOf (item), WorkoutModel::nodeType (item));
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
 * @post The selection is recorded; the workout root shows the workout panel
 *       (name, notes and statistics) instead of the interval panel, an
 *       interval shows the interval panel populated from the model, and the
 *       button states are refreshed.
 */
void MainWindowUI::selectInterval (std::vector<std::size_t> path,
                                   NodeType nodeType)
{
  m_selectedPath = std::move (path);
  m_selectedNodeType = nodeType;

  if (nodeType == NodeType::WorkoutType)
    {
      // The workout root: show the workout panel (name, notes and
      // statistics) instead of the interval panel.
      populateWorkoutPanel ();
      m_rightPanelStack->setCurrentIndex (workoutPanelIndex);
    }
  else
    {
      const auto interval{ m_workout->intervalAt (m_selectedPath) };
      if (interval)
        {
          populateIntervalPanel (interval.value ());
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
