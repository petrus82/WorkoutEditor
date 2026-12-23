export module workoutcommon;
import std;
import Qt;
import workoutlib;

export enum class NodeType : std::uint8_t
{
  WorkoutType,
  IntervalType,
  RepeatType,
};

// Whole-workout intensity basis. Power workouts express intensity in watts,
// %FTP or power zones; heart-rate workouts in bpm, %max HR or HR zones.
export enum class IntensityBasis : std::uint8_t
{
  Power,
  HeartRate,
};

export namespace Colors
{
// Number of power zones (PWZ::P1..P7). Colour lists must match this count.
constexpr qsizetype powerZoneCount{ 7 };

const QColor zone1{ Qt::gray };
const QColor zone2{ Qt::blue };
const QColor zone3{ Qt::darkBlue };
const QColor zone4{ Qt::green };
const QColor zone5{ Qt::yellow };
const QColor zone6{ Qt::red };
const QColor zone7{ Qt::darkMagenta };
const QList<QColor> zoneColors{
  zone1, zone2, zone3, zone4, zone5, zone6, zone7,
};
const QStringList zoneRanges = {
  QString ("0\%-%1\%").arg (Workouts::pwZone.Z1.second),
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
  QString (">%1\%").arg<quint8> (Workouts::pwZone.Z7.first),
};

const QBrush zone1Brush{ zone1 };
const QPen zone1Pen{ zone1 };
const QBrush zone2Brush{ zone2 };
const QPen zone2Pen{ zone2 };
const QBrush zone3Brush{ zone3 };
const QPen zone3Pen{ zone3 };
const QBrush zone4Brush{ zone4 };
const QPen zone4Pen{ zone4 };
const QBrush zone5Brush{ zone5 };
const QPen zone5Pen{ zone5 };
const QBrush zone6Brush{ zone6 };
const QPen zone6Pen{ zone6 };
const QBrush zone7Brush{ zone7 };
const QPen zone7Pen{ zone7 };
} // namespace Colors