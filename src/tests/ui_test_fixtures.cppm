export module ui_test_fixtures;

import std;
import Qt;
import mainwindow;
import workoutmodel;
import workoutview;
import workoutcommon;
import workoutlib;
import color;
import interval;

namespace
{
constexpr double comparisonTolerance{ 1e-9 };
constexpr int modalWatchdogIntervalMs{ 2000 };

// The INI file name the zone-color fixture sandbox uses.
const QLatin1StringView zoneColorIniFileName{ "/zone_colors.ini" };

QString zoneColorIniPath (const QTemporaryDir &tempDir)
{
  QString filePath{ tempDir.path () };
  filePath += zoneColorIniFileName;
  return filePath;
}
}

export struct PowerValues
{
  static constexpr Workouts::PowerType ftp{ 200 };
  static constexpr Workouts::PowerType absLower{ 100 };
  static constexpr Workouts::PowerType absUpper{ 200 };
  static constexpr Workouts::PowerType subAbsLower{ 110 };
  static constexpr Workouts::PowerType subAbsUpper{ 210 };
  static constexpr Workouts::PowerType relLower{ 50 };
  static constexpr Workouts::PowerType relUpper{ 100 };
  static constexpr std::uint8_t powerZone{ 4 };
  static constexpr int intervalOneSeconds{ 60 };
  static constexpr int intervalOneSubSeconds{ 30 };
  static constexpr int intervalTwoSeconds{ 45 };
  static constexpr int intervalThreeSeconds{ 60 };
};

export struct HeartRateValues
{
  static constexpr Workouts::HrType maxHR{ 180 };
  static constexpr Workouts::HrType absLower{ 135 };
  static constexpr Workouts::HrType absUpper{ 162 };
  static constexpr Workouts::HrType relLower{ 75 };
  static constexpr Workouts::HrType relUpper{ 90 };
  static constexpr std::uint8_t heartRateZone{ 3 };
  static constexpr int intervalSeconds{ 60 };
};

export Workouts::Workout makePowerWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Test workout", "Test notes." };
  Workouts::Workout::setFtp (PowerValues::ftp);

  Interval first{ Intensity{ IntensityPair{ PowerValues::absLower,
                                            PowerValues::absUpper },
                             IntensityUnit::Watts },
                  std::chrono::seconds{ PowerValues::intervalOneSeconds } };
  first.addSubInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::subAbsLower,
                                          PowerValues::subAbsUpper },
                           IntensityUnit::Watts },
                std::chrono::seconds{ PowerValues::intervalOneSubSeconds } });
  workout.addInterval (std::move (first));

  Interval second{ Intensity{ IntensityPair{ PowerValues::relLower,
                                             PowerValues::relUpper },
                              IntensityUnit::PercentFTP },
                   std::chrono::seconds{ PowerValues::intervalTwoSeconds } };
  second.addRepeat (Repeat{ .begin = -1, .end = -1, .times = 3 });
  workout.addInterval (std::move (second));

  Interval third{ Intensity{ PowerValues::powerZone,
                             IntensityUnit::PowerZone },
                  std::chrono::seconds{ PowerValues::intervalThreeSeconds } };
  workout.addInterval (std::move (third));
  return workout;
}

export Workouts::Workout makeHeartRateWorkout ()
{
  using namespace Workouts;
  Workout workout{ "HR workout", "Heart-rate conversion fixture." };
  workout.addInterval (
      Interval{ Intensity{ IntensityPair{ HeartRateValues::absLower,
                                          HeartRateValues::absUpper },
                           IntensityUnit::HeartRateBPM },
                std::chrono::seconds{ HeartRateValues::intervalSeconds } });
  return workout;
}

export struct StatisticsValues
{
  // One hour at exactly FTP keeps the statistics hand-computable:
  // NP = FTP, IF = 1.00 and TSS = 100 (IF² · 3600 / 3600 · 100).
  static constexpr std::chrono::seconds intervalDuration{ 3600 };
};

export Workouts::Workout makeStatisticsWorkout ()
{
  using namespace Workouts;
  Workout workout{ "Stats workout", "Statistics fixture." };
  Workouts::Workout::setFtp (PowerValues::ftp);
  workout.addInterval (
      Interval{ Intensity{ IntensityPair{ PowerValues::ftp, PowerValues::ftp },
                           IntensityUnit::Watts },
                StatisticsValues::intervalDuration });
  return workout;
}

export int intensityUnitIndex (QComboBox &box, Workouts::IntensityUnit unit)
{ return box.findData (QVariant::fromValue (std::to_underlying (unit))); }

// Selects the repeat-boundary item carrying the given anchor index
// (-1 for the parent interval, 0.. for sub-intervals).
export bool selectRepeatBoundary (QComboBox &box, int anchorIndex)
{
  const int row{ box.findData (anchorIndex) };
  if (row < 0)
    {
      return false;
    }
  box.setCurrentIndex (row);
  return true;
}

// Selects the repeat-list row at the given row index; the row order
// matches the workout's repeat order.
export bool selectRepeatRow (QListView &list, int rowIndex)
{
  if (list.model () == nullptr || list.selectionModel () == nullptr)
    {
      return false;
    }
  const auto index{ list.model ()->index (rowIndex, 0) };
  if (!index.isValid ())
    {
      return false;
    }
  list.selectionModel ()->select (index, QItemSelectionModel::ClearAndSelect
                                             | QItemSelectionModel::Rows);
  return true;
}

export bool nearlyEqual (double left, double right)
{ return std::abs (left - right) < comparisonTolerance; }

export class GlobalStateGuard
{
public:
  GlobalStateGuard ()
      : m_ftp{ Workouts::TrainingData::instance ().getFtp () }, m_maxHeartRate{
          Workouts::TrainingData::instance ().getMaxHeartRate (),
        }
  {
  }
  GlobalStateGuard (const GlobalStateGuard &) = delete;
  GlobalStateGuard &operator= (const GlobalStateGuard &) = delete;
  GlobalStateGuard (GlobalStateGuard &&) = delete;
  GlobalStateGuard &operator= (GlobalStateGuard &&) = delete;

  ~GlobalStateGuard ()
  {
    Workouts::setFtp (m_ftp);
    Workouts::setMaxHeartRate (m_maxHeartRate);
  }

private:
  Workouts::PowerType m_ftp;
  Workouts::HrType m_maxHeartRate;
};

/**
 * @brief Redirects the user-scope INI settings location to a fresh temporary
 * directory for the guard's lifetime.
 *
 * Windows under test never read or write the real user configuration: every
 * QSettings(IniFormat, UserScope) — including windows built inside a test's
 * scope — resolves to the guard's directory. Destruction restores the default
 * location (the GenericConfigLocation base QSettings derives its paths from).
 */
export class SettingsSandboxGuard
{
public:
  SettingsSandboxGuard ()
  {
    QSettings::setPath (QSettings::IniFormat, QSettings::UserScope,
                        m_tempDir.path ());
  }
  SettingsSandboxGuard (const SettingsSandboxGuard &) = delete;
  SettingsSandboxGuard &operator= (const SettingsSandboxGuard &) = delete;
  SettingsSandboxGuard (SettingsSandboxGuard &&) = delete;
  SettingsSandboxGuard &operator= (SettingsSandboxGuard &&) = delete;

  ~SettingsSandboxGuard ()
  {
    QSettings::setPath (QSettings::IniFormat, QSettings::UserScope,
                        QStandardPaths::writableLocation (
                            QStandardPaths::GenericConfigLocation));
  }

private:
  QTemporaryDir m_tempDir;
};

/**
 * @brief Throwaway zone-color storage for tests outside the settings sandbox.
 *
 * Backs a ZoneColors with a temporary INI file, so tests constructing models
 * or views directly never read or write the user's real configuration.
 */
export class ZoneColorsFixture
{
public:
  ZoneColorsFixture () = default;

  ZoneColors &zoneColors () noexcept { return m_zoneColors; }

private:
  // Declaration order is intentional: the settings resolve to a file inside
  // the temporary directory, and the ZoneColors wraps that settings instance.
  QTemporaryDir m_tempDir;
  QSettings m_settings{ zoneColorIniPath (m_tempDir), QSettings::IniFormat };
  ZoneColors m_zoneColors{ m_settings };
};

export struct ModalDialogResult
{
  bool dialogSeen{ false };
  bool clicked{ false };
  bool failed{ false };
  // The dialog's main text, so tests can assert that the library's error
  // reason reaches the user instead of a generic message.
  QString text{};
};

// Runs an action that may open a modal dialog while two stack-owned timers
// handle the expected response and a watchdog. Both timers are stopped and
// destroyed on every exit path, including exceptions.
export template <typename Action>
ModalDialogResult
withModalDialogResponder (QDialogButtonBox::StandardButton button,
                          Action &&action)
{
  QTimer actionTimer;
  QTimer watchdog;
  ModalDialogResult result;

  QObject::connect (
      &actionTimer, &QTimer::timeout,
      [&]
        {
          auto *widget{ QApplication::activeModalWidget () };
          auto *box{ qobject_cast<QMessageBox *> (widget) };
          if (box == nullptr)
            {
              return;
            }
          result.dialogSeen = true;
          result.text = box->text ();
          auto *buttonBox{ box->findChild<QDialogButtonBox *> () };
          auto *buttonWidget
              = buttonBox == nullptr ? nullptr : buttonBox->button (button);
          if (buttonWidget == nullptr)
            {
              result.failed = true;
              box->reject ();
              return;
            }
          result.clicked = true;
          buttonWidget->click ();
        });
  QObject::connect (
      &watchdog, &QTimer::timeout,
      [&]
        {
          if (auto *widget{ QApplication::activeModalWidget () };
              widget != nullptr)
            {
              result.failed = true;
              if (auto *dialog{ qobject_cast<QDialog *> (widget) };
                  dialog != nullptr)
                {
                  dialog->reject ();
                }
              else
                {
                  widget->close ();
                }
            }
        });

  actionTimer.setSingleShot (true);
  actionTimer.setInterval (0);
  watchdog.setSingleShot (true);
  watchdog.setInterval (modalWatchdogIntervalMs);
  actionTimer.start ();
  watchdog.start ();
  std::forward<Action> (action) ();
  actionTimer.stop ();
  watchdog.stop ();
  return result;
}

/** Owns a stack window and restores process-global capacity state afterward.
 */
export class MainWindowFixture
{
public:
  MainWindowFixture () = default;

  MainWindowUI &window () noexcept { return m_window; }
  const MainWindowUI &window () const noexcept { return m_window; }
  Workouts::Workout *workout () noexcept
  { return MainWindowUITests::workout (m_window); }
  const Workouts::Workout *workout () const noexcept
  { return MainWindowUITests::workout (m_window); }

  QTreeView *treeView () noexcept
  { return MainWindowUITests::treeView (m_window); }
  WorkoutModel *treeModel () noexcept
  { return MainWindowUITests::treeModel (m_window); }
  WorkoutView *workoutView () noexcept
  { return MainWindowUITests::workoutView (m_window); }
  QStackedWidget *panelStack () noexcept
  { return MainWindowUITests::panelStack (m_window); }
  QComboBox *workoutTypeBox () noexcept
  { return MainWindowUITests::workoutTypeBox (m_window); }
  QComboBox *intensityUnitBox () noexcept
  { return MainWindowUITests::intensityUnitBox (m_window); }
  QComboBox *durationUnitBox () noexcept
  { return MainWindowUITests::durationUnitBox (m_window); }
  QSpinBox *capacitySpinBox () noexcept
  { return MainWindowUITests::ftpSpinBox (m_window); }
  QLabel *capacityLabel () noexcept
  { return MainWindowUITests::capacityLabel (m_window); }
  QSpinBox *intensityValue () noexcept
  { return MainWindowUITests::intensityValue (m_window); }
  QDoubleSpinBox *durationValue () noexcept
  { return MainWindowUITests::durationValue (m_window); }
  QSpinBox *subIntervalIntensity () noexcept
  { return MainWindowUITests::subIntervalIntensity (m_window); }
  QDoubleSpinBox *subIntervalDuration () noexcept
  { return MainWindowUITests::subIntervalDuration (m_window); }
  QPushButton *addSubIntervalButton () noexcept
  { return MainWindowUITests::addSubIntervalButton (m_window); }
  QPushButton *removeSubIntervalButton () noexcept
  { return MainWindowUITests::removeSubIntervalButton (m_window); }
  QListView *subIntervalList () noexcept
  { return MainWindowUITests::subIntervalList (m_window); }
  QComboBox *repeatBegin () noexcept
  { return MainWindowUITests::repeatBegin (m_window); }
  QComboBox *repeatEnd () noexcept
  { return MainWindowUITests::repeatEnd (m_window); }
  QSpinBox *repeatTimes () noexcept
  { return MainWindowUITests::repeatTimes (m_window); }
  QPushButton *addRepeatButton () noexcept
  { return MainWindowUITests::addRepeatButton (m_window); }
  QPushButton *removeRepeatButton () noexcept
  { return MainWindowUITests::removeRepeatButton (m_window); }
  QListView *repeatList () noexcept
  { return MainWindowUITests::repeatList (m_window); }
  QAction *removeIntervalAction () noexcept
  { return MainWindowUITests::removeIntervalAction (m_window); }

  QLineEdit *workoutNameEdit () noexcept
  { return MainWindowUITests::workoutNameEdit (m_window); }
  QPlainTextEdit *workoutNotesEdit () noexcept
  { return MainWindowUITests::workoutNotesEdit (m_window); }
  QLabel *statDurationLabel () noexcept
  { return MainWindowUITests::statDurationLabel (m_window); }
  QLabel *statTssLabel () noexcept
  { return MainWindowUITests::statTssLabel (m_window); }
  QLabel *statIntensityFactorLabel () noexcept
  { return MainWindowUITests::statIntensityFactorLabel (m_window); }

  QAction *newAction () noexcept
  { return m_window.findChild<QAction *> ("newAction"); }
  QAction *addIntervalAction () noexcept
  { return m_window.findChild<QAction *> ("addIntervalAction"); }
  QAction *openAction () noexcept
  { return m_window.findChild<QAction *> ("openAction"); }
  QAction *saveAction () noexcept
  { return m_window.findChild<QAction *> ("saveAction"); }
  QAction *saveAsAction () noexcept
  { return m_window.findChild<QAction *> ("saveAsAction"); }

  Workouts::voidReturn loadWorkout (Workouts::Workout workout)
  { return MainWindowUITests::loadWorkout (m_window, std::move (workout)); }

  void openFile (const std::optional<QString> &selectedFile)
  { MainWindowUITests::openFile (m_window, selectedFile); }

  void saveFileAs (const std::optional<QString> &selectedFile)
  { MainWindowUITests::saveFileAs (m_window, selectedFile); }

  void save () { MainWindowUITests::saveFile (m_window); }

  QString fileName () const { return MainWindowUITests::fileName (m_window); }
  IntensityBasis intensityBasis () const
  { return MainWindowUITests::intensityBasis (m_window); }

  // The name filter the save dialog builds for the current workout.
  QString saveFileFilter () const noexcept
  { return MainWindowUITests::saveFileFilter (m_window); }

  bool selectRow (const QModelIndex &index)
  {
    if (!index.isValid () || treeView () == nullptr
        || treeView ()->selectionModel () == nullptr)
      {
        return false;
      }
    treeView ()->selectionModel ()->select (index,
                                            QItemSelectionModel::ClearAndSelect
                                                | QItemSelectionModel::Rows);
    return true;
  }

  bool selectInterval (const std::vector<std::size_t> &path)
  {
    if (path.empty () || workout () == nullptr || treeModel () == nullptr)
      {
        return false;
      }
    if (!workout ()->intervalAt (path))
      {
        return false;
      }

    // Intervals hang below the workout root row (the single top-level
    // row), so the walk starts under it.
    QModelIndex index = treeModel ()->index (0, 0);
    if (!index.isValid ())
      {
        return false;
      }
    for (const auto row : path)
      {
        if (row > static_cast<std::size_t> (std::numeric_limits<int>::max ()))
          {
            return false;
          }
        index = treeModel ()->index (static_cast<int> (row), 0, index);
        if (!index.isValid ())
          {
            return false;
          }
      }
    return selectRow (index);
  }

  bool selectIntensityUnit (Workouts::IntensityUnit unit)
  {
    if (intensityUnitBox () == nullptr)
      {
        return false;
      }
    const int index{ intensityUnitIndex (*intensityUnitBox (), unit) };
    if (index < 0)
      {
        return false;
      }
    intensityUnitBox ()->setCurrentIndex (index);
    return true;
  }

  bool selectDurationUnit (bool inMinutes)
  {
    if (durationUnitBox () == nullptr)
      {
        return false;
      }
    const int index{ durationUnitBox ()->findData (inMinutes ? 1 : 0) };
    if (index < 0)
      {
        return false;
      }
    durationUnitBox ()->setCurrentIndex (index);
    return true;
  }

  const Workouts::Interval *
  interval (const std::vector<std::size_t> &path) const
  {
    if (workout () == nullptr)
      {
        return nullptr;
      }
    const auto result{ workout ()->intervalAt (path) };
    return result ? result.value () : nullptr;
  }

  std::vector<std::size_t> selectedPath () const
  { return MainWindowUITests::selectedPath (m_window); }
  NodeType selectedNodeType () const
  { return MainWindowUITests::selectedNodeType (m_window); }

  ModalDialogResult switchWorkoutType (QDialogButtonBox::StandardButton button)
  {
    return withModalDialogResponder (
        button, [this] { workoutTypeBox ()->setCurrentIndex (1); });
  }

  // Triggers the New action while a modal responder answers its
  // confirmation dialog (if one appears).
  ModalDialogResult startNewWorkout (QDialogButtonBox::StandardButton button)
  {
    return withModalDialogResponder (button,
                                     [this] { newAction ()->trigger (); });
  }

  const std::vector<QPushButton *> &zoneColorButtons () const noexcept
  { return MainWindowUITests::zoneColorButtons (m_window); }

  void applyZoneColor (qsizetype zoneIndex, const QColor &color)
  { MainWindowUITests::applyZoneColor (m_window, zoneIndex, color); }

  QColor zoneColor (qsizetype zoneIndex) const noexcept
  { return MainWindowUITests::zoneColor (m_window, zoneIndex); }

private:
  // Declaration order is intentional: the settings sandbox is active before
  // the window is built (its QSettings resolves to the sandbox directory)
  // and destroyed after the window. The window is destroyed before the
  // global-state guard restores the values captured before construction.
  SettingsSandboxGuard m_settingsSandbox;
  GlobalStateGuard m_globalState;
  MainWindowUI m_window;
};
