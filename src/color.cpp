module color;

import std;
import Qt;
import workoutlib;

namespace Colors
{
/**
 * @brief Returns the default palette color of a power zone.
 *
 * @param powerZone The power zone whose default color is requested.
 * @return The zone's standard palette color; always a valid QColor.
 * @pre @p powerZone is a Workouts::PWZ enumerator (P1..P7).
 * @post The returned color is valid and independent of any saved settings.
 */
QColor defaultZoneColor (Workouts::PWZ powerZone)
{
  switch (powerZone)
    {
    case Workouts::PWZ::P1: return defaultZone1;
    case Workouts::PWZ::P2: return defaultZone2;
    case Workouts::PWZ::P3: return defaultZone3;
    case Workouts::PWZ::P4: return defaultZone4;
    case Workouts::PWZ::P5: return defaultZone5;
    case Workouts::PWZ::P6: return defaultZone6;
    case Workouts::PWZ::P7: return defaultZone7;
    }
  // PWZ is an unscoped uint8 enum; values outside P1..P7 cannot occur in
  // practice (files with invalid zones are rejected at open time)
  std::unreachable ();
}
} // namespace Colors

/**
 * @brief Wraps a caller-owned QSettings for power-zone color storage.
 *
 * @param settings The settings storage to read and write zone colors from.
 * @pre @p settings must outlive this wrapper and remain valid for its entire
 *      lifetime.
 * @post @c m_settings refers to @p settings and is never reseated.
 */
ZoneColors::ZoneColors (QSettings &settings) : m_settings{ settings } {}

/**
 * @brief Builds the QSettings storage key of a power zone's color.
 *
 * @param powerZone The zone whose storage key is built.
 * @return The key "@c colors/zone/<zone number>" as a QString.
 * @pre @p powerZone is a Workouts::PWZ enumerator (P1..P7).
 * @post The returned key is non-empty and uniquely identifies @p powerZone.
 */
QString ZoneColors::zoneColorKey (Workouts::PWZ powerZone)
{
  return QString::fromUtf8 (zoneColorKeyPrefix.data (),
                            zoneColorKeyPrefix.size ())
         + QString::number (std::to_underlying (powerZone));
}

/**
 * @brief Returns the color stored for a power zone, with palette fallback.
 *
 * @param powerZone The zone whose color is resolved.
 * @return The saved color when a valid one is stored; otherwise the zone's
 *         default palette color. Always a valid QColor.
 * @pre The wrapped QSettings must still be valid.
 * @post The returned color is valid; nothing is modified.
 */
QColor ZoneColors::getZoneColor (Workouts::PWZ powerZone) const
{
  const auto stored{ m_settings.value (zoneColorKey (powerZone)) };
  if (!stored.isValid ())
    {
      return Colors::defaultZoneColor (powerZone);
    }
  const auto color{ QColor::fromString (stored.toString ()) };
  return color.isValid () ? color : Colors::defaultZoneColor (powerZone);
}

/**
 * @brief Stores a power zone's color and syncs it to disk.
 *
 * @param powerZone The zone whose color is stored.
 * @param color The color to store; written in its name form (#RRGGBB).
 * @pre The wrapped QSettings must still be valid and writable.
 * @post The zone's stored color equals @p color and the change is synced,
 *       so a later instance reads it back.
 */
void ZoneColors::setZoneColor (Workouts::PWZ powerZone,
                               const QColor &color) const
{
  m_settings.setValue (zoneColorKey (powerZone), color.name ());
  m_settings.sync ();
}