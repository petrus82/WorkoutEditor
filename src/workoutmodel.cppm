module;
#include <QAbstractItemModel>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QVariant>
#include <QtTypes>
#include <QString>
#include <QColor>
#include <QSize>
#include <QIcon>
#include <QList>

export module workoutmodel;
import std;
import workoutlib;
import workoutcommon;

using namespace Workouts;

export class WorkoutModel : public QStandardItemModel
{ 
    Q_OBJECT

public:
    explicit WorkoutModel(const Workout *workout, QList<QColor>zoneColors, QObject *parent = nullptr)
    : m_workout(workout), m_zoneColors(zoneColors)
    {
        buildTree();
        QObject::connect(this, &WorkoutModel::dataChanged, this, &WorkoutModel::onDataChanged);
    }

    const Interval *getInterval(const QStandardItem *item) const
    {
        if (!item) {return nullptr;}

        const QVariant value = item->data(std::to_underlying(Roles::PathRole));
        if (!value.isValid()) {return nullptr;}

        const auto path = value.value<std::vector<std::size_t>>();
        return resolveInterval(path);
    }
    const Interval *getInterval(const QModelIndex &index) const
    {
        return getInterval(itemFromIndex(index));
    }
    
    void reload(const Workout *workout)
    {
        m_workout = workout;
        onDataChanged();
    }

signals:
    void typeChanged(NodeType type);

public slots:
    void onDataChanged()
    {
        clear();
        buildTree();
    }

private:
    void buildTree()
    {
        QStandardItem *parentItem = invisibleRootItem();
        std::size_t row {0};
        for (
            auto intervalIt{m_workout->begin()}; 
            intervalIt != m_workout->end(); 
            ++intervalIt, ++row
        )
        {
            appendInterval(parentItem, {row});
        }
    }

    void appendInterval (QStandardItem *parentItem, std::vector<std::size_t> path) 
    {
        QStandardItem *item = new QStandardItem(QString(tr("Interval %0")
            .arg(path.back()+1)));
        item->setEditable(false);
        item->setData
        (
            std::to_underlying(NodeType::IntervalType),
            std::to_underlying(Roles::NodeRole)
        );
        item->setData
        (
            QVariant::fromValue(path),
            std::to_underlying(Roles::PathRole)
        );

        auto setRowHeight = [](QStandardItem *item) {
            QSize rowHeight;
            rowHeight.setHeight(30);
            item->setData(rowHeight, Qt::SizeHintRole);
        };

        // Get Interval color
        const Interval *interval = resolveInterval(path);
        if (!interval) {return; }

        qint8 powerZone {1};

        if (auto retVal{interval->getIntensity().getPowerZone()}; retVal)
        {
            powerZone = retVal.value();
        }

        if (powerZone < 1 || powerZone > m_zoneColors.size())
        {
            item->setData(QColor(Qt::lightGray), Qt::DecorationRole);
        } else 
        {
            item->setData(m_zoneColors.at(powerZone - 1), Qt::DecorationRole);
        }
        setRowHeight(item);
        parentItem->appendRow(item);
        
        // Add subIntervals
        const auto subIntervals {interval->getSubIntervals()};
        for (std::size_t index{0}; index < subIntervals.size(); ++index)
        {
            auto subIntervalPath = path;
            subIntervalPath.push_back(index);
            appendInterval(item, std::move(subIntervalPath));
        }

        // Add repeats
        const auto &repeats {interval->getRepeats()};
        if (repeats.size() > 0)
        {
            for (const auto& repeat : repeats)
            {
                auto *repeatItem = new QStandardItem(QString(tr("Repeat %0x").arg(repeat.times)));
                repeatItem->setEditable(false);
                repeatItem->setData
                (
                    std::to_underlying(NodeType::RepeatType),
                    std::to_underlying(Roles::NodeRole)
                );
                repeatItem->setData
                (
                    QVariant::fromValue(path),
                    std::to_underlying(Roles::PathRole)
                );
                repeatItem->setData
                (
                    QIcon::fromTheme(QIcon::ThemeIcon::ObjectRotateRight),
                    Qt::DecorationRole
                );
                setRowHeight(repeatItem);
                item->appendRow(repeatItem);
            }
        }
    }

    const Interval *resolveInterval(const std::vector<std::size_t> &path) const
    {
        if (!m_workout || path.empty()) {return nullptr;}
        if (path[0] >= m_workout->getIntervals().size()) {return nullptr;}

        auto intervalIt {m_workout->begin()};
        std::advance(intervalIt, static_cast<std::ptrdiff_t>(path[0]));
        if (intervalIt != m_workout->end()) {
            const Interval *interval = std::addressof(*intervalIt);

            for (std::size_t depth = 1; depth < path.size(); ++depth)
            {
                const auto &subIntervals = interval->getSubIntervals();
                if (path.at(depth) >= subIntervals.size()) {return nullptr;}
                interval = &subIntervals.at(path.at(depth));
            }
            return interval;
        }
        return nullptr;
    }

private:
    enum class Roles 
    {
        NodeRole = Qt::UserRole + 1,
        PathRole = Qt::UserRole + 2,
    };

    // Non owning
    const Workout *m_workout;
    QList<QColor> m_zoneColors;
};
Q_DECLARE_METATYPE(std::vector<std::size_t>)

#include "workoutmodel.moc"