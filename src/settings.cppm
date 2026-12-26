export module settings;

import std;
import Qt;

/**
 * @brief Persistent application settings backed by QSettings.
 *
 * Thin wrapper around a caller-owned QSettings: it stores the last window
 * geometry/state. The zone colors live in the color module's ZoneColors,
 * which wraps the same QSettings. The QSettings is injected rather than
 * owned so production code can use the application's user-scope INI file
 * while tests point the wrapper at an isolated file or sandbox the
 * user-scope location themselves.
 *
 * All methods are const: the wrapper never owns or reseats the QSettings.
 */
export class AppSettings
{
public:
  // Organization/application names of the default user-scope settings file.
  static constexpr std::string_view organizationName{ "WorkoutEditor" };
  static constexpr std::string_view applicationName{ "WorkoutEditor" };

  // Storage keys. Public so tests can write raw (malformed) entries and
  // verify the fallback behaviour.
  static constexpr std::string_view windowGeometryKey{ "window/geometry" };
  static constexpr std::string_view windowStateKey{ "window/state" };

  explicit AppSettings (QSettings &settings) : m_settings{ settings } {}

  // --- Window settings ---

  // Stores the window's geometry and state.
  void saveWindow (const QMainWindow &window) const
  {
    m_settings.setValue (settingsKey (windowGeometryKey),
                         window.saveGeometry ());
    m_settings.setValue (settingsKey (windowStateKey), window.saveState ());
    m_settings.sync ();
  }

  // Restores the stored geometry and state. Windows without stored settings
  // keep their current geometry (restoring empty data is a no-op).
  void restoreWindow (QMainWindow &window) const
  {
    window.restoreGeometry (
        m_settings.value (settingsKey (windowGeometryKey)).toByteArray ());
    window.restoreState (
        m_settings.value (settingsKey (windowStateKey)).toByteArray ());
  }

  // True when at least one window setting has been stored.
  [[nodiscard]] bool hasWindowSettings () const
  {
    return m_settings.contains (settingsKey (windowGeometryKey))
           || m_settings.contains (settingsKey (windowStateKey));
  }

private:
  // QSettings keys are Latin-1 literals; wrap the named constants for Qt's
  // any-string-view parameters.
  static QLatin1StringView settingsKey (std::string_view key)
  { return QLatin1StringView (key.data (), std::ssize (key)); }

  // Non-owning wrapper: the reference is non-null by construction and never
  // reseated; the owner (e.g. MainWindowUI's m_appSettings member) outlives
  // it. A pointer would add a nullability concern that cannot occur.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
  QSettings &m_settings;
};