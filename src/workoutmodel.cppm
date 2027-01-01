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
  // Defined in the module implementation unit.
  explicit WorkoutModel (const Workout *workout, const ZoneColors &zoneColors,
                         QObject *parent = nullptr);

  // Defined in the module implementation unit.
  const Interval *getInterval (const QStandardItem *item) const;
  const Interval *getInterval (const QModelIndex &index) const;

  // Read-only locator: the path stored on a tree item (top-level index
  // followed by sub-interval indices). Empty when the item has no path.
  static std::vector<std::size_t> pathOf (const QStandardItem *item);

  // Read-only locator: the tree item whose interval matches, via a
  // depth-first walk. Null when no item maps to the interval.
  QStandardItem *itemForInterval (const Interval *interval) const;

  // Read-only: the node kind stored on a tree item (interval or repeat).
  // Defaults to WorkoutType for items without node metadata.
  static NodeType nodeType (const QStandardItem *item);

  // Read-only locator: the repeat index stored on a repeat tree item.
  // nullopt for items that are not repeat rows or carry no index.
  static std::optional<std::size_t> repeatIndexOf (const QStandardItem *item);

  // The workout root row (the single top-level row), or null when the
  // model carries no workout.
  QStandardItem *workoutItem () const;

  // QModelIndex of a top-level interval row below the workout root;
  // invalid when the root is missing or the row is out of range.
  QModelIndex intervalIndex (std::size_t row) const;

  // Defined in the module implementation unit.
  void reload (const Workout *workout);
  void onDataChanged ();

private:
  // Defined in the module implementation unit.
  void buildTree ();

  // Uniform row height for every tree row (intervals, repeats, the
  // workout root).
  static void setRowHeight (QStandardItem &item);

  // Defined in the module implementation unit.
  void appendInterval (QStandardItem *parentItem,
                       std::vector<std::size_t> path);

  // Defined in the module implementation unit.
  QStandardItem *findIntervalItem (QStandardItem *parent,
                                   const Interval *interval) const;

  // Defined in the module implementation unit.
  const Interval *resolveInterval (const std::vector<std::size_t> &path) const;

private:
  enum class Roles : std::uint16_t
  {
    NodeRole = Qt::UserRole + 1,
    PathRole = Qt::UserRole + 2,
    RepeatIndexRole = Qt::UserRole + 3,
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