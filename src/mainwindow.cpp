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

namespace
{
// Qt resource path of the application icon, compiled from icons.qrc.
constexpr std::string_view appIconResource{ ":/icons/cyclist-icon.svg" };
} // namespace

/**
 * @brief Constructs the main window: menu, toolbar, splitter panels and
 *        selection wiring.
 *
 * @post The window is fully built: the menu bar and toolbar actions exist
 *       and are wired to their slots, the three right-panel views are in
 *       the stack, the FTP capacity is initialized to defaultFtpWatts, and
 *       the last window state is restored (or the window starts maximized).
 *       Tree selection and plot clicks both drive the interval panel
 *       through the same selection state.
 */
MainWindowUI::MainWindowUI ()
    : m_menu (getQtObjectPtr<QMenuBar> (this)),
      m_toolBar (getQtObjectPtr<QToolBar> (this)),
      m_splitter (getQtObjectPtr<QSplitter> ()),
      m_workout (std::make_unique<Workouts::Workout> (initialWorkoutName,
                                                      initialWorkoutNotes))
{
  // Window chrome: the icon from the compiled resource and the title from
  // the (still empty) file association.
  setWindowIcon (QIcon{
      QString::fromUtf8 (appIconResource.data (), appIconResource.size ()) });
  updateWindowTitle ();

  // Relative intensity units need a usable capacity as soon as a new
  // workout is created.
  Workouts::Workout::setFtp (defaultFtpWatts);
  addMenues ();
  restoreWindowState ();
  QWidget *center = getQtObjectPtr<QWidget> ();
  this->setCentralWidget (center);
  QHBoxLayout *centralLayout = getQtObjectPtr<QHBoxLayout> (center);
  centralLayout->addWidget (m_splitter);

  createLeftPanel ();
  createCenterPanel ();
  createRightPanel ();

  // Selection wiring: tree selection and view clicks both drive the
  // interval panel through the same selection state.
  QObject::connect (m_treeView->selectionModel (),
                    &QItemSelectionModel::selectionChanged, this,
                    &MainWindowUI::onTreeSelectionChanged);
  m_workoutView->intervalSelected ().connect (
      this, &MainWindowUI::onViewIntervalSelected);

  m_splitter->setOrientation (Qt::Horizontal);
  m_splitter->setChildrenCollapsible (false);
  m_splitter->setStretchFactor (0, 0);
  m_splitter->setStretchFactor (1, 1);
  m_splitter->setStretchFactor (2, 0);
  m_splitter->setSizes ({ leftPanelWidth, centerPanelWidth, rightPanelWidth });
}

/**
 * @brief Updates the window title from the current file association.
 *
 * @post Without a file association the title is the application name alone;
 *       with one it is the application name followed by the file's base name
 *       — the filename without its path — separated by " - ".
 */
void MainWindowUI::updateWindowTitle ()
{
  const auto applicationName{
    QString::fromUtf8 (AppSettings::applicationName.data (),
                       AppSettings::applicationName.size ()),
  };
  const auto fileBaseName{ QFileInfo (m_fileName).fileName () };
  setWindowTitle (
      fileBaseName.isEmpty ()
          ? applicationName
          : QObject::tr ("%1 - %2").arg (applicationName, fileBaseName));
}

/**
 * @brief Builds the Files menu and the toolbar actions.
 *
 * @post The menu bar holds the Files menu (New, Open, Save, Save as, Quit)
 *       and the toolbar holds the file actions plus the top-level interval
 *       add/remove pair; the New, Save and Save-as actions start in their
 *       correct enabled state, and the toolbar controls are created.
 */
void MainWindowUI::addMenues ()
{
  m_fileMenu = menuBar ()->addMenu (QObject::tr ("&Files"));

  QAction *newAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentNew)), "&New",
      m_menu);
  newAction->setObjectName ("newAction");
  m_newAction = newAction;
  QObject::connect (newAction, &QAction::triggered, this,
                    &MainWindowUI::newWorkoutAction);
  // The button starts disabled: the initial workout carries no input.
  updateNewActionState ();
  QAction *openAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentOpen)), "&Open...",
      m_menu);
  openAction->setObjectName ("openAction");
  QObject::connect (openAction, &QAction::triggered, this,
                    &MainWindowUI::openFile);
  QAction *saveAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentSave)), "&Save",
      m_menu);
  saveAction->setObjectName ("saveAction");
  m_saveAction = saveAction;
  QObject::connect (saveAction, &QAction::triggered, this,
                    &MainWindowUI::saveFile);
  QAction *saveAsAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentSaveAs)),
      "Save &as...", m_menu);
  saveAsAction->setObjectName ("saveAsAction");
  m_saveAsAction = saveAsAction;
  QObject::connect (saveAsAction, &QAction::triggered, this,
                    &MainWindowUI::saveFileAs);
  // Both start disabled: the initial workout carries no unsaved input.
  updateSaveActionState ();
  QAction *quitAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ApplicationExit)), "&Quit",
      m_menu);
  quitAction->setObjectName ("quitAction");
  QObject::connect (quitAction, &QAction::triggered, this,
                    &MainWindowUI::close);

  // Editing actions: the top-level interval add/remove pair lives in the
  // toolbar. Remove is disabled until a top-level interval is selected.
  QAction *addIntervalAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ListAdd)), "&Add Interval",
      this);
  addIntervalAction->setObjectName ("addIntervalAction");
  QObject::connect (addIntervalAction, &QAction::triggered, this,
                    &MainWindowUI::addTopLevelIntervalAction);
  QAction *removeIntervalAction = getQtObjectPtr<QAction> (
      QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ListRemove)),
      "&Remove Interval", this);
  removeIntervalAction->setObjectName ("removeIntervalAction");
  removeIntervalAction->setEnabled (false);
  QObject::connect (removeIntervalAction, &QAction::triggered, this,
                    &MainWindowUI::removeTopLevelIntervalAction);
  m_removeIntervalAction = removeIntervalAction;

  m_fileMenu->addAction (newAction);
  m_fileMenu->addAction (openAction);
  m_fileMenu->addAction (saveAction);
  m_fileMenu->addAction (saveAsAction);
  m_fileMenu->addAction (quitAction);

  addToolBar (Qt::ToolBarArea::TopToolBarArea, m_toolBar);
  m_toolBar->addAction (newAction);
  m_toolBar->addAction (openAction);
  m_toolBar->addAction (saveAction);
  m_toolBar->addAction (saveAsAction);
  m_toolBar->addSeparator ();
  m_toolBar->addAction (addIntervalAction);
  m_toolBar->addAction (removeIntervalAction);
  createToolbarControls ();
  m_toolBar->setToolButtonStyle (
      Qt::ToolButtonStyle::ToolButtonTextBesideIcon);
  m_toolBar->setStyleSheet (R"(
    QToolButton {
        margin-left: 6px;
        margin-right: 6px;
    })");
  m_toolBar->setContentsMargins (toolBarMargin, toolBarMargin, toolBarMargin,
                                 toolBarMargin);
}

/**
 * @brief Creates the workout-wide toolbar controls.
 *
 * @post The toolbar holds the intensity-basis combo, the capacity label and
 *       spinbox, and the intensity and duration unit combos, all wired to
 *       their handlers. Units are global, not per interval; the duration
 *       unit defaults to minutes.
 */
void MainWindowUI::createToolbarControls ()
{
  m_workoutTypeBox = getQtObjectPtr<QComboBox> ();
  m_workoutTypeBox->addItem (
      QObject::tr ("Power"),
      QVariant::fromValue (std::to_underlying (IntensityBasis::Power)));
  m_workoutTypeBox->addItem (
      QObject::tr ("Heart rate"),
      QVariant::fromValue (std::to_underlying (IntensityBasis::HeartRate)));
  QObject::connect (m_workoutTypeBox, &QComboBox::currentIndexChanged, this,
                    &MainWindowUI::onWorkoutTypeChanged);

  m_capacityLabel = getQtObjectPtr<QLabel> (QObject::tr ("FTP: "));
  m_ftpSpinBox = getQtObjectPtr<QSpinBox> ();
  m_ftpSpinBox->setSuffix (QObject::tr (" watts"));
  m_ftpSpinBox->setRange (ftpMinWatts, ftpMaxWatts);
  m_ftpSpinBox->setValue (static_cast<int> (Workouts::Workout::getFtp ()));
  m_ftpSpinBox->setAlignment (Qt::AlignHCenter);
  m_ftpSpinBox->setStyleSheet (R"(
      margin-left: 8 px;
      margin-right: 8 px;
      )");
  m_capacityLabel->setBuddy (m_ftpSpinBox);
  QObject::connect (m_ftpSpinBox, &QSpinBox::valueChanged, this,
                    &MainWindowUI::onCapacityChanged);

  m_intensityUnitBox = getQtObjectPtr<QComboBox> ();
  populateIntensityUnitBox ();
  QObject::connect (m_intensityUnitBox, &QComboBox::currentIndexChanged, this,
                    &MainWindowUI::onIntensityUnitChanged);

  m_durationUnitLabel
      = getQtObjectPtr<QLabel> (QObject::tr ("Duration Unit: "));
  m_durationUnitBox = getQtObjectPtr<QComboBox> ();
  m_durationUnitBox->addItem (QObject::tr ("Seconds"), 0);
  m_durationUnitBox->addItem (QObject::tr ("Minutes"), 1);
  // Minutes is the default duration display unit. Set before the
  // connection so the handler does not run against the not-yet-built
  // panel spinboxes.
  m_durationUnitBox->setCurrentIndex (minutesDurationUnitIndex);
  QObject::connect (m_durationUnitBox, &QComboBox::currentIndexChanged, this,
                    &MainWindowUI::onDurationUnitChanged);
  m_durationUnitLabel->setBuddy (m_durationUnitBox);

  m_toolBar->addWidget (m_workoutTypeBox);
  m_toolBar->addSeparator ();
  m_toolBar->addWidget (m_capacityLabel);
  m_toolBar->addWidget (m_ftpSpinBox);
  m_toolBar->addWidget (m_intensityUnitBox);
  m_toolBar->addSeparator ();
  m_toolBar->addWidget (m_durationUnitLabel);
  m_toolBar->addWidget (m_durationUnitBox);
}

/**
 * @brief Builds the left panel: the workout tree and its model.
 *
 * @post The splitter's first pane holds the tree view backed by
 *       m_workoutTreeModel, expanded, with a hidden header and uniform row
 *       heights.
 */
void MainWindowUI::createLeftPanel ()
{
  auto *leftFrame = getQtObjectPtr<QFrame> ();
  leftFrame->setFrameShape (QFrame::NoFrame);
  leftFrame->setMinimumWidth (minimumFrameWidth);
  leftFrame->setStyleSheet (frameStyleSheet);
  auto *leftLayout = getQtObjectPtr<QVBoxLayout> (leftFrame);
  leftLayout->setContentsMargins (layoutMargin);
  leftLayout->setSpacing (layoutSpacing);
  auto *leftLabel = getQtObjectPtr<QLabel> (tr ("Workout"));
  leftLabel->setFont (titleFont);
  leftLayout->addWidget (leftLabel);

  m_treeView = getQtObjectPtr<QTreeView> (leftFrame);
  m_workoutTreeModel
      = getQtObjectPtr<WorkoutModel> (m_workout.get (), m_zoneColors, this);
  m_treeView->setModel (m_workoutTreeModel);
  m_treeView->setHeaderHidden (true);
  m_treeView->setUniformRowHeights (true);
  m_treeView->expandAll ();
  leftLayout->addWidget (m_treeView);

  m_splitter->addWidget (leftFrame);
}

/**
 * @brief Builds the center panel: the power-zone label row and the plot.
 *
 * @post The splitter's middle pane holds the zone color buttons row (one
 *       clickable square per zone, styled from m_zoneColors and wired to
 *       onZoneColorClicked) above the WorkoutView plotting the current
 *       workout.
 */
void MainWindowUI::createCenterPanel ()
{
  auto *centerPanel = getQtObjectPtr<QWidget> (m_splitter);
  auto *centerLayout = getQtObjectPtr<QVBoxLayout> (centerPanel);
  centerLayout->setContentsMargins (layoutMargin);
  centerLayout->setSpacing (layoutSpacing);

  // Top row: power zone labels
  auto *topFrame = getQtObjectPtr<QFrame> (centerPanel);
  topFrame->setFrameShape (QFrame::NoFrame);

  auto *topLayout = getQtObjectPtr<QHBoxLayout> (topFrame);
  topLayout->setContentsMargins (0, 0, 0, 0);
  topLayout->setSpacing (zoneRowSpacing);

  // Push labels to the right
  topLayout->addStretch (1);
  for (qsizetype zoneIndex{ 0 }; zoneIndex < Colors::powerZoneCount;
       ++zoneIndex)
    {
      auto *zoneWidget = getQtObjectPtr<QWidget> (topFrame);
      auto *zoneLayout = getQtObjectPtr<QHBoxLayout> (zoneWidget);
      zoneLayout->setContentsMargins (0, 0, 0, 0);
      zoneLayout->setSpacing (zoneItemSpacing);

      // Colored square: a clickable button that opens the color chooser
      // for this zone, styled as the former rounded color label.
      auto *colorButton = getQtObjectPtr<QPushButton> (zoneWidget);
      colorButton->setFixedSize (colorSquareSize, colorSquareSize);
      colorButton->setCursor (Qt::PointingHandCursor);
      colorButton->setToolTip (
          tr ("Change zone %1 color").arg (zoneIndex + 1));
      applyZoneColorStyle (
          *colorButton, m_zoneColors.getZoneColor (zoneOfIndex (zoneIndex)));
      QObject::connect (colorButton, &QPushButton::clicked, this,
                        [this, zoneIndex] { onZoneColorClicked (zoneIndex); });
      m_zoneColorButtons.push_back (colorButton);

      // Zone name
      auto *textLabel = getQtObjectPtr<QLabel> (
          QString ("Z%1").arg (zoneIndex + 1), zoneWidget);

      // Power range
      auto *rangeLabel
          = getQtObjectPtr<QLabel> (zoneRanges.at (zoneIndex), zoneWidget);
      rangeLabel->setStyleSheet (R"(
        color: gray;
        margin-left: 4 px;
        margin-right: 8 px;
        )");

      zoneLayout->addWidget (colorButton);
      zoneLayout->addWidget (textLabel);
      zoneLayout->addWidget (rangeLabel);

      topLayout->addWidget (zoneWidget);
    }
  centerLayout->addWidget (topFrame, 0);

  // Workout graphics
  m_workoutView = getQtObjectPtr<WorkoutView> (m_workout.get (), m_zoneColors,
                                               centerPanel);
  centerLayout->addWidget (m_workoutView, 1);

  // Add the entire center panel to the splitter
  m_splitter->addWidget (centerPanel);
}
/**
 * @brief Builds the initial welcome view shown when nothing is selected.
 *
 * @return The welcome frame with the editor heading, a separator and the
 *         step-by-step instruction card; the content is kept at the top of
 *         the layout.
 */
QFrame *MainWindowUI::initialView ()
{
  auto *initialFrame = getQtObjectPtr<QFrame> ();
  initialFrame->setFrameShape (QFrame::NoFrame);

  auto *initialLayout = getQtObjectPtr<QVBoxLayout> (initialFrame);
  initialLayout->setContentsMargins (layoutMargin);
  initialLayout->setSpacing (layoutSpacing);

  // Header
  auto *initialLabel = getQtObjectPtr<QLabel> (tr ("Workout Editor"));
  initialLabel->setObjectName ("panelTitle");
  initialLabel->setFont (titleFont);

  initialLayout->addWidget (initialLabel);

  // Separator
  auto *separator = getQtObjectPtr<QFrame> ();
  separator->setFrameShape (QFrame::HLine);
  separator->setFrameShadow (QFrame::Sunken);

  initialLayout->addWidget (separator);

  // Welcome card
  auto *welcomeCard = getQtObjectPtr<QFrame> ();
  welcomeCard->setObjectName ("welcomeCard");
  welcomeCard->setFrameShape (QFrame::StyledPanel);
  welcomeCard->setStyleSheet ("QFrame#welcomeCard {"
                              "    background-color: palette(base);"
                              "    border: 1px solid palette(mid);"
                              "    border-radius: 5px;"
                              "}");
  auto *welcomeLayout = getQtObjectPtr<QVBoxLayout> (welcomeCard);
  welcomeLayout->setContentsMargins (welcomeCardPadding, welcomeCardPadding,
                                     welcomeCardPadding, welcomeCardPadding);
  welcomeLayout->setSpacing (welcomeCardSpacing);

  // Card heading
  auto *welcomeTitle
      = getQtObjectPtr<QLabel> (tr ("Create a 4 x 12 30/30 workout"));

  QFont headingFont = welcomeTitle->font ();
  headingFont.setWeight (QFont::DemiBold);
  headingFont.setPointSize (headingFont.pointSize () + 1);
  welcomeTitle->setFont (headingFont);

  welcomeLayout->addWidget (welcomeTitle);

  // Introduction
  auto *introLabel = getQtObjectPtr<QLabel> (
      tr ("Follow these steps to build your first workout:"));

  introLabel->setWordWrap (true);
  introLabel->setStyleSheet ("color: gray;");

  welcomeLayout->addWidget (introLabel);

  // Instructions
  auto *instructions = getQtObjectPtr<QLabel> (
      tr ("<ol>"
          "<li><span style=\"font-weight: 600\">Add a warmup "
          "interval</span><br></li>"

          "<li><span style=\"font-weight: 600\">Add a HIT interval</span><br>"
          "Set the duration to 30 seconds and "
          "intensity to 105-120\% FTP.<br></li>"

          "<li><span style=\"font-weight: 600\">Add a recovery "
          "interval</span><br>"
          "Set the duration to 30 seconds and "
          "make it a sub-interval of the HIT interval.<br></li>"

          "<li><span style=\"font-weight: 600\">Add a Repeat</span><br>"
          "Select both the HIT and recovery intervals "
          "and set the repeat count to 12.<br></li>"

          "<li><span style=\"font-weight: 600\">Add a recovery "
          "interval</span><br>"
          "Set the recovery duration to 5 minutes.<br></li>"

          "<li><span style=\"font-weight: 600\">Add another Repeat</span><br>"
          "just including the 5-minute recovery interval.<br>"
          "Set the repeat count to 4<br></li>"

          "<li><span style=\"font-weight: 600\">Save the file</span><br>"
          "Set filetype to Erg, Mrc, plan or fit.<br>"
          "You can also open it later.</li>"
          "</ol>"));

  instructions->setWordWrap (true);
  instructions->setTextFormat (Qt::RichText);
  instructions->setTextInteractionFlags (Qt::TextSelectableByMouse);

  welcomeLayout->addWidget (instructions);

  // Add card to main layout
  initialLayout->addWidget (welcomeCard);

  // Keep the welcome content at the top
  initialLayout->addStretch ();

  return initialFrame;
}

/**
 * @brief Builds the workout properties panel.
 *
 * @return The frame holding the workout name/notes editors and the
 *         statistics labels (total duration, Bike Stress Score, Bike
 * Intensity), wired to their handlers; sections are kept at the top.
 */
QFrame *MainWindowUI::workoutPanel ()
{
  auto *workoutFrame = getQtObjectPtr<QFrame> ();
  workoutFrame->setObjectName ("workoutPropertiesPanel");
  workoutFrame->setFrameShape (QFrame::NoFrame);
  workoutFrame->setMinimumWidth (minimumFrameWidth);
  auto *workoutLayout = getQtObjectPtr<QVBoxLayout> (workoutFrame);
  workoutLayout->setContentsMargins (layoutMargin);
  workoutLayout->setSpacing (layoutSpacing);

  // Header
  auto *rightLabel = getQtObjectPtr<QLabel> (tr ("Workout Properties"));
  rightLabel->setObjectName ("panelTitle");
  rightLabel->setFont (titleFont);

  workoutLayout->addWidget (rightLabel);

  // Horizontal separator
  auto *separator = getQtObjectPtr<QFrame> (workoutFrame);
  separator->setFrameShape (QFrame::HLine);
  separator->setFrameShadow (QFrame::Sunken);
  workoutLayout->addWidget (separator);

  // Workout details
  auto *workoutDetails
      = getQtObjectPtr<QGroupBox> (tr ("Workout Details"), workoutFrame);
  auto *detailsLayout = getQtObjectPtr<QVBoxLayout> (workoutDetails);

  auto *nameLabel = getQtObjectPtr<QLabel> (tr ("Workout name"));
  auto *name = getQtObjectPtr<QLineEdit> ();
  m_workoutNameEdit = name;
  name->setPlaceholderText (tr ("Workout name"));
  nameLabel->setBuddy (name);
  detailsLayout->addWidget (nameLabel);
  detailsLayout->addSpacing (labelFieldSpacing);
  detailsLayout->addWidget (name);
  detailsLayout->addSpacing (fieldSpacing);
  QObject::connect (name, &QLineEdit::textChanged, this,
                    &MainWindowUI::onWorkoutNameChanged);

  auto *notesLabel = getQtObjectPtr<QLabel> (tr ("Workout notes"));
  auto *notes = getQtObjectPtr<QPlainTextEdit> (workoutDetails);
  m_workoutNotesEdit = notes;
  notes->setPlaceholderText (tr ("Enter workout notes..."));
  notes->setFixedHeight ((notes->fontMetrics ().lineSpacing () * 2)
                         + notes->contentsMargins ().top ()
                         + notes->contentsMargins ().bottom () + notesPadding);
  notesLabel->setBuddy (notes);
  detailsLayout->addWidget (notesLabel);
  detailsLayout->addSpacing (labelFieldSpacing);
  detailsLayout->addWidget (notes);
  QObject::connect (notes, &QPlainTextEdit::textChanged, this,
                    &MainWindowUI::onWorkoutNotesChanged);
  detailsLayout->addSpacing (fieldSpacing);
  detailsLayout->setContentsMargins (groupBoxMargins);

  workoutLayout->addWidget (workoutDetails);

  // Workout statistics
  auto *statistics
      = getQtObjectPtr<QGroupBox> (tr ("Workout Statistics"), workoutFrame);
  auto *statisticsLayout = getQtObjectPtr<QFormLayout> (statistics);
  statisticsLayout->setContentsMargins (groupBoxMargins);
  statisticsLayout->setHorizontalSpacing (formHorizontalSpacing);
  statisticsLayout->setVerticalSpacing (statisticsRowSpacing);

  auto *duration = getQtObjectPtr<QLabel> (tr ("00:00:00"), statistics);
  m_statDurationLabel = duration;
  auto *bikeStressScore = getQtObjectPtr<QLabel> (tr ("—"), statistics);
  m_statBikeStressScoreLabel = bikeStressScore;
  auto *bikeIntensity = getQtObjectPtr<QLabel> (tr ("—"), statistics);
  m_statBikeIntensityLabel = bikeIntensity;

  statisticsLayout->addRow (tr ("Total duration"), duration);
  statisticsLayout->addRow (tr ("Bike Stress Score"), bikeStressScore);
  statisticsLayout->addRow (tr ("Bike Intensity"), bikeIntensity);

  workoutLayout->addWidget (statistics);

  // Keep sections at the top instead of stretching them vertically.
  workoutLayout->addStretch (1);
  workoutFrame->setStyleSheet (frameStyleSheet);
  return workoutFrame;
}

/**
 * @brief Builds the interval properties panel.
 *
 * @return The frame holding the low and high intensity target spinboxes, the
 *         duration spinbox, the sub-interval group (one editable panel per
 *         sub-interval plus an add button) and the repeat group (boundary
 *         combos, times spinbox, list, add/remove buttons), all wired to their
 *         handlers; sections are kept at the top.
 */
QFrame *MainWindowUI::intervalPanel ()
{
  auto *intervalFrame = getQtObjectPtr<QFrame> ();
  intervalFrame->setObjectName ("intervalPropertiesPanel");
  intervalFrame->setFrameShape (QFrame::NoFrame);
  intervalFrame->setMinimumWidth (minimumFrameWidth);
  auto *intervalLayout = getQtObjectPtr<QVBoxLayout> (intervalFrame);
  intervalLayout->setContentsMargins (layoutMargin);
  intervalLayout->setSpacing (layoutSpacing);

  // Header
  auto *rightLabel = getQtObjectPtr<QLabel> (tr ("Interval Properties"));
  rightLabel->setObjectName ("panelTitle");
  rightLabel->setFont (titleFont);

  intervalLayout->addWidget (rightLabel);

  // Horizontal separator
  auto *separator = getQtObjectPtr<QFrame> (intervalFrame);
  separator->setFrameShape (QFrame::HLine);
  separator->setFrameShadow (QFrame::Sunken);
  intervalLayout->addWidget (separator);

  auto *intensityGroup
      = getQtObjectPtr<QGroupBox> (tr ("Intensity"), intervalFrame);
  auto *intensityLayout = getQtObjectPtr<QFormLayout> (intensityGroup);
  intensityLayout->setContentsMargins (groupBoxMargins);
  intensityLayout->setVerticalSpacing (fieldSpacing);

  auto *intensityValueLow = getQtObjectPtr<QSpinBox> (intensityGroup);
  m_intensityValueLow = intensityValueLow;
  intensityValueLow->setRange (1, intensityMaxValue);
  intensityValueLow->setSuffix (" " + m_intensityUnitBox->currentText ());
  intensityValueLow->setValue (defaultIntensity);
  QObject::connect (intensityValueLow, &QSpinBox::valueChanged, this,
                    &MainWindowUI::onIntensityLowChanged);
  intensityLayout->addRow (tr ("Low"), intensityValueLow);

  auto *intensityValueHigh = getQtObjectPtr<QSpinBox> (intensityGroup);
  m_intensityValueHigh = intensityValueHigh;
  intensityValueHigh->setRange (1, intensityMaxValue);
  intensityValueHigh->setSuffix (" " + m_intensityUnitBox->currentText ());
  intensityValueHigh->setValue (defaultIntensity);
  QObject::connect (intensityValueHigh, &QSpinBox::valueChanged, this,
                    &MainWindowUI::onIntensityHighChanged);
  intensityLayout->addRow (tr ("High"), intensityValueHigh);

  intervalLayout->addWidget (intensityGroup);

  auto *durationGroup
      = getQtObjectPtr<QGroupBox> (tr ("Duration"), intervalFrame);
  auto *durationLayout = getQtObjectPtr<QFormLayout> (durationGroup);
  durationLayout->setContentsMargins (groupBoxMargins);
  durationLayout->setVerticalSpacing (fieldSpacing);

  auto *durationValue = getQtObjectPtr<QDoubleSpinBox> (durationGroup);
  m_durationValue = durationValue;
  configureDurationSpinbox (*durationValue, durationInMinutes ());
  durationValue->setValue (defaultDurationValue ());
  QObject::connect (durationValue, &QDoubleSpinBox::valueChanged, this,
                    &MainWindowUI::onDurationChanged);
  durationLayout->addRow (tr ("Duration"), durationValue);
  intervalLayout->addWidget (durationGroup);

  auto *subIntervalGroup
      = getQtObjectPtr<QGroupBox> (tr ("Sub-intervals"), intervalFrame);
  auto *subIntervalLayout = getQtObjectPtr<QGridLayout> (subIntervalGroup);

  // One editable panel per sub-interval is stacked in the container; the
  // panels are rebuilt from the selected interval's sub-intervals whenever the
  // selection changes. The whole interval panel scrolls when its content
  // outgrows the visible area, so the stack itself is neither scrolled nor
  // capped here. With no sub-intervals the container is empty and only the Add
  // button is visible.
  m_subIntervalPanelContainer = getQtObjectPtr<QWidget> (subIntervalGroup);
  m_subIntervalPanelLayout
      = getQtObjectPtr<QVBoxLayout> (m_subIntervalPanelContainer);
  // Zero margins so the stacked panels stretch to the group's full width,
  // exactly like the add button's prototype frame: both the panels and the
  // prototype inset their glyph buttons by the same groupBoxMargins, so the
  // buttons render at the same width.
  m_subIntervalPanelLayout->setContentsMargins (0, 0, 0, 0);
  subIntervalLayout->addWidget (m_subIntervalPanelContainer, 0, 0);

  // Full-width spacer between the sub-interval stack and the Add button: it
  // marks the Add button as belonging to the interval rather than to the
  // sub-interval frame above it. It stretches to the grid's full width.
  // QLayout::addItem takes ownership of the item it is given; QSpacerItem is
  // not a QObject, so it cannot go through getQtObjectPtr, hence this
  // justified suppression.
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  auto *stackSpacer
      = new QSpacerItem (subIntervalSpacerHeight, subIntervalSpacerHeight,
                         QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
  subIntervalLayout->addItem (stackSpacer, 1, 0);

  // The add button lives in a prototype sub-interval frame: carrying the same
  // frame styling as each sub-interval panel gives the button the same visual
  // standing as the panels' remove buttons and marks it as creating the next
  // sub-interval. The glyph-only plain plus character stands in for a word
  // label and spans the frame's full width.
  auto *addSubIntervalFrame = getQtObjectPtr<QFrame> (subIntervalGroup);
  addSubIntervalFrame->setObjectName ("subIntervalPanelFrame");
  addSubIntervalFrame->setFrameShape (QFrame::NoFrame);
  auto *addFrameLayout = getQtObjectPtr<QGridLayout> (addSubIntervalFrame);
  addFrameLayout->setContentsMargins (groupBoxMargins);
  auto *addSubIntervalButton = getQtObjectPtr<QPushButton> (
      QStringLiteral ("+"), addSubIntervalFrame);
  m_addSubIntervalButton = addSubIntervalButton;
  QObject::connect (addSubIntervalButton, &QPushButton::clicked, this,
                    &MainWindowUI::addSubIntervalAction);
  addFrameLayout->addWidget (addSubIntervalButton, 0, 0);
  subIntervalLayout->addWidget (addSubIntervalFrame, 2, 0);

  intervalLayout->addWidget (subIntervalGroup);

  auto *repeatGroup
      = getQtObjectPtr<QGroupBox> (tr ("Repeats"), intervalFrame);
  auto *repeatLayout = getQtObjectPtr<QGridLayout> (repeatGroup);

  // One editable panel per repeat is stacked in the container; the panels are
  // rebuilt from the selected interval's repeats whenever the selection
  // changes. With no repeats the container is empty and only the Add button is
  // visible.
  m_repeatPanelContainer = getQtObjectPtr<QWidget> (repeatGroup);
  m_repeatPanelLayout = getQtObjectPtr<QVBoxLayout> (m_repeatPanelContainer);
  // Zero margins so the stacked panels stretch to the group's full width,
  // exactly like the add button's prototype frame: both the panels and the
  // prototype inset their glyph buttons by the same groupBoxMargins, so the
  // buttons render at the same width.
  m_repeatPanelLayout->setContentsMargins (0, 0, 0, 0);
  repeatLayout->addWidget (m_repeatPanelContainer, 0, 0);

  // Full-width spacer between the repeat stack and the Add button: it marks
  // the Add button as belonging to the interval rather than to the repeat
  // frame above it. It stretches to the grid's full width. QLayout::addItem
  // takes ownership of the item it is given; QSpacerItem is not a QObject, so
  // it cannot go through getQtObjectPtr, hence this justified suppression.
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  auto *repeatSpacer
      = new QSpacerItem (repeatSpacerHeight, repeatSpacerHeight,
                         QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
  repeatLayout->addItem (repeatSpacer, 1, 0);

  // The add button lives in a prototype repeat frame: carrying the same frame
  // styling as each repeat panel gives the button the same visual standing as
  // the panels' remove buttons and marks it as creating the next repeat. The
  // glyph-only plain plus character stands in for a word label and spans the
  // frame's full width.
  auto *addRepeatFrame = getQtObjectPtr<QFrame> (repeatGroup);
  addRepeatFrame->setObjectName ("repeatPanelFrame");
  addRepeatFrame->setFrameShape (QFrame::NoFrame);
  auto *addRepeatFrameLayout = getQtObjectPtr<QGridLayout> (addRepeatFrame);
  addRepeatFrameLayout->setContentsMargins (groupBoxMargins);
  auto *addRepeatButton
      = getQtObjectPtr<QPushButton> (QStringLiteral ("+"), addRepeatFrame);
  m_addRepeatButton = addRepeatButton;
  QObject::connect (addRepeatButton, &QPushButton::clicked, this,
                    &MainWindowUI::addRepeatAction);
  addRepeatFrameLayout->addWidget (addRepeatButton, 0, 0);
  repeatLayout->addWidget (addRepeatFrame, 2, 0);

  intervalLayout->addWidget (repeatGroup);

  // Keep sections at the top instead of stretching them vertically.
  intervalLayout->addStretch (1);
  intervalFrame->setStyleSheet (frameStyleSheet);
  return intervalFrame;
}

/**
 * @brief Builds the right panel: the stacked welcome, workout and interval
 *        views.
 *
 * @post The splitter's third pane holds the panel stack, initially showing
 *       the welcome view until a selection switches it. The interval panel is
 *       hosted in a scroll area: when its content (sub-interval stack,
 * repeats) outgrows the visible area a vertical scrollbar appears instead of
 * the panel clipping the controls or forcing the window taller.
 */
void MainWindowUI::createRightPanel ()
{
  m_rightPanelStack = getQtObjectPtr<QStackedWidget> (m_splitter);
  m_rightPanelStack->addWidget (initialView ());
  m_rightPanelStack->addWidget (workoutPanel ());

  m_intervalPanelScrollArea = getQtObjectPtr<QScrollArea> ();
  m_intervalPanelScrollArea->setObjectName ("intervalPanelScrollArea");
  m_intervalPanelScrollArea->setFrameShape (QFrame::NoFrame);
  m_intervalPanelScrollArea->setWidgetResizable (true);
  m_intervalPanelScrollArea->setVerticalScrollBarPolicy (
      Qt::ScrollBarAsNeeded);
  m_intervalPanelScrollArea->setHorizontalScrollBarPolicy (
      Qt::ScrollBarAlwaysOff);
  m_intervalPanelScrollArea->setWidget (intervalPanel ());
  m_rightPanelStack->addWidget (m_intervalPanelScrollArea);

  m_rightPanelStack->setCurrentIndex (initialViewIndex);
  m_splitter->addWidget (m_rightPanelStack);
}

/**
 * @brief Persists the window geometry and state when the window closes.
 *
 * @param event The close event; forwarded to QMainWindow afterwards.
 * @post The window settings are saved, so the next start restores them;
 *       the zone colors persist immediately on every change (see
 *       applyZoneColor).
 */
void MainWindowUI::closeEvent (QCloseEvent *event)
{
  m_settings.saveWindow (*this);
  QMainWindow::closeEvent (event);
}

/**
 * @brief Restores the last window geometry and state.
 *
 * @post With stored settings the window is restored to its last geometry
 *       and state; without them it starts maximized as before.
 */
void MainWindowUI::restoreWindowState ()
{
  if (m_settings.hasWindowSettings ())
    {
      m_settings.restoreWindow (*this);
    }
  else
    {
      setWindowState (Qt::WindowMaximized);
    }
}
