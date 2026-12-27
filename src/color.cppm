export module color;

import std;
import Qt;
import workoutlib;

export namespace Colors
{
// Number of power zones (PWZ::P1..P7).
constexpr qsizetype powerZoneCount{ 7 };

// The default colour of a power zone: the standard palette, independent of
// any user-saved colours.
const QColor defaultZone1{ Qt::gray };
const QColor defaultZone2{ Qt::blue };
const QColor defaultZone3{ Qt::darkBlue };
const QColor defaultZone4{ Qt::green };
const QColor defaultZone5{ Qt::yellow };
const QColor defaultZone6{ Qt::red };
const QColor defaultZone7{ Qt::darkMagenta };

// Defined in the module implementation unit.
[[nodiscard]] QColor defaultZoneColor (Workouts::PWZ powerZone);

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
} // namespace Colors

/**
 * @brief Power-zone colors backed by QSettings.
 *
 * Resolves the color of a power zone: the color saved for that zone, or the
 * default palette color when nothing valid is stored. Each zone has its own
 * storage key, so a malformed entry only falls back for its own zone. The
 * QSettings is injected rather than owned so production code can share the
 * application's user-scope file while tests point the wrapper at an isolated
 * file.
 */
export class ZoneColors
{
public:
  // Key prefix of the per-zone color entries; the zone number is appended.
  static constexpr std::string_view zoneColorKeyPrefix{ "colors/zone/" };

  // Defined in the module implementation unit.
  explicit ZoneColors (QSettings &settings);

  // The storage key of a zone's color. Public so tests can write raw
  // (malformed) entries and verify the fallback behaviour.
  [[nodiscard]] static QString zoneColorKey (Workouts::PWZ powerZone);

  // The saved color for the zone; the default palette color when nothing
  // valid is stored.
  [[nodiscard]] QColor getZoneColor (Workouts::PWZ powerZone) const;

  // Stores the zone's color, synced to disk so a later instance reads it back.
  void setZoneColor (Workouts::PWZ powerZone, const QColor &color) const;

private:
  // Non-owning wrapper: the reference is non-null by construction and never
  // reseated; the owner (e.g. MainWindowUI's m_appSettings member) outlives
  // it. A pointer would add a nullability concern that cannot occur.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
  QSettings &m_settings;
};