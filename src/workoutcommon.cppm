export module workoutcommon;
import Qt;
import workoutlib;

export enum class NodeType
{
  WorkoutType,
  IntervalType,
  RepeatType,
};

export namespace Colors
{
// Number of power zones (PWZ::P1..P7). Colour lists must match this count.
constexpr qsizetype powerZoneCount{ 7 };

QColor zone1{ Qt::gray };
QColor zone2{ Qt::blue };
QColor zone3{ Qt::darkBlue };
QColor zone4{ Qt::green };
QColor zone5{ Qt::yellow };
QColor zone6{ Qt::red };
QColor zone7{ Qt::darkMagenta };
const QList<QColor> zoneColors{
  zone1, zone2, zone3, zone4, zone5, zone6, zone7
};
const QStringList zoneRanges
    = { QString ("0\%-%1\%").arg (Workouts::pwZone.Z1.second),
        QString ("%1\%-%2\%")
            .arg<quint8> (Workouts::pwZone.Z2.first)
            .arg<quint8> (Workouts::pwZone.Z2.second),
        QString ("%1\%-%2\%")
            .arg<quint8> (Workouts::pwZone.Z3.first)
            .arg<quint8> (Workouts::pwZone.Z3.second),
        QString ("%1\%-%2\%")
            .arg<quint8> (Workouts::pwZone.Z4.first)
            .arg<quint8> (Workouts::pwZone.Z4.second),
        QString ("%1\%-%2\%")
            .arg<quint8> (Workouts::pwZone.Z5.first)
            .arg<quint8> (Workouts::pwZone.Z5.second),
        QString ("%1\%-%2\%")
            .arg<quint8> (Workouts::pwZone.Z6.first)
            .arg<quint8> (Workouts::pwZone.Z6.second),
        QString (">%1\%").arg<quint8> (Workouts::pwZone.Z7.first) };

QBrush zone1Brush{ zone1 };
QPen zone1Pen{ zone1 };
QBrush zone2Brush{ zone2 };
QPen zone2Pen{ zone2 };
QBrush zone3Brush{ zone3 };
QPen zone3Pen{ zone3 };
QBrush zone4Brush{ zone4 };
QPen zone4Pen{ zone4 };
QBrush zone5Brush{ zone5 };
QPen zone5Pen{ zone5 };
QBrush zone6Brush{ zone6 };
QPen zone6Pen{ zone6 };
QBrush zone7Brush{ zone7 };
QPen zone7Pen{ zone7 };
} // namespace Colors