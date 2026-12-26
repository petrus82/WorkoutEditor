export module workoutmodel;
import std;
import Qt;
import signal;
import workoutlib;
import workoutcommon;
import color;

using namespace Workouts;

export class WorkoutModel : public QStandardItemModel
{

public:
  explicit WorkoutModel (const Workout *workout, const ZoneColors &zoneColors,
                         QObject *parent = nullptr)
      : QStandardItemModel (parent), m_workout (workout),
        m_zoneColors (zoneColors)
  {
    buildTree ();
    QObject::connect (this, &WorkoutModel::dataChanged, this,
                      &WorkoutModel::onDataChanged);
  }

  const Interval *getInterval (const QStandardItem *item) const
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
  const Interval *getInterval (const QModelIndex &index) const
  { return getInterval (itemFromIndex (index)); }

  // Read-only locator: the path stored on a tree item (top-level index
  // followed by sub-interval indices). Empty when the item has no path.
  static std::vector<std::size_t> pathOf (const QStandardItem *item)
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

  // Read-only locator: the tree item whose interval matches, via a
  // depth-first walk. Null when no item maps to the interval.
  QStandardItem *itemForInterval (const Interval *interval) const
  {
    if (interval == nullptr)
      {
        return nullptr;
      }
    return findIntervalItem (invisibleRootItem (), interval);
  }

  // Read-only: the node kind stored on a tree item (interval or repeat).
  // Defaults to WorkoutType for items without node metadata.
  static NodeType nodeType (const QStandardItem *item)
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

  // The workout root row (the single top-level row), or null when the
  // model carries no workout.
  QStandardItem *workoutItem () const
  {
    auto *root{ invisibleRootItem () };
    return root->rowCount () > 0 ? root->child (0) : nullptr;
  }

  // QModelIndex of a top-level interval row below the workout root;
  // invalid when the root is missing or the row is out of range.
  QModelIndex intervalIndex (std::size_t row) const
  {
    const auto *root{ workoutItem () };
    if (root == nullptr)
      {
        return {};
      }
    return index (static_cast<int> (row), 0, indexFromItem (root));
  }

  void reload (const Workout *workout)
  {
    m_workout = workout;
    onDataChanged ();
  }

  void onDataChanged ()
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

private:
  void buildTree ()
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

  // Uniform row height for every tree row (intervals, repeats, the
  // workout root).
  static void setRowHeight (QStandardItem &item)
  {
    QSize rowSize;
    rowSize.setHeight (rowHeight);
    item.setData (rowSize, Qt::SizeHintRole);
  }

  void appendInterval (QStandardItem *parentItem,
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
        const auto zone{ static_cast<qsizetype> (retVal.value ()) };
        if (zone < 1 || zone > Colors::powerZoneCount)
          {
            std::terminate ();
          }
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

    // Add repeats
    const auto &repeats{ interval->getRepeats () };
    if (!repeats.empty ())
      {
        for (const auto &repeat : repeats)
          {
            auto *repeatItem = new QStandardItem (
                QString (tr ("Repeat %0x").arg (repeat.times)));
            repeatItem->setEditable (false);
            repeatItem->setData (std::to_underlying (NodeType::RepeatType),
                                 std::to_underlying (Roles::NodeRole));
            repeatItem->setData (QVariant::fromValue (path),
                                 std::to_underlying (Roles::PathRole));
            repeatItem->setData (
                QIcon::fromTheme (QIcon::ThemeIcon::ObjectRotateRight),
                Qt::DecorationRole);
            setRowHeight (*repeatItem);
            item->appendRow (repeatItem);
          }
      }
  }

  QStandardItem *findIntervalItem (QStandardItem *parent,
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

  const Interval *resolveInterval (const std::vector<std::size_t> &path) const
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

private:
  enum class Roles : std::uint16_t
  {
    NodeRole = Qt::UserRole + 1,
    PathRole = Qt::UserRole + 2,
  };

  // Tree row height in pixels (SizeHintRole).
  static constexpr int rowHeight{ 30 };

  // Non owning
  const Workout *m_workout;
  // Non-owning wrapper: the reference is non-null by construction and never
  // reseated; the owner (e.g. MainWindowUI's m_appSettings member) outlives
  // it. A pointer would add a nullability concern that cannot occur.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
  const ZoneColors &m_zoneColors;
  bool m_rebuilding{ false };
  // Planned hook for wiring model changes to the UI (see TODO.md).
  Signal<NodeType> typeChanged;
};