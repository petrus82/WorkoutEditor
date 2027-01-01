module ui_test_fixtures;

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
}

/**
 * @brief Builds the canonical three-interval power workout for the UI suites.
 *
 * The workout carries FTP 200 W and three top-level intervals: an absolute
 * interval (100–200 W, 60 s) with a sub-interval (110–210 W, 30 s), a relative
 * interval (50–100 %FTP, 45 s) repeated 3 times, and a power-zone interval
 * (zone 4, 60 s).
 *
 * @return The workout, with the training data's FTP set to PowerValues::ftp.
 * @post The global FTP equals PowerValues::ftp; tests that care about it wrap
 *       the call in a GlobalStateGuard.
 */
Workouts::Workout makePowerWorkout ()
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

/**
 * @brief Builds a single-interval heart-rate workout for conversion fixtures.
 *
 * @return A workout named "HR workout" with one absolute heart-rate interval
 *         (HeartRateValues::absLower–absUpper BPM, 60 s).
 */
Workouts::Workout makeHeartRateWorkout ()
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

/**
 * @brief Builds the one-hour FTP workout for the statistics assertions.
 *
 * @return A workout named "Stats workout" with a single interval at exactly
 *         FTP for StatisticsValues::intervalDuration (one hour), so the
 *         statistics are hand-computable (NP = FTP, Bike Intensity = 1.00,
 * Bike Stress Score = 100).
 * @post The global FTP equals PowerValues::ftp.
 */
Workouts::Workout makeStatisticsWorkout ()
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

/**
 * @brief Finds the combo-box row whose data carries the given intensity unit.
 *
 * @param box The unit combo box to search.
 * @param unit The intensity unit to locate.
 * @return The row index of the unit's entry, or -1 when the box holds no such
 *         entry.
 */
int intensityUnitIndex (QComboBox &box, Workouts::IntensityUnit unit)
{ return box.findData (QVariant::fromValue (std::to_underlying (unit))); }

/**
 * @brief Selects the repeat-boundary combo item carrying the given anchor.
 *
 * @param box The boundary combo box (begin or end).
 * @param anchorIndex The anchor the item carries: -1 for the parent interval,
 *        0-based indices for sub-intervals.
 * @return true when an item with the anchor exists and is now selected, false
 *         when no such item exists (selection unchanged).
 */
bool selectRepeatBoundary (QComboBox &box, int anchorIndex)
{
  const int row{ box.findData (anchorIndex) };
  if (row < 0)
    {
      return false;
    }
  box.setCurrentIndex (row);
  return true;
}

/**
 * @brief Compares two doubles within the fixture's tolerance.
 *
 * @param left The first value.
 * @param right The second value.
 * @return true when |left - right| is below the fixture comparison tolerance
 *         (1e-9), so view geometry comparisons are immune to floating-point
 *         noise.
 */
bool nearlyEqual (double left, double right)
{ return std::abs (left - right) < comparisonTolerance; }

/**
 * @brief Captures the training data's capacity values for later restoration.
 *
 * @pre None; the guard reads the current FTP and max heart rate.
 * @post m_ftp and m_maxHeartRate hold the values captured at construction.
 */
GlobalStateGuard::GlobalStateGuard ()
    : m_ftp{ Workouts::TrainingData::instance ().getFtp () }, m_maxHeartRate{
        Workouts::TrainingData::instance ().getMaxHeartRate (),
      }
{
}

/**
 * @brief Restores the captured capacity values to the training data.
 *
 * @post The training data's FTP and max heart rate equal the values captured
 *       at construction, so a test cannot leak global state into the next one.
 */
GlobalStateGuard::~GlobalStateGuard ()
{
  Workouts::setFtp (m_ftp);
  Workouts::setMaxHeartRate (m_maxHeartRate);
}

/**
 * @brief Redirects user-scope INI settings to a fresh temporary directory.
 *
 * @pre None.
 * @post Every QSettings(IniFormat, UserScope) resolves inside the guard's
 *       temporary directory for the guard's lifetime.
 */
SettingsSandboxGuard::SettingsSandboxGuard ()
{
  QSettings::setPath (QSettings::IniFormat, QSettings::UserScope,
                      m_tempDir.path ());
}

/**
 * @brief Restores the default user-scope settings location.
 *
 * @post User-scope INI settings resolve to the GenericConfigLocation again,
 *       undoing the sandbox for the rest of the process.
 */
SettingsSandboxGuard::~SettingsSandboxGuard ()
{
  QSettings::setPath (QSettings::IniFormat, QSettings::UserScope,
                      QStandardPaths::writableLocation (
                          QStandardPaths::GenericConfigLocation));
}

/**
 * @brief Test-only accessor for the fixture's throwaway zone colors.
 *
 * @return The ZoneColors backed by the fixture's temporary INI file; valid for
 *         the fixture's lifetime.
 */
ZoneColors &ZoneColorsFixture::zoneColors () noexcept { return m_zoneColors; }

/**
 * @brief Test-only accessor for the fixture's window.
 *
 * @return The owned MainWindowUI; valid for the fixture's lifetime.
 */
MainWindowUI &MainWindowFixture::window () noexcept { return m_window; }

/**
 * @brief Test-only const accessor for the fixture's window.
 *
 * @return The owned MainWindowUI; valid for the fixture's lifetime.
 */
const MainWindowUI &MainWindowFixture::window () const noexcept
{ return m_window; }

/**
 * @brief Test-only accessor for the fixture window's current workout.
 *
 * @return Pointer to the loaded workout, or null when none is loaded.
 */
Workouts::Workout *MainWindowFixture::workout () noexcept
{ return MainWindowUITests::workout (m_window); }

/**
 * @brief Test-only const accessor for the fixture window's current workout.
 *
 * @return Pointer to the loaded workout, or null when none is loaded.
 */
const Workouts::Workout *MainWindowFixture::workout () const noexcept
{ return MainWindowUITests::workout (m_window); }

/**
 * @brief Test-only accessor for the tree view widget.
 *
 * @return The workout tree view, or null if the window lacks one.
 */
QTreeView *MainWindowFixture::treeView () noexcept
{ return MainWindowUITests::treeView (m_window); }

/**
 * @brief Test-only accessor for the tree's data model.
 *
 * @return The workout tree model, or null if absent.
 */
WorkoutModel *MainWindowFixture::treeModel () noexcept
{ return MainWindowUITests::treeModel (m_window); }

/**
 * @brief Test-only accessor for the graphical workout view.
 *
 * @return The workout view, or null if absent.
 */
WorkoutView *MainWindowFixture::workoutView () noexcept
{ return MainWindowUITests::workoutView (m_window); }

/**
 * @brief Test-only accessor for the center panel stack.
 *
 * @return The stacked widget holding the editor panels, or null if absent.
 */
QStackedWidget *MainWindowFixture::panelStack () noexcept
{ return MainWindowUITests::panelStack (m_window); }

/**
 * @brief Test-only accessor for the workout-type combo box.
 *
 * @return The workout-type selector, or null if absent.
 */
QComboBox *MainWindowFixture::workoutTypeBox () noexcept
{ return MainWindowUITests::workoutTypeBox (m_window); }

/**
 * @brief Test-only accessor for the intensity-unit combo box.
 *
 * @return The intensity-unit selector, or null if absent.
 */
QComboBox *MainWindowFixture::intensityUnitBox () noexcept
{ return MainWindowUITests::intensityUnitBox (m_window); }

/**
 * @brief Test-only accessor for the duration-unit combo box.
 *
 * @return The duration-unit selector, or null if absent.
 */
QComboBox *MainWindowFixture::durationUnitBox () noexcept
{ return MainWindowUITests::durationUnitBox (m_window); }

/**
 * @brief Test-only accessor for the FTP capacity spin box.
 *
 * @return The capacity spin box, or null if absent.
 */
QSpinBox *MainWindowFixture::capacitySpinBox () noexcept
{ return MainWindowUITests::ftpSpinBox (m_window); }

/**
 * @brief Test-only accessor for the capacity label.
 *
 * @return The capacity ("FTP") label, or null if absent.
 */
QLabel *MainWindowFixture::capacityLabel () noexcept
{ return MainWindowUITests::capacityLabel (m_window); }

/**
 * @brief Test-only accessor for the low intensity target spin box.
 *
 * @return The selected interval's low target editor, or null if absent.
 */
QSpinBox *MainWindowFixture::intensityValueLow () noexcept
{ return MainWindowUITests::intensityValueLow (m_window); }

/**
 * @brief Test-only accessor for the high intensity target spin box.
 *
 * @return The selected interval's high target editor, or null if absent.
 */
QSpinBox *MainWindowFixture::intensityValueHigh () noexcept
{ return MainWindowUITests::intensityValueHigh (m_window); }

/**
 * @brief Test-only accessor for the duration value spin box.
 *
 * @return The selected interval's duration editor, or null if absent.
 */
QDoubleSpinBox *MainWindowFixture::durationValue () noexcept
{ return MainWindowUITests::durationValue (m_window); }

/**
 * @brief Test-only accessor for the add-sub-interval button.
 *
 * @return The add button, or null if absent.
 */
QPushButton *MainWindowFixture::addSubIntervalButton () noexcept
{ return MainWindowUITests::addSubIntervalButton (m_window); }

/**
 * @brief Test-only accessor for the sub-interval panel count.
 *
 * @return The number of sub-interval panels stacked in the group.
 */
int MainWindowFixture::subIntervalPanelCount () noexcept
{ return MainWindowUITests::subIntervalPanelCount (m_window); }

/**
 * @brief Test-only accessor for a sub-interval panel's low target input.
 *
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's low target spinbox, or null when no panel exists at
 *         that index.
 */
QSpinBox *MainWindowFixture::subIntervalPanelLow (std::size_t index) noexcept
{ return MainWindowUITests::subIntervalPanelLow (m_window, index); }

/**
 * @brief Test-only accessor for a sub-interval panel's high target input.
 *
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's high target spinbox, or null when no panel exists at
 *         that index.
 */
QSpinBox *MainWindowFixture::subIntervalPanelHigh (std::size_t index) noexcept
{ return MainWindowUITests::subIntervalPanelHigh (m_window, index); }

/**
 * @brief Test-only accessor for a sub-interval panel's duration spin box.
 *
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's duration editor, or null when no panel exists at
 *         that index.
 */
QDoubleSpinBox *
MainWindowFixture::subIntervalPanelDuration (std::size_t index) noexcept
{ return MainWindowUITests::subIntervalPanelDuration (m_window, index); }

/**
 * @brief Test-only accessor for a sub-interval panel's remove button.
 *
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's remove button, or null when no panel exists at
 *         that index.
 */
QPushButton *
MainWindowFixture::subIntervalPanelRemoveButton (std::size_t index) noexcept
{ return MainWindowUITests::subIntervalPanelRemoveButton (m_window, index); }

/**
 * @brief Test-only accessor for a sub-interval panel's frame.
 *
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's QFrame, or null when no panel exists at that index.
 */
QFrame *MainWindowFixture::subIntervalPanelFrame (std::size_t index) noexcept
{ return MainWindowUITests::subIntervalPanelFrame (m_window, index); }

/**
 * @brief Test-only accessor for the sub-interval panel container.
 *
 * @return The container the sub-interval panels are stacked in, or null if
 *         absent.
 */
QWidget *MainWindowFixture::subIntervalPanelContainer () noexcept
{ return MainWindowUITests::subIntervalPanelContainer (m_window); }

/**
 * @brief Test-only accessor for the interval panel's scroll area.
 *
 * @return The scroll area hosting the interval panel, or null if absent.
 */
QScrollArea *MainWindowFixture::intervalPanelScrollArea () noexcept
{ return MainWindowUITests::intervalPanelScrollArea (m_window); }

/**
 * @brief Test-only accessor for the repeat group's add button.
 *
 * @return The prototype frame's add button, or null if absent.
 */
QPushButton *MainWindowFixture::addRepeatButton () noexcept
{ return MainWindowUITests::addRepeatButton (m_window); }

/**
 * @brief Test-only accessor for the repeat panel count.
 *
 * @return The number of repeat panels stacked in the repeat group.
 */
int MainWindowFixture::repeatPanelCount () noexcept
{ return MainWindowUITests::repeatPanelCount (m_window); }

/**
 * @brief Test-only accessor for a repeat panel's begin-boundary combo box.
 *
 * @param index The repeat's index within the selected interval's repeats.
 * @return The begin-boundary selector, or null if no panel exists at that
 *         index.
 */
QComboBox *MainWindowFixture::repeatPanelBegin (std::size_t index) noexcept
{ return MainWindowUITests::repeatPanelBegin (m_window, index); }

/**
 * @brief Test-only accessor for a repeat panel's end-boundary combo box.
 *
 * @param index The repeat's index within the selected interval's repeats.
 * @return The end-boundary selector, or null if no panel exists at that
 *         index.
 */
QComboBox *MainWindowFixture::repeatPanelEnd (std::size_t index) noexcept
{ return MainWindowUITests::repeatPanelEnd (m_window, index); }

/**
 * @brief Test-only accessor for a repeat panel's times spin box.
 *
 * @param index The repeat's index within the selected interval's repeats.
 * @return The times editor, or null if no panel exists at that index.
 */
QSpinBox *MainWindowFixture::repeatPanelTimes (std::size_t index) noexcept
{ return MainWindowUITests::repeatPanelTimes (m_window, index); }

/**
 * @brief Test-only accessor for a repeat panel's remove button.
 *
 * @param index The repeat's index within the selected interval's repeats.
 * @return The remove button, or null if no panel exists at that index.
 */
QPushButton *
MainWindowFixture::repeatPanelRemoveButton (std::size_t index) noexcept
{ return MainWindowUITests::repeatPanelRemoveButton (m_window, index); }

/**
 * @brief Test-only accessor for a repeat panel's frame.
 *
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's frame, or null if no panel exists at that index.
 */
QFrame *MainWindowFixture::repeatPanelFrame (std::size_t index) noexcept
{ return MainWindowUITests::repeatPanelFrame (m_window, index); }

/**
 * @brief Test-only accessor for the repeat panel container.
 *
 * @return The container the repeat panels are stacked in, or null if absent.
 */
QWidget *MainWindowFixture::repeatPanelContainer () noexcept
{ return MainWindowUITests::repeatPanelContainer (m_window); }

/**
 * @brief Test-only accessor for the remove-interval action.
 *
 * @return The remove-interval action, or null if absent.
 */
QAction *MainWindowFixture::removeIntervalAction () noexcept
{ return MainWindowUITests::removeIntervalAction (m_window); }

/**
 * @brief Test-only accessor for the workout name edit.
 *
 * @return The name line edit, or null if absent.
 */
QLineEdit *MainWindowFixture::workoutNameEdit () noexcept
{ return MainWindowUITests::workoutNameEdit (m_window); }

/**
 * @brief Test-only accessor for the workout notes editor.
 *
 * @return The notes plain-text editor, or null if absent.
 */
QPlainTextEdit *MainWindowFixture::workoutNotesEdit () noexcept
{ return MainWindowUITests::workoutNotesEdit (m_window); }

/**
 * @brief Test-only accessor for the statistics duration label.
 *
 * @return The duration statistic label, or null if absent.
 */
QLabel *MainWindowFixture::statDurationLabel () noexcept
{ return MainWindowUITests::statDurationLabel (m_window); }

/**
 * @brief Test-only accessor for the statistics Bike Stress Score label.
 *
 * @return The Bike Stress Score statistic label, or null if absent.
 */
QLabel *MainWindowFixture::statBikeStressScoreLabel () noexcept
{ return MainWindowUITests::statBikeStressScoreLabel (m_window); }

/**
 * @brief Test-only accessor for the statistics Bike Intensity label.
 *
 * @return The Bike Intensity statistic label, or null if absent.
 */
QLabel *MainWindowFixture::statBikeIntensityLabel () noexcept
{ return MainWindowUITests::statBikeIntensityLabel (m_window); }

/**
 * @brief Test-only accessor for the New action.
 *
 * @return The action named "newAction", or null if absent.
 */
QAction *MainWindowFixture::newAction () noexcept
{ return m_window.findChild<QAction *> ("newAction"); }

/**
 * @brief Test-only accessor for the Add Interval action.
 *
 * @return The action named "addIntervalAction", or null if absent.
 */
QAction *MainWindowFixture::addIntervalAction () noexcept
{ return m_window.findChild<QAction *> ("addIntervalAction"); }

/**
 * @brief Test-only accessor for the Open action.
 *
 * @return The action named "openAction", or null if absent.
 */
QAction *MainWindowFixture::openAction () noexcept
{ return m_window.findChild<QAction *> ("openAction"); }

/**
 * @brief Test-only accessor for the Save action.
 *
 * @return The action named "saveAction", or null if absent.
 */
QAction *MainWindowFixture::saveAction () noexcept
{ return m_window.findChild<QAction *> ("saveAction"); }

/**
 * @brief Test-only accessor for the Save As action.
 *
 * @return The action named "saveAsAction", or null if absent.
 */
QAction *MainWindowFixture::saveAsAction () noexcept
{ return m_window.findChild<QAction *> ("saveAsAction"); }

/**
 * @brief Loads a workout into the fixture window.
 *
 * @param workout The workout to load; moved into the window.
 * @return The load result: success, or the library's error reason.
 */
Workouts::voidReturn MainWindowFixture::loadWorkout (Workouts::Workout workout)
{ return MainWindowUITests::loadWorkout (m_window, std::move (workout)); }

/**
 * @brief Injects the file-dialog result of an Open action.
 *
 * @param selectedFile The path the open dialog would have returned, or
 *        std::nullopt when the user cancelled.
 * @post The window's open flow runs with the given selection.
 */
void MainWindowFixture::openFile (const std::optional<QString> &selectedFile)
{ MainWindowUITests::openFile (m_window, selectedFile); }

/**
 * @brief Injects the file-dialog result of a Save As action.
 *
 * @param selectedFile The finalized target the save dialog would have
 *        returned, or std::nullopt when the user cancelled.
 * @post The window's save-as flow runs with the given selection.
 */
void MainWindowFixture::saveFileAs (
    const std::optional<std::filesystem::path> &selectedFile)
{ MainWindowUITests::saveFileAs (m_window, selectedFile); }

/**
 * @brief Drives the save dialog's decision logic without a dialog.
 *
 * @param file The target the save dialog would have returned.
 * @param format The format the dialog's selected filter offers.
 * @return The finalized target, or nullopt when the injected overwrite
 *         prompt declines.
 */
std::optional<std::filesystem::path>
MainWindowFixture::finalizeSaveTarget (const std::filesystem::path &file,
                                       SaveFileFormat format)
{ return MainWindowUITests::finalizeSaveTarget (m_window, file, format); }

/**
 * @brief Triggers the window's save flow.
 *
 * @post The window saves through its injected save path (sandboxed inside the
 *       fixture).
 */
void MainWindowFixture::save () { MainWindowUITests::saveFile (m_window); }

/**
 * @brief Test-only accessor for the window's current file name.
 *
 * @return The file name the window is working on, empty when unsaved.
 */
QString MainWindowFixture::fileName () const
{ return MainWindowUITests::fileName (m_window); }

/**
 * @brief Test-only accessor for the intensity basis of the selection.
 *
 * @return The current intensity basis (absolute, relative, or zone).
 */
IntensityBasis MainWindowFixture::intensityBasis () const
{ return MainWindowUITests::intensityBasis (m_window); }

/**
 * @brief Test-only accessor for the save dialog's name filter.
 *
 * @return The filter string the save dialog builds for the current workout.
 */
QString MainWindowFixture::saveFileFilter () const noexcept
{ return MainWindowUITests::saveFileFilter (m_window); }

/**
 * @brief Test-only accessor for the differing-targets flag.
 *
 * @return true while the window's low and high target spinboxes hold
 *         different values.
 */
bool MainWindowFixture::intensityTargetsDiffer () const noexcept
{ return MainWindowUITests::intensityTargetsDiffer (m_window); }

/**
 * @brief Injects the answer of the low/high save question.
 *
 * @param prompt The replacement for the modal question; the guard calls it
 *        instead of opening the dialog.
 */
void MainWindowFixture::setLowHighChoicePrompt (
    std::function<LowHighSaveChoice ()> prompt)
{ MainWindowUITests::setLowHighChoicePrompt (m_window, std::move (prompt)); }

/**
 * @brief Injects the answer of the overwrite question.
 *
 * @param prompt The replacement for the modal question; the save target
 *        finalization calls it instead of opening the dialog.
 */
void MainWindowFixture::setOverwritePrompt (
    std::function<bool (const std::filesystem::path &)> prompt)
{ MainWindowUITests::setOverwritePrompt (m_window, std::move (prompt)); }

/**
 * @brief Selects the tree row for the given model index.
 *
 * @param index The model index to select; must be valid for the tree's model.
 * @return true when the index is valid and the tree has a selection model and
 *         the row is now selected, false otherwise.
 */
bool MainWindowFixture::selectRow (const QModelIndex &index)
{
  if (!index.isValid () || treeView () == nullptr
      || treeView ()->selectionModel () == nullptr)
    {
      return false;
    }
  treeView ()->selectionModel ()->select (
      index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
  return true;
}

/**
 * @brief Selects the tree row of the interval at the given path.
 *
 * @param path The 0-based row path from the workout root down to the interval;
 *        every row must exist. An empty path selects nothing.
 * @return true when the path resolves to an existing interval and its row is
 *         now selected, false when the path is empty, the workout or model is
 *         missing, or any row is out of range.
 */
bool MainWindowFixture::selectInterval (const std::vector<std::size_t> &path)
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

/**
 * @brief Selects the tree row of a repeat under the interval at the path.
 *
 * @param path The 0-based row path from the workout root down to the owning
 *        interval; every row must exist.
 * @param repeatIndex The repeat's 0-based index within the owning interval's
 *        repeats; the tree row carrying that index is selected.
 * @return true when the interval and its repeat row resolve and the row is now
 *         selected, false when the path is empty, the workout or model is
 *         missing, any interval row is out of range, or no repeat row carries
 *         @p repeatIndex.
 */
bool MainWindowFixture::selectRepeatNode (const std::vector<std::size_t> &path,
                                          std::size_t repeatIndex)
{
  if (path.empty () || workout () == nullptr || treeModel () == nullptr)
    {
      return false;
    }
  if (!workout ()->intervalAt (path))
    {
      return false;
    }

  // Walk to the interval row exactly like selectInterval does.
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

  // The repeat rows are children of the interval row; find the one carrying
  // the requested repeat index.
  auto *item{ treeModel ()->itemFromIndex (index) };
  if (item == nullptr)
    {
      return false;
    }
  for (int row{ 0 }; row < item->rowCount (); ++row)
    {
      auto *child{ item->child (row) };
      if (WorkoutModel::nodeType (child) == NodeType::RepeatType
          && WorkoutModel::repeatIndexOf (child) == repeatIndex)
        {
          return selectRow (treeModel ()->indexFromItem (child));
        }
    }
  return false;
}

/**
 * @brief Selects the given intensity unit in the unit combo box.
 *
 * @param unit The intensity unit the combo box must offer.
 * @return true when the unit's entry exists and is now selected, false when
 *         the box is missing or holds no such entry.
 */
bool MainWindowFixture::selectIntensityUnit (Workouts::IntensityUnit unit)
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

/**
 * @brief Selects the duration unit in the unit combo box.
 *
 * @param inMinutes true for minutes, false for seconds.
 * @return true when that unit's entry exists and is now selected, false when
 *         the box is missing or holds no such entry.
 */
bool MainWindowFixture::selectDurationUnit (bool inMinutes)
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

/**
 * @brief Test-only accessor for the interval at the given path.
 *
 * @param path The 0-based row path from the workout root down.
 * @return Pointer to the interval, or null when no workout is loaded or the
 *         path does not resolve.
 */
const Workouts::Interval *
MainWindowFixture::interval (const std::vector<std::size_t> &path) const
{
  if (workout () == nullptr)
    {
      return nullptr;
    }
  const auto result{ workout ()->intervalAt (path) };
  return result ? result.value () : nullptr;
}

/**
 * @brief Test-only accessor for the current tree selection path.
 *
 * @return The 0-based row path of the selected node, empty when nothing is
 *         selected.
 */
std::vector<std::size_t> MainWindowFixture::selectedPath () const
{ return MainWindowUITests::selectedPath (m_window); }

/**
 * @brief Test-only accessor for the current selection's node type.
 *
 * @return The node type of the selected tree row.
 */
NodeType MainWindowFixture::selectedNodeType () const
{ return MainWindowUITests::selectedNodeType (m_window); }

/**
 * @brief Switches the workout type while a responder handles the confirmation
 *        dialog.
 *
 * @param button The dialog button the responder clicks (e.g. Yes to switch).
 * @return The dialog interaction result: whether the dialog appeared, the
 *         button was clicked, and any failure.
 */
ModalDialogResult
MainWindowFixture::switchWorkoutType (QDialogButtonBox::StandardButton button)
{
  return withModalDialogResponder (
      button, [this] { workoutTypeBox ()->setCurrentIndex (1); });
}

/**
 * @brief Triggers the New action while a responder handles its confirmation
 *        dialog (if one appears).
 *
 * @param button The dialog button the responder clicks.
 * @return The dialog interaction result, with the dialog's text when one
 *         appeared.
 */
ModalDialogResult
MainWindowFixture::startNewWorkout (QDialogButtonBox::StandardButton button)
{
  return withModalDialogResponder (button,
                                   [this] { newAction ()->trigger (); });
}

/**
 * @brief Test-only accessor for the zone-color label buttons.
 *
 * @return The color buttons, one per power zone, in zone order.
 */
const std::vector<QPushButton *> &
MainWindowFixture::zoneColorButtons () const noexcept
{ return MainWindowUITests::zoneColorButtons (m_window); }

/**
 * @brief Applies a zone color through the window's zone-color flow.
 *
 * @param zoneIndex The 0-based power zone index.
 * @param color The color to apply to that zone.
 * @post The zone's color is updated in the model, the button label, and the
 *       persisted settings.
 */
void MainWindowFixture::applyZoneColor (qsizetype zoneIndex,
                                        const QColor &color)
{ MainWindowUITests::applyZoneColor (m_window, zoneIndex, color); }

/**
 * @brief Test-only accessor for a zone's current color.
 *
 * @param zoneIndex The 0-based power zone index.
 * @return The zone's current color.
 */
QColor MainWindowFixture::zoneColor (qsizetype zoneIndex) const noexcept
{ return MainWindowUITests::zoneColor (m_window, zoneIndex); }