export module mainwindow;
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
using Workout = std::unique_ptr<Workouts::Workout>;
using namespace Colors;

// File formats the save dialog offers. Mirrors the library's file
// extensions: FIT and PLAN accept every intensity kind, while ERG carries
// absolute watts and MRC carries %FTP values.
export enum class SaveFileFormat : std::uint8_t
{
  Fit,
  Plan,
  Erg,
  Mrc,
};

// The user's answer when a save target cannot store differing low and high
// intensity targets: switch to a compatible format (FIT/PLAN), collapse every
// target to the low value, collapse to the high value, or cancel the save.
export enum class LowHighSaveChoice : std::uint8_t
{
  ChangeFormat,
  UseLow,
  UseHigh,
  Cancel,
};

export class MainWindowUI : public QMainWindow
{
  friend class MainWindowUITests;

public:
  // Defined in the module implementation unit (mainwindow.cpp), like every
  // other member function below; this unit keeps declarations and data only.
  explicit MainWindowUI ();

  void addMenues ();

  // Workout-wide controls in the toolbar: the intensity basis, the capacity
  // spinbox (FTP in power mode, max heart rate in heart-rate mode) and the
  // intensity/duration unit combos. Units are global, not per interval.
  void createToolbarControls ();

  void createLeftPanel ();

  void createCenterPanel ();

  QFrame *initialView ();

  QFrame *workoutPanel ();

  QFrame *intervalPanel ();

  void createRightPanel ();

protected:
  // Persists the window geometry and state when the window closes, so the
  // next start restores the last window settings. The zone colors persist
  // immediately on every change (see applyZoneColor).
  void closeEvent (QCloseEvent *event) override;

private:
  // --- Window settings and zone colors (persisted via m_settings and
  // m_zoneColors) ---

  // Restores the last window geometry and state; without stored settings the
  // window starts maximized as before.
  void restoreWindowState ();

  // The power zone of a zone row: rows are 0-based, PWZ values are 1-based.
  static Workouts::PWZ zoneOfIndex (qsizetype zoneIndex);

  // Opens the color chooser for a zone label. A valid choice is applied and
  // persisted; cancelling leaves the color untouched.
  void onZoneColorClicked (qsizetype zoneIndex);

  // Applies a zone color: persists it, restyles the zone's button, and
  // refreshes the tree and chart, which resolve their colors through the
  // same settings. The dialog-free counterpart of onZoneColorClicked; tests
  // drive it directly.
  void applyZoneColor (qsizetype zoneIndex, const QColor &color);

  // The zone color square as a flat rounded button: keeps the look of the
  // former color QLabel (rounded rectangle, no button frame) while being
  // clickable.
  static void applyZoneColorStyle (QPushButton &button, const QColor &color);

  void openFile ();

  // Updates the window title from the current file association: the
  // application name alone while no file is associated, the application name
  // followed by the file's base name — the filename without its path — once
  // one is. Called wherever m_fileName changes and once during construction.
  void updateWindowTitle ();

  // Injectable counterpart of the dialog-driven open action. Tests and the
  // production action share validation, adoption, and error handling.
  void openFileSelected (const std::optional<QString> &selectedFile);

  Workouts::voidReturn loadWorkout (const std::filesystem::path &file);

  Workouts::voidReturn
  adoptWorkout (std::unique_ptr<Workouts::Workout> openedWorkout,
                QString fileName);

  // Starts a fresh workout. Erasing all existing data is destructive, so
  // the action always confirms first; adopting the initial empty workout
  // clears the intervals, the file association and the selection, and
  // re-syncs the controls to the default units.
  void newWorkoutAction ();

  bool confirmNewWorkout ();

  // Input exists when the workout carries intervals or an open file; the
  // New button is enabled exactly then, so a click always confirms.
  bool hasWorkoutInput () const;

  void updateNewActionState ();

  // The save actions are enabled exactly when unsaved changes exist on top
  // of something to save: metadata edits on an empty workout leave them
  // disabled, since there is nothing worth writing.
  bool hasUnsavedChanges () const;

  void updateSaveActionState ();

  // Records a user data change; the save actions follow immediately.
  void markDirty ();

  // Records a clean state after open, new or a successful save.
  void markClean ();

  void synchronizeWorkoutControls ();

  IntensityBasis basisForWorkout (const Workouts::Workout &workout) const;

  // The intensity kinds a workout carries, sub-intervals at any depth
  // included. Drives the workout-type sync and the save-format limits.
  struct WorkoutIntensities
  {
    bool heartRate{ false };
    bool powerZone{ false };
    bool watts{ false };
    bool percentFtp{ false };
  };

  static WorkoutIntensities
  collectIntensities (const Workouts::Workout &workout);

  static void collectIntervalIntensities (const Workouts::Interval &interval,
                                          WorkoutIntensities &intensities);

  void saveFile ();

  void saveFileAs ();

  // The save dialog offers one filter per format the current workout can be
  // written to. FIT and PLAN carry every intensity kind; ERG stores absolute
  // watts and MRC stores %FTP values, so heart-rate or power-zone content —
  // and workouts mixing both power kinds — are limited to FIT and PLAN.
  std::vector<SaveFileFormat> allowedSaveFormats () const;

  // The dialog's name filter: one entry per allowed format, joined with
  // Qt's multi-filter separator.
  QString saveFileFilter () const;

  static QString saveFormatFilterText (SaveFileFormat format);

  // The name filter restricted to the formats that store a single intensity
  // target: FIT and PLAN always support low/high pairs, ERG and MRC never do.
  static QString compatibleSaveFileFilter ();

  // The formats behind compatibleSaveFileFilter, in display order; the
  // change-format path offers exactly these.
  static std::array<SaveFileFormat, 2> compatibleSaveFileFormats ();

  static QString saveFiltersFor (std::span<const SaveFileFormat> formats);

  // The modal save dialog: one filter entry per offered format, the current
  // file name preselected. The chosen name is completed with the extension
  // of the selected format's entry when it carries none, and replacing an
  // existing file is confirmed through m_overwritePrompt.
  // @return The selected file, or nullopt when the dialog is cancelled, the
  //         selection is empty, or the overwrite is declined.
  std::optional<std::filesystem::path>
  saveFileDialog (std::span<const SaveFileFormat> formats);

  // The dialog-free decision logic behind the save dialog's result: completes
  // an extension-less name with the format's extension and confirms replacing
  // an existing file — only a completed name escapes the dialog's own
  // overwrite confirmation. Tests drive it without a dialog.
  // @return The finalized target, or nullopt when the overwrite is declined.
  std::optional<std::filesystem::path>
  finalizeSaveTarget (const std::filesystem::path &file,
                      SaveFileFormat format) const;

  // The file extension of one save format, e.g. ".fit".
  static std::string_view saveFormatExtension (SaveFileFormat format);

  // The format whose filter entry the dialog currently shows; the dialog
  // builds its filter list from formats, so the selected entry always matches
  // one of them.
  static SaveFileFormat
  selectedSaveFormat (const QFileDialog &dialog,
                      std::span<const SaveFileFormat> formats);

  // Asks the user to confirm replacing an existing save target.
  bool askOverwriteConfirmation (const std::filesystem::path &file);

  void saveFileAsSelected (
      const std::optional<std::filesystem::path> &selectedFile);

  // --- Low/high intensity target save guard ---

  // Tests whether a save target needs the low/high choice: ERG and MRC cannot
  // store differing low and high targets, and only ask when the editor's low
  // and high targets currently differ (m_intensityTargetsDiffer).
  bool needsLowHighChoice (const std::filesystem::path &file) const;

  // Asks the user how to continue when the target cannot store the differing
  // targets: change the file format, save with the low values, save with the
  // high values, or cancel.
  LowHighSaveChoice askLowHighSaveChoice ();

  // Applies the user's choice: ChangeFormat reopens the save dialog limited
  // to FIT/PLAN and hands the result to saveFileAsSelected; UseLow/UseHigh
  // collapse every interval's targets to the chosen level (the in-memory
  // workout is modified) and let the caller proceed with the save; Cancel
  // aborts.
  // @return true when the caller should proceed with saving to the original
  //         target file.
  bool applyLowHighSaveChoice (LowHighSaveChoice choice);

  // Shared guard for the save and save-as paths: resolves the choice when the
  // target needs it, otherwise lets the save proceed.
  bool resolveLowHighSaveChoice (const std::filesystem::path &file);

  // Collapses every interval's (sub-intervals included) differing targets to
  // the chosen level in the in-memory workout, refreshes the views and the
  // panel inputs, and marks the change dirty.
  void collapseIntensityTargets (Workouts::Level level);

  static void collapseIntervalTargets (Workouts::Interval &interval,
                                       Workouts::Level level);

  // --- File validation ---

  Workouts::voidReturn validatePowerZones (const Workouts::Workout &workout);

  Workouts::voidReturn
  validateIntervalZones (const Workouts::Interval &interval);

  // --- Selection handling ---

  void onTreeSelectionChanged ();

  void onViewIntervalSelected (const Workouts::Interval *interval);

  // Makes the given path and node kind the current selection. @p repeatIndex
  // is a repeat row's repeat index, stored for the selection; when it resolves
  // to one of the panel interval's repeats, that repeat's frame is
  // highlighted.
  void selectInterval (std::vector<std::size_t> path, NodeType nodeType,
                       std::optional<std::size_t> repeatIndex = std::nullopt);

  void clearIntervalSelection ();

  void selectItemInTree (QStandardItem *item);

  void selectTopLevelRow (std::size_t row);

  // Fills the interval panel from @p interval. The top-level target spinboxes
  // show the interval's targets; @p highlightSubIndex, when it resolves to one
  // of the interval's sub-intervals, highlights that sub-interval's frame, and
  // @p highlightRepeatIndex, when it resolves to one of the interval's
  // repeats, highlights that repeat's frame.
  void populateIntervalPanel (Workouts::Interval *interval,
                              std::optional<std::size_t> highlightSubIndex
                              = std::nullopt,
                              std::optional<std::size_t> highlightRepeatIndex
                              = std::nullopt);

  // Fills the workout panel from the workout: name, notes and the
  // statistics labels. The guard keeps textChanged from writing the
  // populated values back into the workout.
  void populateWorkoutPanel ();

  // Writes the name edit back to the workout and keeps the tree root row
  // in sync. Runs only for user edits; population is guarded.
  void onWorkoutNameChanged (const QString &name);

  // Writes the notes edit back to the workout. Runs only for user edits;
  // population is guarded.
  void onWorkoutNotesChanged ();

  // Refreshes the statistics labels from the workout. The duration always
  // resolves; Bike Stress Score and Bike Intensity stay placeholders while the
  // library cannot compute them (heart-rate workout, empty workout).
  void updateWorkoutStatistics ();

  // Formats a duration as HH:MM:SS, the format the statistics labels use.
  static QString formatDuration (std::chrono::seconds duration);

  // Rebuilds the sub-interval panels: one editable panel (a QFrame with
  // low/high/duration spinboxes and a remove button) per sub-interval of
  // @p interval, stacked above the group's persistent Add button. A null
  // interval clears the panels. @p highlightSubIndex, when it resolves to one
  // of the sub-intervals, marks that sub-interval's frame as selected.
  void populateSubIntervalPanels (const Workouts::Interval *interval,
                                  std::optional<std::size_t> highlightSubIndex
                                  = std::nullopt);

  // Rebuilds the repeat panels: one editable panel (a QFrame with begin/end
  // boundary combos, a times spinbox and a remove button) per repeat of
  // @p interval, stacked above the group's persistent Add button. A null
  // interval clears the panels. @p highlightRepeatIndex, when it resolves to
  // one of the repeats, marks that repeat's frame as selected.
  void populateRepeatPanels (const Workouts::Interval *interval,
                             std::optional<std::size_t> highlightRepeatIndex
                             = std::nullopt);

  void updateButtonStates ();

  // Writes a repeat panel's begin boundary to that repeat. An anchor above the
  // repeat's end would make the sequence invalid, so such an edit is ignored.
  // @p index is the repeat's index within the panel interval's repeats; @p row
  // is the combo row whose item data carries the anchor.
  void onRepeatPanelBeginChanged (std::size_t index, int row);

  // Writes a repeat panel's end boundary to that repeat. An anchor below the
  // repeat's begin would make the sequence invalid, so such an edit is
  // ignored.
  // @p index is the repeat's index within the panel interval's repeats; @p row
  // is the combo row whose item data carries the anchor.
  void onRepeatPanelEndChanged (std::size_t index, int row);

  // Writes a repeat panel's times to that repeat. The tree row's label follows
  // on the next refresh. @p index is the repeat's index within the panel
  // interval's repeats.
  void onRepeatPanelTimesChanged (std::size_t index, int value);

  // Writes a sub-interval panel's low target to that sub-interval. Raising the
  // low value above the panel's high value raises the high value with it, so
  // the high target never falls below the low one. @p index is the
  // sub-interval's index within the selected interval's sub-intervals.
  void onSubIntervalPanelLowChanged (std::size_t index, int value);

  // Writes a sub-interval panel's high target to that sub-interval. Lowering
  // the high value below the panel's low value lowers the low value with it,
  // so the high target never falls below the low one. @p index is the
  // sub-interval's index within the selected interval's sub-intervals.
  void onSubIntervalPanelHighChanged (std::size_t index, int value);

  // Writes a sub-interval panel's duration to that sub-interval. @p index is
  // the sub-interval's index within the selected interval's sub-intervals.
  void onSubIntervalPanelDurationChanged (std::size_t index, double value);

  // Removes the sub-interval at @p index from the selected interval and
  // rebuilds the sub-interval panels.
  void removeSubIntervalPanelAction (std::size_t index);

  // Selects the combo item carrying the repeat's boundary anchor. An anchor
  // missing from the combos (a sub-interval removed after the repeat was
  // stored) falls back to the parent, which is always offered first.
  static void selectRepeatAnchor (QComboBox &box, std::ptrdiff_t anchor);

  // --- Mutation actions (writes go through the workoutlib public API) ---

  // --- Workout-wide unit and basis handling ---

  // The capacity spinbox binds to FTP in power mode and to the max heart
  // rate in heart-rate mode.
  void onCapacityChanged (int value);

  void onWorkoutTypeChanged ();

  bool confirmWorkoutTypeChange (IntensityBasis basis);

  // Re-points the capacity spinbox (label, suffix, range, value) at the
  // current basis' capacity. The rebound setValue is suppressed via
  // m_rebindingCapacity so it does not write back to the workout.
  void rebindCapacitySpinbox ();

  // Rebuilds the intensity unit combo for the current basis: power units
  // in power mode, heart-rate units only once a max heart rate is set.
  // Signals are blocked so the rebuild does not masquerade as a user unit
  // change (which would convert and write back the fields).
  void populateIntensityUnitBox ();

  void updateIntensitySuffixes ();

  std::optional<Workouts::IntensityUnit> currentIntensityUnit ();

  void onIntensityUnitChanged ();

  // Converts the selected interval's model value into the new unit through
  // the workoutlib getters and writes the converted value back.
  void convertSelectedIntensityToUnit (Workouts::IntensityUnit unit);

  static Workouts::uintReturn
  convertIntensityToUnit (Workouts::Intensity &intensity,
                          Workouts::IntensityUnit unit,
                          Workouts::Level level = Workouts::Level::Low);

  std::optional<Workouts::Interval *> selectedInterval ();

  // The interval the interval panel is bound to: the top-level interval for
  // an interval row (a selected sub-interval shows its parent's values), the
  // owning interval for a repeat row. nullopt without a resolvable selection.
  std::optional<Workouts::Interval *> selectedPanelInterval ();

  // The path of the interval the interval panel is bound to; the
  // sub-interval panels belong to it. Empty without a resolvable selection.
  std::vector<std::size_t> selectedPanelPath ();

  // Re-establishes the selection after a sub-interval add or remove: the
  // previous row when it still resolves, otherwise the top-level interval's
  // row (the previous path may have been the removed sub-interval).
  void restoreSelectionAfterSubChange (std::vector<std::size_t> previousPath);

  // Writes the low target spinbox to the selected interval. Raising the low
  // value above the high spinbox raises the high value with it, so the high
  // target never falls below the low one; the differing-targets flag follows
  // the two spinbox values.
  void onIntensityLowChanged (int value);

  // Writes the high target spinbox to the selected interval. Lowering the
  // high value below the low spinbox lowers the low value with it, so the
  // high target never falls below the low one; the differing-targets flag
  // follows the two spinbox values.
  void onIntensityHighChanged (int value);

  // Duration is display-only: the model always stores seconds. Switching
  // the unit converts the shown values (45 s <-> 0.75 min).
  void onDurationUnitChanged ();

  // The duration unit combo stores 0 for seconds and 1 for minutes; the
  // item index of the minutes entry.
  static constexpr int minutesDurationUnitIndex{ 1 };

  bool durationInMinutes () const;

  // The panel's duration inputs default to 60 s, displayed in the current
  // unit (1.00 min with the default minutes unit).
  double defaultDurationValue () const;

  static void configureDurationSpinbox (QDoubleSpinBox &spinbox,
                                        bool inMinutes);

  void onDurationChanged (double value);

  void addTopLevelIntervalAction ();

  void removeTopLevelIntervalAction ();

  // Appends a sub-interval with the default targets (the standard intensity in
  // the current unit) and the default duration to the selected interval, then
  // rebuilds the sub-interval panels so its editable panel appears.
  void addSubIntervalAction ();

  // Appends the default repeat (parent..parent at the default times) to the
  // panel interval, then rebuilds the repeat panels so its editable panel
  // appears.
  void addRepeatAction ();

  // Removes the repeat at @p index from the panel interval and rebuilds the
  // repeat panels.
  void removeRepeatPanelAction (std::size_t index);

  void refreshModelAndView ();

  // Reloads the tree model and the plot from the workout while preserving the
  // current selection: the tree-selection signal is blocked across the reload
  // and the selected row (an interval row or a repeat row) is restored
  // silently, so the interval panel is not repopulated (and its sub-interval
  // and repeat panels not rebuilt) by the refresh. Used by the panel edits,
  // which must not tear down the panel being edited.
  void refreshModelAndViewPreservingSelection ();

private:
  const QString frameStyleSheet = QStringLiteral (R"(
          #workoutPropertiesPanel {
              background-color: palette(window);
          }

          QLabel#panelTitle {
              font-size: 14pt;
              font-weight: 600;
              padding-bottom: 2px;
          }

          QGroupBox {
              font-weight: 600;
              border: 1px solid palette(mid);
              border-radius: 6px;
              margin-top: 10px;
              padding-top: 8px;
          }

          QGroupBox::title {
              subcontrol-origin: margin;
              subcontrol-position: top left;
              left: 10px;
              padding: 0 4px;
          }

          QLineEdit {
              min-height: 26px;
              padding: 2px 6px;
              border: 1px solid palette(mid);
              border-radius: 4px;
          }

          QLineEdit:focus {
              border: 1px solid palette(highlight);
          }

          QFrame#subIntervalPanelFrame {
              background-color: palette(midlight);
              border: 1px solid palette(mid);
              border-radius: 6px;
          }

          QFrame#subIntervalPanelFrame[selected="true"] {
              border: 1px solid palette(highlight);
          }

          QFrame#repeatPanelFrame {
              background-color: palette(midlight);
              border: 1px solid palette(mid);
              border-radius: 6px;
          }

          QFrame#repeatPanelFrame[selected="true"] {
              border: 1px solid palette(highlight);
          }
      )");
  static constexpr QMargins layoutMargin{ 16, 12, 16, 16 };
  // Margins shared by the property-panel group boxes.
  static constexpr QMargins groupBoxMargins{ 12, 20, 20, 12 };
  static const constexpr int minimumFrameWidth{ 270 };
  static const constexpr int layoutSpacing{ 14 };
  static constexpr int toolBarMargin{ 10 };
  static constexpr int welcomeCardPadding{ 14 };
  static constexpr int welcomeCardSpacing{ 10 };
  static constexpr int zoneRowSpacing{ 6 };
  static constexpr int zoneItemSpacing{ 5 };
  static constexpr int colorSquareSize{ 14 };
  static constexpr int labelFieldSpacing{ 20 };
  static constexpr int fieldSpacing{ 25 };
  static constexpr int formHorizontalSpacing{ 12 };
  static constexpr int statisticsRowSpacing{ 30 };
  // Extra height slack so the notes editor shows two full text lines.
  static constexpr int notesPadding{ 12 };
  // Height of the full-width spacer between the sub-interval stack and the Add
  // button, marking the Add button as belonging to the interval rather than to
  // the sub-interval frame above it.
  static constexpr int subIntervalSpacerHeight{ 12 };
  // Height of the full-width spacer between the repeat frame stack and the Add
  // button, marking the Add button as belonging to the interval rather than to
  // the repeat frame above it.
  static constexpr int repeatSpacerHeight{ 12 };
  static constexpr int leftPanelWidth{ 260 };
  static constexpr int centerPanelWidth{ 900 };
  static constexpr int rightPanelWidth{ 310 };
  static constexpr int intensityMaxValue{ 2000 };
  static constexpr int maxDurationSeconds{ 3600 };
  static constexpr int maxDurationMinutes{ 60 };
  static constexpr int maxRepeatCount{ 100 };
  // Repeat boundary anchor for the parent interval (mirrors the library's
  // PARENT_INDEX); sub-intervals are anchored by 0-based indices.
  static constexpr int parentRepeatIndex{ -1 };
  static constexpr int defaultRepeatTimes{ 1 };
  // Row of the parent item in the boundary combos: it is added first, so
  // it serves as the fallback when a stored anchor matches no item.
  static constexpr int firstBoundaryComboRow{ 0 };
  static constexpr int titleFontSize{ 14 };
  const QFont titleFont{ "Adwaita sans", titleFontSize, QFont::DemiBold };

  QFont title;
  QMenuBar *m_menu;
  QToolBar *m_toolBar;
  QMenu *m_fileMenu{ nullptr };
  QSplitter *m_splitter;
  WorkoutModel *m_workoutTreeModel{ nullptr };
  WorkoutView *m_workoutView{ nullptr };
  QTreeView *m_treeView{ nullptr };
  QGraphicsScene *m_scene{ nullptr };
  Workout m_workout;
  QString m_fileName;

  // The widgets of one sub-interval panel: the QFrame hosting them, its low
  // and high target inputs, its duration input and its remove button. One
  // panel exists per sub-interval (see m_subIntervalPanels).
  struct SubIntervalPanel
  {
    QFrame *frame{ nullptr };
    QSpinBox *low{ nullptr };
    QSpinBox *high{ nullptr };
    QDoubleSpinBox *duration{ nullptr };
    QPushButton *remove{ nullptr };
  };

  // The widgets of one repeat panel: the QFrame hosting them, its begin and
  // end boundary combos, its times spinbox and its remove button. One panel
  // exists per repeat (see m_repeatPanels).
  struct RepeatPanel
  {
    QFrame *frame{ nullptr };
    QComboBox *begin{ nullptr };
    QComboBox *end{ nullptr };
    QSpinBox *times{ nullptr };
    QPushButton *remove{ nullptr };
  };

  // Right-panel stack and interval-panel widgets (assigned during
  // construction; handlers only run once the window is built).
  QStackedWidget *m_rightPanelStack{ nullptr };
  // The scroll area the interval panel is hosted in: the whole panel scrolls
  // vertically when its content outgrows the visible area, so adding sub-
  // intervals or repeats never forces the window taller or clips the controls.
  QScrollArea *m_intervalPanelScrollArea{ nullptr };
  // Workout-panel widgets: name/notes fields and the statistics labels.
  QLineEdit *m_workoutNameEdit{ nullptr };
  QPlainTextEdit *m_workoutNotesEdit{ nullptr };
  QLabel *m_statDurationLabel{ nullptr };
  QLabel *m_statBikeStressScoreLabel{ nullptr };
  QLabel *m_statBikeIntensityLabel{ nullptr };
  QComboBox *m_workoutTypeBox{ nullptr };
  QLabel *m_capacityLabel{ nullptr };
  QSpinBox *m_ftpSpinBox{ nullptr };
  QComboBox *m_intensityUnitBox{ nullptr };
  QLabel *m_durationUnitLabel{ nullptr };
  QComboBox *m_durationUnitBox{ nullptr };
  QSpinBox *m_intensityValueLow{ nullptr };
  QSpinBox *m_intensityValueHigh{ nullptr };
  QDoubleSpinBox *m_durationValue{ nullptr };
  // The persistent "Add" button of the sub-interval group. One editable panel
  // per sub-interval is stacked above it, rebuilt from the selected interval's
  // sub-intervals whenever the selection changes.
  QPushButton *m_addSubIntervalButton{ nullptr };
  QWidget *m_subIntervalPanelContainer{ nullptr };
  QVBoxLayout *m_subIntervalPanelLayout{ nullptr };
  std::vector<SubIntervalPanel> m_subIntervalPanels;
  // The persistent Add button of the repeat group. One editable panel per
  // repeat is stacked above it, rebuilt from the selected interval's repeats
  // whenever the selection changes.
  QPushButton *m_addRepeatButton{ nullptr };
  QWidget *m_repeatPanelContainer{ nullptr };
  QVBoxLayout *m_repeatPanelLayout{ nullptr };
  std::vector<RepeatPanel> m_repeatPanels;
  QAction *m_removeIntervalAction{ nullptr };
  QAction *m_newAction{ nullptr };
  QAction *m_saveAction{ nullptr };
  QAction *m_saveAsAction{ nullptr };

  // Clickable zone-label color buttons, one per power zone; the colors they
  // display resolve through m_zoneColors and persist with it.
  std::vector<QPushButton *> m_zoneColorButtons;

  // Persistent settings storage: the application's user-scope INI file,
  // wrapped by AppSettings (window) and ZoneColors (zone colors).
  // Declaration order matters — both wrappers reference m_appSettings, so it
  // must be constructed first.
  QSettings m_appSettings{
    QSettings::IniFormat, QSettings::UserScope,
    QString::fromUtf8 (AppSettings::organizationName.data (),
                       AppSettings::organizationName.size ()),
    QString::fromUtf8 (AppSettings::applicationName.data (),
                       AppSettings::applicationName.size ())
  };
  AppSettings m_settings{ m_appSettings };
  ZoneColors m_zoneColors{ m_appSettings };

  // Current selection: the interval path (top-level index followed by
  // sub-interval indices), the node kind of the selected row, and — for a
  // repeat row — the repeat's index within its owning interval's repeats.
  std::vector<std::size_t> m_selectedPath;
  NodeType m_selectedNodeType{ NodeType::WorkoutType };
  std::optional<std::size_t> m_selectedRepeatIndex{ std::nullopt };

  // Suppresses field write-back while the panel is populated on selection.
  bool m_populatingFields{ false };
  // Unsaved user changes exist; the save actions are enabled exactly then,
  // together with workout input to save (see hasUnsavedChanges).
  bool m_dirty{ false };
  // Suppresses capacity write-back while the spinbox is rebound to the
  // other basis (FTP <-> max heart rate).
  bool m_rebindingCapacity{ false };
  // The low and high intensity targets currently differ: set when the two
  // target spinboxes hold different values (population and edits), reset when
  // a new workout is adopted. Drives the save guard for formats that cannot
  // store low/high pairs.
  bool m_intensityTargetsDiffer{ false };
  // The modal question behind the low/high save guard; injected by tests to
  // answer the guard without a dialog.
  std::function<LowHighSaveChoice ()> m_lowHighChoicePrompt{
    [this] { return askLowHighSaveChoice (); }
  };
  // The modal question behind an overwrite of an existing save target;
  // injected by tests to answer it without a dialog.
  std::function<bool (const std::filesystem::path &)> m_overwritePrompt{
    [this] (const std::filesystem::path &file)
      { return askOverwriteConfirmation (file); }
  };
  // Whole-workout intensity basis and the unit the intensity fields last
  // displayed (needed to convert the sub-interval input on unit changes).
  IntensityBasis m_intensityBasis{ IntensityBasis::Power };
  Workouts::IntensityUnit m_previousIntensityUnit{
    Workouts::IntensityUnit::Watts,
  };

  static constexpr int initialViewIndex{ 0 };
  static constexpr int workoutPanelIndex{ 1 };
  static constexpr int intervalPanelIndex{ 2 };
  // The app's initial workout state; New restores exactly this state.
  static constexpr std::string_view initialWorkoutName{ "My workout" };
  static constexpr std::string_view initialWorkoutNotes{ "My workout notes." };
  static constexpr std::uint16_t defaultIntensity{ 100 };
  static constexpr int defaultDurationSeconds{ 60 };
  static constexpr std::uint16_t defaultFtpWatts{ 200 };
  static constexpr int ftpMinWatts{ 1 };
  static constexpr int ftpMaxWatts{ 700 };
  static constexpr int heartRateMinBpm{ 30 };
  static constexpr int heartRateMaxBpm{ 250 };
  static constexpr int secondsPerMinute{ 60 };
  static constexpr int secondsPerHour{ 3600 };
  static constexpr double minDurationMinutes{ 0.01 };
  static constexpr int durationMinuteDecimals{ 2 };
  static constexpr int bikeIntensityDecimals{ 2 };
};

/**
 * @brief Test hooks for the UI test registry (mirrors WorkoutViewTests).
 *
 * Gives the macro-free test runner controlled access to MainWindowUI's
 * private wiring so the selection/panel/editing flow can be verified
 * without exposing those members on the public interface.
 */
export class MainWindowUITests
{
public:
  // Defined in the module implementation unit (mainwindow.cpp). These
  // statics reach into MainWindowUI's privates via its friend declaration.

  static const Workouts::Workout *workout (const MainWindowUI &window);

  static Workouts::Workout *workout (MainWindowUI &window);

  // In-memory fixtures use the same validated adoption path as file open.
  static Workouts::voidReturn loadWorkout (MainWindowUI &window,
                                           Workouts::Workout workout);

  static QTreeView *treeView (MainWindowUI &window);

  static WorkoutModel *treeModel (MainWindowUI &window);

  static WorkoutView *workoutView (MainWindowUI &window);

  static QStackedWidget *panelStack (MainWindowUI &window);

  static QLineEdit *workoutNameEdit (MainWindowUI &window);

  static QPlainTextEdit *workoutNotesEdit (MainWindowUI &window);

  static QLabel *statDurationLabel (MainWindowUI &window);

  static QLabel *statBikeStressScoreLabel (MainWindowUI &window);

  static QLabel *statBikeIntensityLabel (MainWindowUI &window);

  static int workoutPanelIndex ();

  static QComboBox *workoutTypeBox (MainWindowUI &window);

  static QLabel *capacityLabel (MainWindowUI &window);

  static QSpinBox *ftpSpinBox (MainWindowUI &window);

  static QComboBox *intensityUnitBox (MainWindowUI &window);

  static QComboBox *durationUnitBox (MainWindowUI &window);

  // The interval panel's low and high target spinboxes.
  static QSpinBox *intensityValueLow (MainWindowUI &window);

  static QSpinBox *intensityValueHigh (MainWindowUI &window);

  // The differing-targets flag: true while the two target spinboxes hold
  // different values.
  static bool intensityTargetsDiffer (const MainWindowUI &window);

  // Injection hook for the low/high save question: replaces the modal
  // question with a fixed answer, so tests drive the collapse-and-save
  // outcomes without opening a dialog.
  static void
  setLowHighChoicePrompt (MainWindowUI &window,
                          std::function<LowHighSaveChoice ()> prompt);

  // The name filter the compatible-format save dialog builds (FIT and PLAN).
  static QString compatibleSaveFileFilter ();

  static QDoubleSpinBox *durationValue (MainWindowUI &window);

  // The sub-interval group's persistent Add button.
  static QPushButton *addSubIntervalButton (MainWindowUI &window);

  // The number of sub-interval panels currently stacked in the group.
  static int subIntervalPanelCount (MainWindowUI &window);

  // The widgets of the sub-interval panel at @p index; nullptr when there is
  // no panel at that index.
  static QSpinBox *subIntervalPanelLow (MainWindowUI &window,
                                        std::size_t index);

  static QSpinBox *subIntervalPanelHigh (MainWindowUI &window,
                                         std::size_t index);

  static QDoubleSpinBox *subIntervalPanelDuration (MainWindowUI &window,
                                                   std::size_t index);

  static QPushButton *subIntervalPanelRemoveButton (MainWindowUI &window,
                                                    std::size_t index);

  // The QFrame of the sub-interval panel at @p index; nullptr when there is
  // no panel at that index.
  static QFrame *subIntervalPanelFrame (MainWindowUI &window,
                                        std::size_t index);

  // The container the sub-interval panels are stacked in.
  static QWidget *subIntervalPanelContainer (MainWindowUI &window);

  // The scroll area the interval panel is hosted in.
  static QScrollArea *intervalPanelScrollArea (MainWindowUI &window);

  // The repeat group's persistent Add button (lives in a prototype frame).
  static QPushButton *addRepeatButton (MainWindowUI &window);

  // The number of repeat panels currently stacked in the group.
  static int repeatPanelCount (MainWindowUI &window);

  // The widgets of the repeat panel at @p index; nullptr when there is no
  // panel at that index.
  static QComboBox *repeatPanelBegin (MainWindowUI &window, std::size_t index);

  static QComboBox *repeatPanelEnd (MainWindowUI &window, std::size_t index);

  static QSpinBox *repeatPanelTimes (MainWindowUI &window, std::size_t index);

  static QPushButton *repeatPanelRemoveButton (MainWindowUI &window,
                                               std::size_t index);

  // The QFrame of the repeat panel at @p index; nullptr when there is no
  // panel at that index.
  static QFrame *repeatPanelFrame (MainWindowUI &window, std::size_t index);

  // The container the repeat panels are stacked in.
  static QWidget *repeatPanelContainer (MainWindowUI &window);

  static QAction *removeIntervalAction (MainWindowUI &window);

  static std::vector<std::size_t> selectedPath (const MainWindowUI &window);

  static NodeType selectedNodeType (const MainWindowUI &window);

  static int intervalPanelIndex ();

  static void openFile (MainWindowUI &window,
                        const std::optional<QString> &selectedFile);

  static void
  saveFileAs (MainWindowUI &window,
              const std::optional<std::filesystem::path> &selectedFile);

  // The dialog-free counterpart of the save dialog's decision logic: tests
  // drive the extension completion and the overwrite confirmation without a
  // dialog.
  static std::optional<std::filesystem::path>
  finalizeSaveTarget (MainWindowUI &window, const std::filesystem::path &file,
                      SaveFileFormat format);

  // Injection hook for the overwrite question: replaces the modal question
  // with a fixed answer, so tests drive the overwrite outcomes without
  // opening a dialog.
  static void setOverwritePrompt (
      MainWindowUI &window,
      std::function<bool (const std::filesystem::path &)> prompt);

  static void saveFile (MainWindowUI &window);

  static QString fileName (const MainWindowUI &window);

  // The name filter the save dialog builds for the current workout.
  static QString saveFileFilter (const MainWindowUI &window);

  static IntensityBasis intensityBasis (const MainWindowUI &window);

  static Workouts::voidReturn
  validatePowerZones (MainWindowUI &window, const Workouts::Workout &workout);

  // Zone-label color buttons and their persisted colors. applyZoneColor is
  // the dialog-free counterpart of the clicked handler, so tests can drive
  // the color change without opening the color chooser.
  static const std::vector<QPushButton *> &
  zoneColorButtons (const MainWindowUI &window);

  static void applyZoneColor (MainWindowUI &window, qsizetype zoneIndex,
                              const QColor &color);

  // The color the window's settings resolve for a zone row (0-based).
  static QColor zoneColor (const MainWindowUI &window, qsizetype zoneIndex);
};