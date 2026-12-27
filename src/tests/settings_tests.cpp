module settings_tests;

import std;
import Qt;
import testregistry;
import settings;
import color;
import workoutlib;
import workoutmodel;
import ui_test_fixtures;
import mainwindow;

namespace
{
using namespace testing;

// Window geometry round-trip: the size the first window saves and the second
// window restores.
constexpr int savedWindowWidth{ 800 };
constexpr int savedWindowHeight{ 600 };

// Zone indices addressed by the tests (power zones are 0-based here).
constexpr qsizetype firstZoneIndex{ 0 };
constexpr qsizetype lastZoneIndex{ Colors::powerZoneCount - 1 };

// The first and last power zone (PWZ values are 1-based; rows are 0-based).
constexpr Workouts::PWZ firstZone{ Workouts::PWZ::P1 };
constexpr Workouts::PWZ lastZone{
  static_cast<Workouts::PWZ> (Colors::powerZoneCount),
};

// The color-dialog responder polls for the modal dialog at this interval.
constexpr int dialogResponderIntervalMs{ 200 };

// The color saved by the round-trip and applied-color tests: distinct from
// every default palette color, so a fallback is never mistaken for a save.
const QColor savedTestColor{ QColorConstants::DarkRed };

// The row of the PowerZone interval in makePowerWorkout (the third
// top-level interval).
constexpr int powerZoneIntervalRow{ 2 };

// The INI file name every test settings sandbox uses.
const QLatin1StringView settingsFileName{ "/settings.ini" };

QString iniFilePath (const QTemporaryDir &tempDir)
{
  QString filePath{ tempDir.path () };
  filePath += settingsFileName;
  return filePath;
}

} // namespace

/**
 * @brief Registers the settings test suite with the shared test registry.
 *
 * Covers the QSettings-backed persistence of AppSettings window geometry and
 * ZoneColors (round-trip, defaults, malformed entries) plus the main window's
 * zone-color wiring: the color buttons, applying and persisting a zone color,
 * the tree repaint, the color-dialog interaction, and restoration on startup.
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
void registerSettingsTests ()
{
  auto &registry = testing::Registry::instance ();

  // --- ZoneColors: saved colors ---

  registry.add (
      "settings.zoneColorRoundTrip",
      [] (FailureCollector &checks)
        {
          QTemporaryDir tempDir;
          const auto filePath{ iniFilePath (tempDir) };

          {
            QSettings settings{ filePath, QSettings::IniFormat };
            ZoneColors zoneColors{ settings };
            checks.checkEq (zoneColors.getZoneColor (Workouts::PWZ::P3),
                            Colors::defaultZone3,
                            "an unset zone falls back to its default color");
            zoneColors.setZoneColor (Workouts::PWZ::P3, savedTestColor);
          }

          {
            QSettings settings{ filePath, QSettings::IniFormat };
            ZoneColors zoneColors{ settings };
            checks.checkEq (zoneColors.getZoneColor (Workouts::PWZ::P3),
                            savedTestColor,
                            "the saved color survives the round-trip");
            checks.checkEq (zoneColors.getZoneColor (Workouts::PWZ::P2),
                            Colors::defaultZone2,
                            "other zones keep their defaults");
          }
        });

  registry.add (
      "settings.getZoneColorDefaults",
      [] (FailureCollector &checks)
        {
          QTemporaryDir tempDir;
          const auto filePath{ iniFilePath (tempDir) };
          QSettings settings{ filePath, QSettings::IniFormat };
          ZoneColors zoneColors{ settings };

          for (qsizetype zoneNumber{ 1 }; zoneNumber <= Colors::powerZoneCount;
               ++zoneNumber)
            {
              const auto zone{ static_cast<Workouts::PWZ> (zoneNumber) };
              checks.checkEq (
                  zoneColors.getZoneColor (zone),
                  Colors::defaultZoneColor (zone),
                  std::format ("zone {} falls back to its default color",
                               zoneNumber));
            }
        });

  registry.add (
      "settings.zoneColorMalformedEntry",
      [] (FailureCollector &checks)
        {
          QTemporaryDir tempDir;
          const auto filePath{ iniFilePath (tempDir) };
          {
            // Write a malformed entry directly: an unparsable name must
            // fall back to the default for that zone only.
            QSettings settings{ filePath, QSettings::IniFormat };
            settings.setValue (ZoneColors::zoneColorKey (Workouts::PWZ::P2),
                               QStringLiteral ("not-a-color"));
            settings.sync ();
          }
          {
            QSettings settings{ filePath, QSettings::IniFormat };
            ZoneColors zoneColors{ settings };
            checks.checkEq (
                zoneColors.getZoneColor (Workouts::PWZ::P2),
                Colors::defaultZone2,
                "a malformed entry falls back to the zone default");
            checks.checkEq (zoneColors.getZoneColor (Workouts::PWZ::P3),
                            Colors::defaultZone3,
                            "other zones are unaffected");
          }
        });

  // --- AppSettings: window settings ---

  registry.add ("settings.windowRoundTrip",
                [] (FailureCollector &checks)
                  {
                    QTemporaryDir tempDir;
                    const auto filePath{ iniFilePath (tempDir) };
                    QSettings settings{ filePath, QSettings::IniFormat };
                    AppSettings appSettings{ settings };

                    checks.checkTrue (
                        !appSettings.hasWindowSettings (),
                        "no window settings before the first save");

                    QMainWindow firstWindow;
                    firstWindow.resize (savedWindowWidth, savedWindowHeight);
                    appSettings.saveWindow (firstWindow);

                    checks.checkTrue (appSettings.hasWindowSettings (),
                                      "window settings present after save");

                    QMainWindow secondWindow;
                    appSettings.restoreWindow (secondWindow);
                    checks.checkEq (secondWindow.width (), savedWindowWidth,
                                    "saved width restored");
                    checks.checkEq (secondWindow.height (), savedWindowHeight,
                                    "saved height restored");
                  });

  // --- MainWindowUI: zone-label color buttons ---

  registry.add (
      "mainwindow.zoneColorButtons",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto &buttons{ fixture.zoneColorButtons () };
          checks.checkTrue (buttons.size () == Colors::powerZoneCount,
                            "one color button per power zone");
          for (qsizetype index{ 0 };
               index < static_cast<qsizetype> (buttons.size ()); ++index)
            {
              auto *button{ buttons.at (static_cast<std::size_t> (index)) };
              checks.requireNotNull (button, "button exists");
              const auto styleSheet{ button->styleSheet () };
              checks.checkTrue (
                  styleSheet.contains ("border-radius"),
                  std::format ("zone {} button keeps rounded corners", index));
              checks.checkTrue (
                  styleSheet.contains (
                      QString ("background-color: %1")
                          .arg (Colors::defaultZoneColor (
                                    static_cast<Workouts::PWZ> (index + 1))
                                    .name ())),
                  std::format ("zone {} button shows the default zone color",
                               index));
              checks.checkTrue (
                  !button->toolTip ().isEmpty (),
                  std::format ("zone {} button has a tooltip", index));
              checks.checkEq (
                  button->cursor ().shape (), Qt::PointingHandCursor,
                  std::format ("zone {} button offers a pointing hand",
                               index));
            }
        });

  registry.add (
      "mainwindow.applyZoneColorUpdatesAndPersists",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto updatedColor{ savedTestColor };
          fixture.applyZoneColor (lastZoneIndex, updatedColor);

          const auto &buttons{ fixture.zoneColorButtons () };
          auto *button = buttons.at (static_cast<std::size_t> (lastZoneIndex));
          checks.requireNotNull (button, "zone button exists");
          checks.checkTrue (
              button->styleSheet ().contains (updatedColor.name ()),
              "the button reflects the applied color");

          // The colors persist: a fresh instance over the
          // application's user-scope storage reads them back. Within
          // the fixture's sandbox this resolves to the fixture's
          // temporary directory.
          QSettings reloaded{
            QSettings::IniFormat, QSettings::UserScope,
            QString::fromUtf8 (AppSettings::organizationName.data (),
                               AppSettings::organizationName.size ()),
            QString::fromUtf8 (AppSettings::applicationName.data (),
                               AppSettings::applicationName.size ())
          };
          ZoneColors reloadedColors{ reloaded };
          checks.checkEq (reloadedColors.getZoneColor (lastZone), updatedColor,
                          "the applied color persists");
          checks.checkEq (reloadedColors.getZoneColor (firstZone),
                          Colors::defaultZone1,
                          "untouched zones keep their defaults");
        });

  registry.add (
      "mainwindow.applyZoneColorUpdatesTree",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          checks.requireTrue (
              fixture.loadWorkout (makePowerWorkout ()).has_value (),
              "workout loaded");

          // The PowerZone interval sits in PowerValues::powerZone; its tree
          // row must repaint with a newly applied zone color.
          const auto updatedColor{ savedTestColor };
          const auto zoneIndex{
            static_cast<qsizetype> (PowerValues::powerZone) - 1,
          };
          fixture.applyZoneColor (zoneIndex, updatedColor);

          auto *model{ fixture.treeModel () };
          checks.requireNotNull (model, "tree model exists");
          const auto intervalIndex{
            model->index (powerZoneIntervalRow, 0, model->index (0, 0)),
          };
          checks.checkEq (
              model->data (intervalIndex, Qt::DecorationRole).value<QColor> (),
              updatedColor, "the tree row shows the applied color");
        });

  registry.add (
      "mainwindow.zoneColorClickOpensColorDialog",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto colorBefore{ fixture.zoneColor (firstZoneIndex) };
          bool dialogSeen{ false };

          // The click opens a modal color dialog; the responder
          // cancels it, as a user pressing Cancel would.
          QTimer responder;
          QObject::connect (&responder, &QTimer::timeout,
                            [&dialogSeen]
                              {
                                auto *dialog = qobject_cast<QColorDialog *> (
                                    QApplication::activeModalWidget ());
                                if (dialog != nullptr)
                                  {
                                    dialogSeen = true;
                                    dialog->reject ();
                                  }
                              });
          responder.setSingleShot (true);
          responder.setInterval (dialogResponderIntervalMs);
          responder.start ();

          const auto &buttons{ fixture.zoneColorButtons () };
          auto *button
              = buttons.at (static_cast<std::size_t> (firstZoneIndex));
          checks.requireNotNull (button, "zone button exists");
          button->click ();
          responder.stop ();

          checks.checkTrue (dialogSeen,
                            "clicking the zone label opens the color dialog");
          checks.checkEq (fixture.zoneColor (firstZoneIndex), colorBefore,
                          "cancelling the dialog keeps the colors");
        });

  registry.add (
      "mainwindow.zoneColorsRestoredOnStartup",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto customColor{ QColorConstants::DarkGreen };
          fixture.applyZoneColor (lastZoneIndex, customColor);

          // A window built inside the fixture's sandboxed settings
          // scope loads the persisted colors.
          MainWindowUI restoredWindow;
          checks.checkEq (
              MainWindowUITests::zoneColor (restoredWindow, lastZoneIndex),
              customColor, "the persisted color is restored");
          checks.checkEq (
              MainWindowUITests::zoneColor (restoredWindow, firstZoneIndex),
              Colors::defaultZone1, "untouched zones keep their defaults");
        });
}
