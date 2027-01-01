module workoutmodel;

import std;
import Qt;
import signal;
import workoutlib;
import workoutcommon;
import color;

using namespace Workouts;

/**
 * @brief Builds the workout tree and wires data changes to a rebuild.
 *
 * @param workout The workout whose intervals are displayed; may be null, in
 *        which case the model starts empty.
 * @param zoneColors Non-owning color wrapper used to decorate interval rows
 *        by their power zone.
 * @param parent Optional Qt parent that takes ownership of the model; the
 *        default argument lives only on the declaration in the .cppm.
 * @pre @p zoneColors must outlive this model.
 * @post The model contains the workout tree built from @p workout, and a
 *       dataChanged emission is relayed to onDataChanged.
 */
WorkoutModel::WorkoutModel (const Workout *workout,
                            const ZoneColors &zoneColors, QObject *parent)
    : QStandardItemModel (parent), m_workout (workout),
      m_zoneColors (zoneColors)
{
  buildTree ();
  QObject::connect (this, &WorkoutModel::dataChanged, this,
                    &WorkoutModel::onDataChanged);
}

/**
 * @brief Resolves the interval behind a tree item via its stored path.
 *
 * @param item The tree item whose PathRole data is read; may be null.
 * @return The interval the item points to, or null when @p item is null,
 *         carries no valid path, or the path does not resolve.
 * @post Nothing is modified.
 */
const Interval *WorkoutModel::getInterval (const QStandardItem *item) const
{
  if (item == nullptr)
    {
      return nullptr;
    }

  const QVariant value = item->data (std::to_underlying (Roles::PathRole));
  if (!value.isValid ())
    {
      return nullptr;
    }

  const auto path = value.value<std::vector<std::size_t>> ();
  return resolveInterval (path);
}

/**
 * @brief Resolves the interval behind a model index via its tree item.
 *
 * @param index The index whose underlying item is inspected.
 * @return The interval the index's item points to, or null when the index
 *         maps to no item or the item carries no resolvable path.
 * @post Nothing is modified.
 */
const Interval *WorkoutModel::getInterval (const QModelIndex &index) const
{ return getInterval (itemFromIndex (index)); }

/**
 * @brief Reads the read-only path stored on a tree item.
 *
 * @param item The tree item whose PathRole data is read; may be null.
 * @return The path (top-level index followed by sub-interval indices);
 *         empty when @p item is null or carries no valid path.
 * @post Nothing is modified.
 */
std::vector<std::size_t> WorkoutModel::pathOf (const QStandardItem *item)
{
  if (item == nullptr)
    {
      return {};
    }
  const QVariant value{ item->data (std::to_underlying (Roles::PathRole)) };
  if (!value.isValid ())
    {
      return {};
    }
  return value.value<std::vector<std::size_t>> ();
}

/**
 * @brief Finds the tree item whose interval matches, via a depth-first walk.
 *
 * @param interval The interval to locate; may be null.
 * @return The matching tree item, or null when @p interval is null or no
 *         item maps to it.
 * @post Nothing is modified.
 */
QStandardItem *WorkoutModel::itemForInterval (const Interval *interval) const
{
  if (interval == nullptr)
    {
      return nullptr;
    }
  return findIntervalItem (invisibleRootItem (), interval);
}

/**
 * @brief Reads the node kind stored on a tree item.
 *
 * @param item The tree item whose NodeRole data is read; may be null.
 * @return The stored node kind, or WorkoutType when @p item is null or
 *         carries no node metadata.
 * @post Nothing is modified.
 */
NodeType WorkoutModel::nodeType (const QStandardItem *item)
{
  if (item == nullptr)
    {
      return NodeType::WorkoutType;
    }
  const QVariant value{ item->data (std::to_underlying (Roles::NodeRole)) };
  if (!value.isValid ())
    {
      return NodeType::WorkoutType;
    }
  return static_cast<NodeType> (value.toInt ());
}

/**
 * @brief Reads the repeat index stored on a repeat tree item.
 *
 * @param item The tree item whose RepeatIndexRole data is read; may be null.
 * @return The repeat's index within its owning interval's repeats, or nullopt
 *         when @p item is null or carries no repeat index (non-repeat rows).
 * @post Nothing is modified.
 */
std::optional<std::size_t>
WorkoutModel::repeatIndexOf (const QStandardItem *item)
{
  if (item == nullptr)
    {
      return std::nullopt;
    }
  const QVariant value{
    item->data (std::to_underlying (Roles::RepeatIndexRole)),
  };
  if (!value.isValid ())
    {
      return std::nullopt;
    }
  return value.value<std::size_t> ();
}

/**
 * @brief Returns the workout root row (the single top-level row).
 *
 * @return The root row item, or null when the model carries no workout.
 * @post Nothing is modified.
 */
QStandardItem *WorkoutModel::workoutItem () const
{
  auto *root{ invisibleRootItem () };
  return root->rowCount () > 0 ? root->child (0) : nullptr;
}

/**
 * @brief Builds the QModelIndex of a top-level interval row below the root.
 *
 * @param row The top-level row number below the workout root.
 * @return The index of that row, or an invalid index when the root is
 *         missing or the row is out of range.
 * @post Nothing is modified.
 */
QModelIndex WorkoutModel::intervalIndex (std::size_t row) const
{
  const auto *root{ workoutItem () };
  if (root == nullptr)
    {
      return {};
    }
  return index (static_cast<int> (row), 0, indexFromItem (root));
}

/**
 * @brief Replaces the current workout and rebuilds the tree.
 *
 * @param workout The workout to display from now on; may be null.
 * @post @p workout becomes the active workout and the model is rebuilt.
 */
void WorkoutModel::reload (const Workout *workout)
{
  m_workout = workout;
  onDataChanged ();
}

/**
 * @brief Rebuilds the whole tree from the current workout.
 *
 * @post The model is cleared and repopulated from m_workout. clear()
 *       re-emits dataChanged, but the rebuild guard stops the re-entrant
 *       rebuild, so the tree is rebuilt exactly once.
 */
void WorkoutModel::onDataChanged ()
{
  // clear() re-emits dataChanged; the guard stops the re-entrant rebuild.
  if (m_rebuilding)
    {
      return;
    }
  m_rebuilding = true;
  clear ();
  buildTree ();
  m_rebuilding = false;
}

/**
 * @brief Populates the model with the workout root and its interval rows.
 *
 * @pre m_workout is non-null; otherwise the model is left untouched.
 * @post The invisible root holds a single workout row with one child row per
 *       top-level interval, each decorated by its power-zone color.
 */
void WorkoutModel::buildTree ()
{
  if (m_workout == nullptr)
    {
      return;
    }
  // The workout itself is the single top-level row; every top-level
  // interval hangs below it. Paths index top-level intervals only; the
  // joined view from begin() additionally expands sub-intervals and
  // repeats and must not be used for the top-level rows.
  auto *rootItem
      = new QStandardItem (QString::fromStdString (m_workout->getName ()));
  rootItem->setEditable (false);
  rootItem->setData (std::to_underlying (NodeType::WorkoutType),
                     std::to_underlying (Roles::NodeRole));
  setRowHeight (*rootItem);
  invisibleRootItem ()->appendRow (rootItem);

  const auto intervals{ m_workout->getIntervals () };
  for (std::size_t row{ 0 }; row < intervals.size (); ++row)
    {
      appendInterval (rootItem, { row });
    }
}

/**
 * @brief Applies the uniform row height to a tree row.
 *
 * @param item The row item whose SizeHintRole is set.
 * @post @p item carries the fixed rowHeight pixel size hint.
 */
void WorkoutModel::setRowHeight (QStandardItem &item)
{
  QSize rowSize;
  rowSize.setHeight (rowHeight);
  item.setData (rowSize, Qt::SizeHintRole);
}

/**
 * @brief Appends an interval row, then its sub-interval and repeat rows.
 *
 * @param parentItem The tree item this interval row is appended to; must be
 *        non-null.
 * @param path The path of the interval to resolve and display; must be
 *        non-empty because path.back() forms the row label.
 * @pre @p parentItem is non-null and @p path is non-empty.
 * @post A decorated interval row is appended under @p parentItem, followed
 *       by its sub-interval and repeat rows. When the path does not resolve
 *       to an interval, nothing is appended.
 */
void WorkoutModel::appendInterval (QStandardItem *parentItem,
                                   std::vector<std::size_t> path)
{
  QStandardItem *item = new QStandardItem (
      QString (tr ("Interval %0").arg (path.back () + 1)));
  item->setEditable (false);
  item->setData (std::to_underlying (NodeType::IntervalType),
                 std::to_underlying (Roles::NodeRole));
  item->setData (QVariant::fromValue (path),
                 std::to_underlying (Roles::PathRole));

  // Get Interval color
  const Interval *interval = resolveInterval (path);
  if (interval == nullptr)
    {
      return;
    }

  // Interval colour: the saved color of the intensity's power zone, or the
  // zone-1 default when the intensity is not power-based (heart-rate unit
  // or unset FTP). A zone value outside the known range is a developer
  // error, because files with invalid zones are rejected at open time.
  QColor decoration{ Colors::defaultZoneColor (Workouts::PWZ::P1) };

  if (const auto retVal{ interval->getIntensity ().getPowerZone () }; retVal)
    {
      // No need for boundary checks
      // getPowerZone only returns a value when the zone is valid.
      const auto zone{ retVal.value () };
      decoration
          = m_zoneColors.getZoneColor (static_cast<Workouts::PWZ> (zone));
    }

  item->setData (decoration, Qt::DecorationRole);
  setRowHeight (*item);
  parentItem->appendRow (item);

  // Add subIntervals
  const auto subIntervals{ interval->getSubIntervals () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      auto subIntervalPath = path;
      subIntervalPath.push_back (index);
      appendInterval (item, std::move (subIntervalPath));
    }

  // Add repeats; each row carries the repeat's index so the UI can map a
  // selected repeat row back to its repeat and its editable panel.
  const auto &repeats{ interval->getRepeats () };
  for (std::size_t index{ 0 }; index < repeats.size (); ++index)
    {
      const auto &repeat{ repeats.at (index) };
      auto *repeatItem
          = new QStandardItem (QString (tr ("Repeat %0x").arg (repeat.times)));
      repeatItem->setEditable (false);
      repeatItem->setData (std::to_underlying (NodeType::RepeatType),
                           std::to_underlying (Roles::NodeRole));
      repeatItem->setData (QVariant::fromValue (path),
                           std::to_underlying (Roles::PathRole));
      repeatItem->setData (QVariant::fromValue (index),
                           std::to_underlying (Roles::RepeatIndexRole));
      repeatItem->setData (
          QIcon::fromTheme (QIcon::ThemeIcon::ObjectRotateRight),
          Qt::DecorationRole);
      setRowHeight (*repeatItem);
      item->appendRow (repeatItem);
    }
}

/**
 * @brief Depth-first search for the tree item whose interval matches.
 *
 * @param parent The item whose children are searched; must be non-null.
 * @param interval The interval to locate.
 * @return The matching item (searched recursively among @p parent's
 *         children), or null when no item under @p parent maps to
 *         @p interval.
 * @post Nothing is modified.
 */
QStandardItem *WorkoutModel::findIntervalItem (QStandardItem *parent,
                                               const Interval *interval) const
{
  for (int row = 0; row < parent->rowCount (); ++row)
    {
      QStandardItem *child{ parent->child (row) };
      if (getInterval (child) == interval)
        {
          return child;
        }
      if (QStandardItem *found{ findIntervalItem (child, interval) }; found)
        {
          return found;
        }
    }
  return nullptr;
}

/**
 * @brief Resolves a path to the interval it points at in the current workout.
 *
 * @param path The path of top-level and sub-interval indices to walk.
 * @return The interval at @p path, or null when no workout is set, the path
 *         is empty, or the path is out of range.
 * @post Nothing is modified.
 */
const Interval *
WorkoutModel::resolveInterval (const std::vector<std::size_t> &path) const
{
  if (m_workout == nullptr || path.empty ())
    {
      return nullptr;
    }
  // intervalAt owns the bounds-checked path walk; the const Workout*
  // yields a const Interval*.
  if (const auto resolved{ m_workout->intervalAt (path) }; resolved)
    {
      return resolved.value ();
    }
  return nullptr;
}