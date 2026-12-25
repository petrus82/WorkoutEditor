export module settings_tests;

import std;
import Qt;
import testregistry;
import settings;
import workoutcommon;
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

// The color-dialog responder polls for the modal dialog at this interval.
constexpr int dialogResponderIntervalMs{ 200 };

// Seven distinct colors covering the palette, used for the round-trip and
// the applied-color tests.
const QList<QColor> testZoneColors{
  QColorConstants::Red,     QColorConstants::Green,   QColorConstants::Blue,
  QColorConstants::Yellow,  QColorConstants::Magenta, QColorConstants::Cyan,
  QColorConstants::DarkRed,
};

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
 * @brief Registers the settings tests: the QSettings-backed AppSettings
 * round-trips plus the main window's zone-label color wiring.
 */
export void registerSettingsTests ()
{
  auto &registry = testing::Registry::instance ();

  // --- AppSettings: zone colors ---

  registry.add (
      "settings.zoneColorsRoundTrip",
      [] (FailureCollector &checks)
        {
          QTemporaryDir tempDir;
          const auto filePath{ iniFilePath (tempDir) };

          {
            QSettings settings{ filePath, QSettings::IniFormat };
            AppSettings appSettings{ settings };
            checks.checkTrue (appSettings.zoneColors ().isEmpty (),
                              "unset colors yield an empty list");
            appSettings.setZoneColors (testZoneColors);
          }

          {
            QSettings settings{ filePath, QSettings::IniFormat };
            AppSettings appSettings{ settings };
            const auto loaded{ appSettings.zoneColors () };
            checks.requireTrue (loaded.size () == testZoneColors.size (),
                                "color count survives the round-trip");
            for (qsizetype index{ 0 };
                 index < static_cast<qsizetype> (loaded.size ()); ++index)
              {
                checks.checkEq (loaded.at (index), testZoneColors.at (index),
                                std::format ("zone {} color survives", index));
              }
          }
        });

  registry.add (
      "settings.zoneColorsMalformedEntry",
      [] (FailureCollector &checks)
        {
          QTemporaryDir tempDir;
          const auto filePath{ iniFilePath (tempDir) };
          {
            // Write a malformed entry directly: one unparsable name
            // must invalidate the whole stored list.
            QSettings settings{ filePath, QSettings::IniFormat };
            settings.setValue (
                QString::fromUtf8 (AppSettings::zoneColorsKey.data (),
                                   AppSettings::zoneColorsKey.size ()),
                QStringList{
                    QStringLiteral ("#ff0000"),
                    QStringLiteral ("not-a-color"),
                });
            settings.sync ();
          }
          {
            QSettings settings{ filePath, QSettings::IniFormat };
            AppSettings appSettings{ settings };
            checks.checkTrue (appSettings.zoneColors ().isEmpty (),
                              "a malformed entry invalidates the list");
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
                          .arg (Colors::zoneColors.at (index).name ())),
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
          const auto updatedColor{ QColorConstants::Red };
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
          AppSettings reloadedSettings{ reloaded };
          const auto colors{ reloadedSettings.zoneColors () };
          checks.requireTrue (colors.size () == Colors::powerZoneCount,
                              "all zone colors persist");
          checks.checkEq (colors.at (lastZoneIndex), updatedColor,
                          "the applied color persists");
          for (qsizetype index{ 0 }; index < lastZoneIndex; ++index)
            {
              checks.checkEq (
                  colors.at (index), Colors::zoneColors.at (index),
                  std::format ("zone {} keeps its default", index));
            }
        });

  registry.add (
      "mainwindow.zoneColorClickOpensColorDialog",
      [] (FailureCollector &checks)
        {
          MainWindowFixture fixture;
          const auto colorsBefore{ fixture.zoneLabelColors () };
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
          checks.checkTrue (fixture.zoneLabelColors () == colorsBefore,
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
          const auto restoredColors
              = MainWindowUITests::zoneLabelColors (restoredWindow);
          checks.checkTrue (restoredColors.size () == Colors::powerZoneCount,
                            "the restored window has one color per zone");
          checks.checkEq (restoredColors.at (lastZoneIndex), customColor,
                          "the persisted color is restored");
          checks.checkEq (restoredColors.at (firstZoneIndex), Colors::zone1,
                          "untouched zones keep their defaults");
        });
}