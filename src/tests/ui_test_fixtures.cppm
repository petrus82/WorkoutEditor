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
constexpr int modalWatchdogIntervalMs{ 2000 };

// The INI file name the zone-color fixture sandbox uses.
const QLatin1StringView zoneColorIniFileName{ "/zone_colors.ini" };
}

// Exported, not internal: ZoneColorsFixture's member initializer below calls
// it and importing translation units construct that fixture, so the helper
// must be visible across the module boundary.
export QString zoneColorIniPath (const QTemporaryDir &tempDir)
{
  QString filePath{ tempDir.path () };
  filePath += zoneColorIniFileName;
  return filePath;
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

// Builds the canonical three-interval power workout used across the UI
// suites. Defined in the module implementation unit.
export Workouts::Workout makePowerWorkout ();

export Workouts::Workout makeHeartRateWorkout ();

export struct StatisticsValues
{
  // One hour at exactly FTP keeps the statistics hand-computable:
  // NP = FTP, Bike Intensity = 1.00 and Bike Stress Score = 100 (Bike
  // Intensity² · 3600 / 3600 · 100).
  static constexpr std::chrono::seconds intervalDuration{ 3600 };
};

// Builds the one-hour FTP workout for the statistics assertions. Defined in
// the module implementation unit.
export Workouts::Workout makeStatisticsWorkout ();

export int intensityUnitIndex (QComboBox &box, Workouts::IntensityUnit unit);

// Selects the repeat-boundary item carrying the given anchor index
// (-1 for the parent interval, 0.. for sub-intervals). Defined in the
// module implementation unit.
export bool selectRepeatBoundary (QComboBox &box, int anchorIndex);

// Defined in the module implementation unit.
export bool nearlyEqual (double left, double right);

/** Owns the training data's capacity values and restores them on destruction.
 */
export class GlobalStateGuard
{
public:
  GlobalStateGuard ();
  GlobalStateGuard (const GlobalStateGuard &) = delete;
  GlobalStateGuard &operator= (const GlobalStateGuard &) = delete;
  GlobalStateGuard (GlobalStateGuard &&) = delete;
  GlobalStateGuard &operator= (GlobalStateGuard &&) = delete;

  ~GlobalStateGuard ();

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
  SettingsSandboxGuard ();
  SettingsSandboxGuard (const SettingsSandboxGuard &) = delete;
  SettingsSandboxGuard &operator= (const SettingsSandboxGuard &) = delete;
  SettingsSandboxGuard (SettingsSandboxGuard &&) = delete;
  SettingsSandboxGuard &operator= (SettingsSandboxGuard &&) = delete;

  ~SettingsSandboxGuard ();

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

  ZoneColors &zoneColors () noexcept;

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

// Shared engine of the modal responders: runs the action while the action
// timer answers the first modal dialog through the button the resolver
// returns, and the watchdog closes any dialog still open afterwards. Both
// timers are stopped and destroyed on every exit path, including exceptions.
// Exported rather than internal: the responders below are templates the
// test implementation units instantiate, so the engine must be visible to
// them (anonymous-namespace definitions are not).
template <typename ButtonResolver, typename Action>
ModalDialogResult runModalDialogResponder (ButtonResolver &&resolveButton,
                                           Action &&action)
{
  QTimer actionTimer;
  QTimer watchdog;
  ModalDialogResult result;

  QObject::connect (&actionTimer, &QTimer::timeout,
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
                        auto *buttonWidget = std::forward<ButtonResolver> (
                            resolveButton) (*box);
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

// Runs an action that may open a modal dialog while two stack-owned timers
// handle the expected response (the standard button) and a watchdog. Any
// dialog still open when the action returns is closed by the watchdog.
export template <typename Action>
ModalDialogResult
withModalDialogResponder (QDialogButtonBox::StandardButton button,
                          Action &&action)
{
  return runModalDialogResponder (
      [button] (QMessageBox &box) -> QAbstractButton *
        {
          auto *buttonBox{ box.findChild<QDialogButtonBox *> () };
          return buttonBox == nullptr ? nullptr : buttonBox->button (button);
        },
      std::forward<Action> (action));
}

// Runs an action that may open a modal dialog whose answer is a custom
// (non-standard) button: the responder clicks the button whose text matches.
export template <typename Action>
ModalDialogResult withModalDialogResponderForText (std::string_view buttonText,
                                                   Action &&action)
{
  return runModalDialogResponder (
      [buttonText] (QMessageBox &box) -> QAbstractButton *
        {
          auto *buttonBox{ box.findChild<QDialogButtonBox *> () };
          if (buttonBox == nullptr)
            {
              return nullptr;
            }
          const auto expected{ QString::fromUtf8 (buttonText) };
          for (auto *candidate : buttonBox->buttons ())
            {
              if (candidate->text () == expected)
                {
                  return candidate;
                }
            }
          return nullptr;
        },
      std::forward<Action> (action));
}

/** Owns a stack window and restores process-global capacity state afterward.
 */
export class MainWindowFixture
{
public:
  MainWindowFixture () = default;

  // Test-only observability accessors for the fixture's window and its
  // widgets; all defined in the module implementation unit.
  MainWindowUI &window () noexcept;
  const MainWindowUI &window () const noexcept;
  Workouts::Workout *workout () noexcept;
  const Workouts::Workout *workout () const noexcept;

  QTreeView *treeView () noexcept;
  WorkoutModel *treeModel () noexcept;
  WorkoutView *workoutView () noexcept;
  QStackedWidget *panelStack () noexcept;
  QComboBox *workoutTypeBox () noexcept;
  QComboBox *intensityUnitBox () noexcept;
  QComboBox *durationUnitBox () noexcept;
  QSpinBox *capacitySpinBox () noexcept;
  QLabel *capacityLabel () noexcept;
  QSpinBox *intensityValueLow () noexcept;
  QSpinBox *intensityValueHigh () noexcept;
  QDoubleSpinBox *durationValue () noexcept;
  QPushButton *addSubIntervalButton () noexcept;

  // The number of sub-interval panels stacked in the sub-interval group.
  int subIntervalPanelCount () noexcept;

  // The widgets of the sub-interval panel at @p index; nullptr when no panel
  // exists at that index.
  QSpinBox *subIntervalPanelLow (std::size_t index) noexcept;
  QSpinBox *subIntervalPanelHigh (std::size_t index) noexcept;
  QDoubleSpinBox *subIntervalPanelDuration (std::size_t index) noexcept;
  QPushButton *subIntervalPanelRemoveButton (std::size_t index) noexcept;

  // The QFrame of the sub-interval panel at @p index; nullptr when no panel
  // exists at that index.
  QFrame *subIntervalPanelFrame (std::size_t index) noexcept;

  // The container the sub-interval panels are stacked in.
  QWidget *subIntervalPanelContainer () noexcept;

  // The scroll area the interval panel is hosted in.
  QScrollArea *intervalPanelScrollArea () noexcept;

  // The repeat group's persistent Add button (lives in a prototype frame).
  QPushButton *addRepeatButton () noexcept;

  // The number of repeat panels stacked in the repeat group.
  int repeatPanelCount () noexcept;

  // The widgets of the repeat panel at @p index; nullptr when no panel exists
  // at that index.
  QComboBox *repeatPanelBegin (std::size_t index) noexcept;
  QComboBox *repeatPanelEnd (std::size_t index) noexcept;
  QSpinBox *repeatPanelTimes (std::size_t index) noexcept;
  QPushButton *repeatPanelRemoveButton (std::size_t index) noexcept;

  // The QFrame of the repeat panel at @p index; nullptr when no panel exists
  // at that index.
  QFrame *repeatPanelFrame (std::size_t index) noexcept;

  // The container the repeat panels are stacked in.
  QWidget *repeatPanelContainer () noexcept;

  QAction *removeIntervalAction () noexcept;

  QLineEdit *workoutNameEdit () noexcept;
  QPlainTextEdit *workoutNotesEdit () noexcept;
  QLabel *statDurationLabel () noexcept;
  QLabel *statBikeStressScoreLabel () noexcept;
  QLabel *statBikeIntensityLabel () noexcept;

  QAction *newAction () noexcept;
  QAction *addIntervalAction () noexcept;
  QAction *openAction () noexcept;
  QAction *saveAction () noexcept;
  QAction *saveAsAction () noexcept;

  Workouts::voidReturn loadWorkout (Workouts::Workout workout);

  void openFile (const std::optional<QString> &selectedFile);

  void saveFileAs (const std::optional<std::filesystem::path> &selectedFile);

  // The dialog-free counterpart of the save dialog's decision logic: drives
  // the extension completion and the overwrite confirmation without a dialog.
  std::optional<std::filesystem::path>
  finalizeSaveTarget (const std::filesystem::path &file,
                      SaveFileFormat format);

  void save ();

  QString fileName () const;
  IntensityBasis intensityBasis () const;

  // The name filter the save dialog builds for the current workout.
  QString saveFileFilter () const noexcept;

  // The differing-targets flag: true while the two target spinboxes hold
  // different values.
  bool intensityTargetsDiffer () const noexcept;

  // Injects the answer of the low/high save question, so tests drive the
  // collapse-and-save outcomes without opening the dialog.
  void setLowHighChoicePrompt (std::function<LowHighSaveChoice ()> prompt);

  // Injects the answer of the overwrite question, so tests drive the
  // overwrite outcomes without opening the dialog.
  void setOverwritePrompt (
      std::function<bool (const std::filesystem::path &)> prompt);

  bool selectRow (const QModelIndex &index);

  bool selectInterval (const std::vector<std::size_t> &path);

  // Selects the tree row of the repeat at @p repeatIndex under the interval
  // at @p path.
  bool selectRepeatNode (const std::vector<std::size_t> &path,
                         std::size_t repeatIndex);

  bool selectIntensityUnit (Workouts::IntensityUnit unit);

  bool selectDurationUnit (bool inMinutes);

  const Workouts::Interval *
  interval (const std::vector<std::size_t> &path) const;

  std::vector<std::size_t> selectedPath () const;
  NodeType selectedNodeType () const;

  ModalDialogResult
  switchWorkoutType (QDialogButtonBox::StandardButton button);

  // Triggers the New action while a modal responder answers its
  // confirmation dialog (if one appears).
  ModalDialogResult startNewWorkout (QDialogButtonBox::StandardButton button);

  const std::vector<QPushButton *> &zoneColorButtons () const noexcept;

  void applyZoneColor (qsizetype zoneIndex, const QColor &color);

  QColor zoneColor (qsizetype zoneIndex) const noexcept;

private:
  // Declaration order is intentional: the settings sandbox is active before
  // the window is built (its QSettings resolves to the sandbox directory)
  // and destroyed after the window. The window is destroyed before the
  // global-state guard restores the values captured before construction.
  SettingsSandboxGuard m_settingsSandbox;
  GlobalStateGuard m_globalState;
  MainWindowUI m_window;
};