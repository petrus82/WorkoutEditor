module mainwindow;

import std;
import Qt;
import workoutlib;
import workoutmodel;
import workoutcommon;
import workoutview;
import color;
import settings;
import qobjectptr;

using namespace Qt::StringLiterals;
using namespace QColorConstants;
using namespace Colors;

/**
 * @brief Test-only observability accessor: the window's workout (const).
 *
 * @param window The window to observe.
 * @return The workout the window currently holds; never null.
 */
const Workouts::Workout *
MainWindowUITests::workout (const MainWindowUI &window)
{ return window.m_workout.get (); }

/**
 * @brief Test-only observability accessor: the window's workout (mutable).
 *
 * @param window The window to observe.
 * @return Mutable access to the workout the window currently holds; never
 *         null.
 */
Workouts::Workout *MainWindowUITests::workout (MainWindowUI &window)
{ return window.m_workout.get (); }

/**
 * @brief Test-only adoption hook: feeds an in-memory workout through the
 *        same validated adoption path as file open.
 *
 * @param window The window that adopts the workout.
 * @param workout The workout to adopt; moved into the window.
 * @return Success, or the power-zone validation error; on success the
 *         window's selections, file association, controls, model and view
 *         follow the adopted workout.
 */
Workouts::voidReturn MainWindowUITests::loadWorkout (MainWindowUI &window,
                                                     Workouts::Workout workout)
{
  return window.adoptWorkout (
      std::make_unique<Workouts::Workout> (std::move (workout)), QString{});
}

/**
 * @brief Test-only observability accessor: the workout tree view.
 *
 * @param window The window to observe.
 * @return The tree view widget; assigned during construction.
 */
QTreeView *MainWindowUITests::treeView (MainWindowUI &window)
{ return window.m_treeView; }

/**
 * @brief Test-only observability accessor: the tree model behind it.
 *
 * @param window The window to observe.
 * @return The workout tree model; assigned during construction.
 */
WorkoutModel *MainWindowUITests::treeModel (MainWindowUI &window)
{ return window.m_workoutTreeModel; }

/**
 * @brief Test-only observability accessor: the workout plot view.
 *
 * @param window The window to observe.
 * @return The plot view widget; assigned during construction.
 */
WorkoutView *MainWindowUITests::workoutView (MainWindowUI &window)
{ return window.m_workoutView; }

/**
 * @brief Test-only observability accessor: the right-panel stack.
 *
 * @param window The window to observe.
 * @return The stacked widget holding the welcome, workout and interval
 *         panels; assigned during construction.
 */
QStackedWidget *MainWindowUITests::panelStack (MainWindowUI &window)
{ return window.m_rightPanelStack; }

/**
 * @brief Test-only observability accessor: the workout name editor.
 *
 * @param window The window to observe.
 * @return The name line edit; assigned during construction.
 */
QLineEdit *MainWindowUITests::workoutNameEdit (MainWindowUI &window)
{ return window.m_workoutNameEdit; }

/**
 * @brief Test-only observability accessor: the workout notes editor.
 *
 * @param window The window to observe.
 * @return The notes plain-text edit; assigned during construction.
 */
QPlainTextEdit *MainWindowUITests::workoutNotesEdit (MainWindowUI &window)
{ return window.m_workoutNotesEdit; }

/**
 * @brief Test-only observability accessor: the total duration label.
 *
 * @param window The window to observe.
 * @return The statistics duration label; assigned during construction.
 */
QLabel *MainWindowUITests::statDurationLabel (MainWindowUI &window)
{ return window.m_statDurationLabel; }

/**
 * @brief Test-only observability accessor: the Bike Stress Score statistics
 * label.
 *
 * @param window The window to observe.
 * @return The Bike Stress Score statistics label; assigned during
 * construction.
 */
QLabel *MainWindowUITests::statBikeStressScoreLabel (MainWindowUI &window)
{ return window.m_statBikeStressScoreLabel; }

/**
 * @brief Test-only observability accessor: the Bike Intensity label.
 *
 * @param window The window to observe.
 * @return The Bike Intensity statistics label; assigned during
 *         construction.
 */
QLabel *MainWindowUITests::statBikeIntensityLabel (MainWindowUI &window)
{ return window.m_statBikeIntensityLabel; }

/**
 * @brief Test-only accessor: the panel stack index of the workout panel.
 *
 * @return The stack index selecting the workout properties panel.
 */
int MainWindowUITests::workoutPanelIndex ()
{ return MainWindowUI::workoutPanelIndex; }

/**
 * @brief Test-only observability accessor: the intensity-basis combo.
 *
 * @param window The window to observe.
 * @return The workout type combo box; assigned during construction.
 */
QComboBox *MainWindowUITests::workoutTypeBox (MainWindowUI &window)
{ return window.m_workoutTypeBox; }

/**
 * @brief Test-only observability accessor: the capacity label.
 *
 * @param window The window to observe.
 * @return The label beside the capacity spinbox ("FTP: " or "Max HR: ");
 *         assigned during construction.
 */
QLabel *MainWindowUITests::capacityLabel (MainWindowUI &window)
{ return window.m_capacityLabel; }

/**
 * @brief Test-only observability accessor: the capacity spinbox.
 *
 * @param window The window to observe.
 * @return The FTP / max heart rate spinbox; assigned during construction.
 */
QSpinBox *MainWindowUITests::ftpSpinBox (MainWindowUI &window)
{ return window.m_ftpSpinBox; }

/**
 * @brief Test-only observability accessor: the intensity unit combo.
 *
 * @param window The window to observe.
 * @return The intensity unit combo box; assigned during construction.
 */
QComboBox *MainWindowUITests::intensityUnitBox (MainWindowUI &window)
{ return window.m_intensityUnitBox; }

/**
 * @brief Test-only observability accessor: the duration unit combo.
 *
 * @param window The window to observe.
 * @return The duration unit combo box; assigned during construction.
 */
QComboBox *MainWindowUITests::durationUnitBox (MainWindowUI &window)
{ return window.m_durationUnitBox; }

/**
 * @brief Test-only observability accessor: the low intensity target spinbox.
 *
 * @param window The window to observe.
 * @return The interval panel's low target spinbox; assigned during
 *         construction.
 */
QSpinBox *MainWindowUITests::intensityValueLow (MainWindowUI &window)
{ return window.m_intensityValueLow; }

/**
 * @brief Test-only observability accessor: the high intensity target spinbox.
 *
 * @param window The window to observe.
 * @return The interval panel's high target spinbox; assigned during
 *         construction.
 */
QSpinBox *MainWindowUITests::intensityValueHigh (MainWindowUI &window)
{ return window.m_intensityValueHigh; }

/**
 * @brief Test-only observability accessor: the differing-targets flag.
 *
 * @param window The window to observe.
 * @return true while the window's low and high target spinboxes hold
 *         different values.
 */
bool MainWindowUITests::intensityTargetsDiffer (const MainWindowUI &window)
{ return window.m_intensityTargetsDiffer; }

/**
 * @brief Test-only observability accessor: the interval duration spinbox.
 *
 * @param window The window to observe.
 * @return The interval panel's duration spinbox; assigned during
 *         construction.
 */
QDoubleSpinBox *MainWindowUITests::durationValue (MainWindowUI &window)
{ return window.m_durationValue; }

/**
 * @brief Test-only observability accessor: the sub-interval add button.
 *
 * @param window The window to observe.
 * @return The sub-interval group's Add button; assigned during construction.
 */
QPushButton *MainWindowUITests::addSubIntervalButton (MainWindowUI &window)
{ return window.m_addSubIntervalButton; }

/**
 * @brief Test-only observability accessor: the sub-interval panel count.
 *
 * @param window The window to observe.
 * @return The number of sub-interval panels stacked in the group.
 */
int MainWindowUITests::subIntervalPanelCount (MainWindowUI &window)
{ return static_cast<int> (window.m_subIntervalPanels.size ()); }

/**
 * @brief Test-only observability accessor: a sub-interval panel's low input.
 *
 * @param window The window to observe.
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's low target spinbox, or nullptr when no panel exists at
 *         @p index.
 */
QSpinBox *MainWindowUITests::subIntervalPanelLow (MainWindowUI &window,
                                                  std::size_t index)
{
  return index < window.m_subIntervalPanels.size ()
             ? window.m_subIntervalPanels.at (index).low
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a sub-interval panel's high input.
 *
 * @param window The window to observe.
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's high target spinbox, or nullptr when no panel exists at
 *         @p index.
 */
QSpinBox *MainWindowUITests::subIntervalPanelHigh (MainWindowUI &window,
                                                   std::size_t index)
{
  return index < window.m_subIntervalPanels.size ()
             ? window.m_subIntervalPanels.at (index).high
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a sub-interval panel's duration
 *        input.
 *
 * @param window The window to observe.
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's duration spinbox, or nullptr when no panel exists at
 *         @p index.
 */
QDoubleSpinBox *
MainWindowUITests::subIntervalPanelDuration (MainWindowUI &window,
                                             std::size_t index)
{
  return index < window.m_subIntervalPanels.size ()
             ? window.m_subIntervalPanels.at (index).duration
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a sub-interval panel's remove
 *        button.
 *
 * @param window The window to observe.
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's remove button, or nullptr when no panel exists at
 *         @p index.
 */
QPushButton *
MainWindowUITests::subIntervalPanelRemoveButton (MainWindowUI &window,
                                                 std::size_t index)
{
  return index < window.m_subIntervalPanels.size ()
             ? window.m_subIntervalPanels.at (index).remove
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a sub-interval panel's frame.
 *
 * @param window The window to observe.
 * @param index The sub-interval's index within the selected interval's
 *        sub-intervals.
 * @return The panel's QFrame, or nullptr when no panel exists at @p index.
 */
QFrame *MainWindowUITests::subIntervalPanelFrame (MainWindowUI &window,
                                                  std::size_t index)
{
  return index < window.m_subIntervalPanels.size ()
             ? window.m_subIntervalPanels.at (index).frame
             : nullptr;
}

/**
 * @brief Test-only observability accessor: the sub-interval panel container.
 *
 * @param window The window to observe.
 * @return The container the sub-interval panels are stacked in; assigned
 *         during construction.
 */
QWidget *MainWindowUITests::subIntervalPanelContainer (MainWindowUI &window)
{ return window.m_subIntervalPanelContainer; }

/**
 * @brief Test-only observability accessor: the interval panel's scroll area.
 *
 * @param window The window to observe.
 * @return The scroll area hosting the interval panel; assigned during
 *         construction.
 */
QScrollArea *MainWindowUITests::intervalPanelScrollArea (MainWindowUI &window)
{ return window.m_intervalPanelScrollArea; }

/**
 * @brief Test-only observability accessor: the repeat group's Add button.
 *
 * @param window The window to observe.
 * @return The prototype frame's Add button; assigned during construction.
 */
QPushButton *MainWindowUITests::addRepeatButton (MainWindowUI &window)
{ return window.m_addRepeatButton; }

/**
 * @brief Test-only observability accessor: the repeat panel count.
 *
 * @param window The window to observe.
 * @return The number of repeat panels stacked in the repeat group.
 */
int MainWindowUITests::repeatPanelCount (MainWindowUI &window)
{ return static_cast<int> (window.m_repeatPanels.size ()); }

/**
 * @brief Test-only observability accessor: a repeat panel's begin combo.
 *
 * @param window The window to observe.
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's begin-boundary combo, or nullptr when no panel exists at
 *         @p index.
 */
QComboBox *MainWindowUITests::repeatPanelBegin (MainWindowUI &window,
                                                std::size_t index)
{
  return index < window.m_repeatPanels.size ()
             ? window.m_repeatPanels.at (index).begin
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a repeat panel's end combo.
 *
 * @param window The window to observe.
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's end-boundary combo, or nullptr when no panel exists at
 *         @p index.
 */
QComboBox *MainWindowUITests::repeatPanelEnd (MainWindowUI &window,
                                              std::size_t index)
{
  return index < window.m_repeatPanels.size ()
             ? window.m_repeatPanels.at (index).end
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a repeat panel's times spinbox.
 *
 * @param window The window to observe.
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's times spinbox, or nullptr when no panel exists at
 *         @p index.
 */
QSpinBox *MainWindowUITests::repeatPanelTimes (MainWindowUI &window,
                                               std::size_t index)
{
  return index < window.m_repeatPanels.size ()
             ? window.m_repeatPanels.at (index).times
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a repeat panel's remove button.
 *
 * @param window The window to observe.
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's remove button, or nullptr when no panel exists at
 *         @p index.
 */
QPushButton *MainWindowUITests::repeatPanelRemoveButton (MainWindowUI &window,
                                                         std::size_t index)
{
  return index < window.m_repeatPanels.size ()
             ? window.m_repeatPanels.at (index).remove
             : nullptr;
}

/**
 * @brief Test-only observability accessor: a repeat panel's frame.
 *
 * @param window The window to observe.
 * @param index The repeat's index within the selected interval's repeats.
 * @return The panel's QFrame, or nullptr when no panel exists at @p index.
 */
QFrame *MainWindowUITests::repeatPanelFrame (MainWindowUI &window,
                                             std::size_t index)
{
  return index < window.m_repeatPanels.size ()
             ? window.m_repeatPanels.at (index).frame
             : nullptr;
}

/**
 * @brief Test-only observability accessor: the repeat panel container.
 *
 * @param window The window to observe.
 * @return The container the repeat panels are stacked in; assigned during
 *         construction.
 */
QWidget *MainWindowUITests::repeatPanelContainer (MainWindowUI &window)
{ return window.m_repeatPanelContainer; }

/**
 * @brief Test-only observability accessor: the top-level remove action.
 *
 * @param window The window to observe.
 * @return The toolbar's Remove Interval action; assigned during construction.
 */
QAction *MainWindowUITests::removeIntervalAction (MainWindowUI &window)
{ return window.m_removeIntervalAction; }

/**
 * @brief Test-only observability accessor: the raw selection path.
 *
 * @param window The window to observe.
 * @return The window's interval index path (top-level index followed by
 *         sub-interval indices); empty when nothing is selected.
 */
std::vector<std::size_t>
MainWindowUITests::selectedPath (const MainWindowUI &window)
{ return window.m_selectedPath; }

/**
 * @brief Test-only observability accessor: the selected node kind.
 *
 * @param window The window to observe.
 * @return The kind of the selected tree row; the workout root when nothing
 *         is selected.
 */
NodeType MainWindowUITests::selectedNodeType (const MainWindowUI &window)
{ return window.m_selectedNodeType; }

/**
 * @brief Test-only accessor: the panel stack index of the interval panel.
 *
 * @return The stack index selecting the interval properties panel.
 */
int MainWindowUITests::intervalPanelIndex ()
{ return MainWindowUI::intervalPanelIndex; }

/**
 * @brief Test-only injection hook: drives the validated file-open path.
 *
 * @param window The window that opens the file.
 * @param selectedFile The file to open; an empty optional is ignored.
 * @post Shares validation, adoption, and error handling with the production
 *       dialog action.
 */
void MainWindowUITests::openFile (MainWindowUI &window,
                                  const std::optional<QString> &selectedFile)
{ window.openFileSelected (selectedFile); }

/**
 * @brief Test-only injection hook: drives the save-as path.
 *
 * @param window The window that saves the file.
 * @param selectedFile The finalized target file; an empty optional is
 *        ignored.
 * @post Shares the adoption and error handling with the production dialog
 *       action.
 */
void MainWindowUITests::saveFileAs (
    MainWindowUI &window,
    const std::optional<std::filesystem::path> &selectedFile)
{ window.saveFileAsSelected (selectedFile); }

/**
 * @brief Test-only hook: drives the save dialog's decision logic without a
 *        dialog.
 *
 * @param window The window whose decision logic runs.
 * @param file The target the dialog would have returned.
 * @param format The format the dialog's selected filter offers.
 * @return The finalized target, or nullopt when the injected overwrite
 *         prompt declines.
 */
std::optional<std::filesystem::path>
MainWindowUITests::finalizeSaveTarget (MainWindowUI &window,
                                       const std::filesystem::path &file,
                                       SaveFileFormat format)
{ return window.finalizeSaveTarget (file, format); }

/**
 * @brief Test-only injection hook: replaces the overwrite question.
 *
 * @param window The window whose prompt is rewired.
 * @param prompt The fixed answer the save target finalization receives
 *        instead of opening the modal question dialog.
 */
void MainWindowUITests::setOverwritePrompt (
    MainWindowUI &window,
    std::function<bool (const std::filesystem::path &)> prompt)
{ window.m_overwritePrompt = std::move (prompt); }

/**
 * @brief Test-only injection hook: drives the save path.
 *
 * @param window The window that saves.
 * @post Without a file association the save-as path runs instead.
 */
void MainWindowUITests::saveFile (MainWindowUI &window) { window.saveFile (); }

/**
 * @brief Test-only observability accessor: the current file name.
 *
 * @param window The window to observe.
 * @return The file the workout was last opened or saved as; empty when the
 *         workout has no file association.
 */
QString MainWindowUITests::fileName (const MainWindowUI &window)
{ return window.m_fileName; }

/**
 * @brief Test-only accessor: the name filter the save dialog builds for the
 *        current workout.
 *
 * @param window The window whose workout is inspected.
 * @return One entry per allowed save format, joined with Qt's multi-filter
 *         separator.
 */
QString MainWindowUITests::saveFileFilter (const MainWindowUI &window)
{ return window.saveFileFilter (); }

/**
 * @brief Test-only accessor: the compatible-format save filter.
 *
 * @return The FIT/PLAN-only name filter the change-format path offers.
 */
QString MainWindowUITests::compatibleSaveFileFilter ()
{ return MainWindowUI::compatibleSaveFileFilter (); }

/**
 * @brief Test-only injection hook: replaces the low/high save question.
 *
 * @param window The window whose guard is rewired.
 * @param prompt The fixed answer the guard receives instead of opening the
 *        modal question dialog.
 */
void MainWindowUITests::setLowHighChoicePrompt (
    MainWindowUI &window, std::function<LowHighSaveChoice ()> prompt)
{ window.m_lowHighChoicePrompt = std::move (prompt); }

/**
 * @brief Test-only observability accessor: the workout's intensity basis.
 *
 * @param window The window to observe.
 * @return The whole-workout intensity basis currently selected.
 */
IntensityBasis MainWindowUITests::intensityBasis (const MainWindowUI &window)
{ return window.m_intensityBasis; }

/**
 * @brief Test-only hook: validates a workout's power zones through the
 *        window.
 *
 * @param window The window whose validation runs.
 * @param workout The workout to validate.
 * @return Success, or the first out-of-range zone error found (valid zones
 *         are 1-7); sub-intervals at any depth are included.
 */
Workouts::voidReturn
MainWindowUITests::validatePowerZones (MainWindowUI &window,
                                       const Workouts::Workout &workout)
{ return window.validatePowerZones (workout); }

/**
 * @brief Test-only observability accessor: the zone color buttons and their
 *        persisted colors.
 *
 * @param window The window to observe.
 * @return The clickable zone-label color buttons, one per power zone; the
 *         colors they display resolve through the window's zone colors and
 *         persist with them.
 */
const std::vector<QPushButton *> &
MainWindowUITests::zoneColorButtons (const MainWindowUI &window)
{ return window.m_zoneColorButtons; }

/**
 * @brief Test-only hook: applies a zone color without the color dialog.
 *
 * @param window The window whose color changes.
 * @param zoneIndex The 0-based zone row; indices outside the zone button
 *        list are ignored.
 * @param color The color to apply.
 * @post The dialog-free counterpart of the clicked handler: the color is
 *       persisted, the zone's button restyled, and the tree and chart
 *       refreshed, so tests can drive the color change without opening the
 *       color chooser.
 */
void MainWindowUITests::applyZoneColor (MainWindowUI &window,
                                        qsizetype zoneIndex,
                                        const QColor &color)
{ window.applyZoneColor (zoneIndex, color); }

/**
 * @brief Test-only accessor: the color the window's settings resolve for a
 *        zone row.
 *
 * @param window The window whose zone colors are read.
 * @param zoneIndex The 0-based zone row.
 * @return The resolved color for the row's power zone; the default palette
 *         color when nothing valid is stored.
 */
QColor MainWindowUITests::zoneColor (const MainWindowUI &window,
                                     qsizetype zoneIndex)
{
  return window.m_zoneColors.getZoneColor (
      MainWindowUI::zoneOfIndex (zoneIndex));
}
