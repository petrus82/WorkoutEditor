module settings;

import std;
import Qt;

/**
 * @brief Wraps a caller-owned QSettings for persistent application settings.
 *
 * @param settings The settings storage to read and write window settings from.
 * @pre @p settings must outlive this wrapper and remain valid for its entire
 *      lifetime.
 * @post @c m_settings refers to @p settings and is never reseated.
 */
AppSettings::AppSettings (QSettings &settings) : m_settings{ settings } {}

/**
 * @brief Stores the window's geometry and state.
 *
 * @param window The window whose geometry and state are stored.
 * @pre The wrapped QSettings must still be valid and writable.
 * @post The geometry and state entries are stored and synced to disk, so a
 *       later instance reads them back.
 */
void AppSettings::saveWindow (const QMainWindow &window) const
{
  m_settings.setValue (settingsKey (windowGeometryKey),
                       window.saveGeometry ());
  m_settings.setValue (settingsKey (windowStateKey), window.saveState ());
  m_settings.sync ();
}

/**
 * @brief Restores the stored geometry and state.
 *
 * @param window The window whose geometry and state are restored. Windows
 *        without stored settings keep their current geometry (restoring
 *        empty data is a no-op).
 * @pre The wrapped QSettings must still be valid.
 * @post The window's geometry and state match the stored entries when
 *       present; nothing else is modified.
 */
void AppSettings::restoreWindow (QMainWindow &window) const
{
  window.restoreGeometry (
      m_settings.value (settingsKey (windowGeometryKey)).toByteArray ());
  window.restoreState (
      m_settings.value (settingsKey (windowStateKey)).toByteArray ());
}

/**
 * @brief Reports whether at least one window setting has been stored.
 *
 * @return @c true when either the geometry or the state entry exists;
 *         @c false when neither is stored.
 * @pre The wrapped QSettings must still be valid.
 * @post Nothing is modified.
 */
bool AppSettings::hasWindowSettings () const
{
  return m_settings.contains (settingsKey (windowGeometryKey))
         || m_settings.contains (settingsKey (windowStateKey));
}

/**
 * @brief Builds the QSettings key from a named storage-key constant.
 *
 * QSettings keys are Latin-1 literals; this wraps the named constants for
 * Qt's any-string-view parameters.
 *
 * @param key The storage key to wrap; must be ASCII-only so the Latin-1
 *            view is lossless.
 * @return A Latin-1 string view over @p key's characters; valid as long as
 *         @p key outlives it.
 */
QLatin1StringView AppSettings::settingsKey (std::string_view key)
{ return QLatin1StringView (key.data (), std::ssize (key)); }