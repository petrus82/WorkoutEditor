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

  m_durationUnitBox = getQtObjectPtr<QComboBox> ();
  m_durationUnitBox->addItem (QObject::tr ("Seconds"), 0);
  m_durationUnitBox->addItem (QObject::tr ("Minutes"), 1);
  // Minutes is the default duration display unit. Set before the
  // connection so the handler does not run against the not-yet-built
  // panel spinboxes.
  m_durationUnitBox->setCurrentIndex (minutesDurationUnitIndex);
  QObject::connect (m_durationUnitBox, &QComboBox::currentIndexChanged, this,
                    &MainWindowUI::onDurationUnitChanged);

  m_toolBar->addWidget (m_workoutTypeBox);
  m_toolBar->addSeparator ();
  m_toolBar->addWidget (m_capacityLabel);
  m_toolBar->addWidget (m_ftpSpinBox);
  m_toolBar->addWidget (m_intensityUnitBox);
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
 *         statistics labels (total duration, TSS, intensity factor), wired
 *         to their handlers; sections are kept at the top.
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
  auto *tss = getQtObjectPtr<QLabel> (tr ("—"), statistics);
  m_statTssLabel = tss;
  auto *intensityFactor = getQtObjectPtr<QLabel> (tr ("—"), statistics);
  m_statIntensityFactorLabel = intensityFactor;

  statisticsLayout->addRow (tr ("Total duration"), duration);
  statisticsLayout->addRow (tr ("TSS"), tss);
  statisticsLayout->addRow (tr ("Intensity factor"), intensityFactor);

  workoutLayout->addWidget (statistics);

  // Keep sections at the top instead of stretching them vertically.
  workoutLayout->addStretch (1);
  workoutFrame->setStyleSheet (frameStyleSheet);
  return workoutFrame;
}

/**
 * @brief Builds the interval properties panel.
 *
 * @return The frame holding the intensity and duration spinboxes, the
 *         sub-interval group (inputs, list, add/remove buttons) and the
 *         repeat group (boundary combos, times spinbox, list, add/remove
 *         buttons), all wired to their handlers; sections are kept at the
 *         top.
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

  auto *intensityValue = getQtObjectPtr<QSpinBox> (intensityGroup);
  m_intensityValue = intensityValue;
  intensityValue->setRange (1, intensityMaxValue);
  intensityValue->setSuffix (" " + m_intensityUnitBox->currentText ());
  intensityValue->setValue (defaultIntensity);
  QObject::connect (intensityValue, &QSpinBox::valueChanged, this,
                    &MainWindowUI::onIntensityChanged);
  intensityLayout->addRow (tr ("Intensity"), intensityValue);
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

  auto *subIntervalIntensity = getQtObjectPtr<QSpinBox> (subIntervalGroup);
  m_subIntervalIntensity = subIntervalIntensity;
  subIntervalIntensity->setRange (1, intensityMaxValue);
  subIntervalIntensity->setSuffix (" " + m_intensityUnitBox->currentText ());
  // Sub-intervals default to the standard intensity (100 in the current
  // unit, percent FTP by default).
  subIntervalIntensity->setValue (defaultIntensity);
  subIntervalLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Intensity")), 0,
                                0);
  subIntervalLayout->addWidget (subIntervalIntensity, 0, 1);

  auto *subIntervalDuration
      = getQtObjectPtr<QDoubleSpinBox> (subIntervalGroup);
  m_subIntervalDuration = subIntervalDuration;
  configureDurationSpinbox (*subIntervalDuration, durationInMinutes ());
  // Sub-intervals default to one minute (60 s in the current unit).
  subIntervalDuration->setValue (defaultDurationValue ());
  subIntervalLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Duration")), 1,
                                0);
  subIntervalLayout->addWidget (subIntervalDuration, 1, 1);

  auto *addSubIntervalButton
      = getQtObjectPtr<QPushButton> (tr ("&Add"), subIntervalGroup);
  m_addSubIntervalButton = addSubIntervalButton;
  QObject::connect (addSubIntervalButton, &QPushButton::clicked, this,
                    &MainWindowUI::addSubIntervalAction);
  subIntervalLayout->addWidget (addSubIntervalButton, 2, 0);
  auto *removeSubIntervalButton
      = getQtObjectPtr<QPushButton> (tr ("&Remove"), subIntervalGroup);
  m_removeSubIntervalButton = removeSubIntervalButton;
  removeSubIntervalButton->setEnabled (false);
  QObject::connect (removeSubIntervalButton, &QPushButton::clicked, this,
                    &MainWindowUI::removeSubIntervalAction);
  subIntervalLayout->addWidget (removeSubIntervalButton, 2, 1);
  m_subIntervalList = getQtObjectPtr<QListView> (subIntervalGroup);
  m_subIntervalListModel
      = getQtObjectPtr<QStandardItemModel> (m_subIntervalList);
  m_subIntervalList->setModel (m_subIntervalListModel);
  subIntervalLayout->addWidget (m_subIntervalList, 3, 0, 1, 2);
  intervalLayout->addWidget (subIntervalGroup);

  auto *repeatGroup
      = getQtObjectPtr<QGroupBox> (tr ("Repeats"), intervalFrame);
  auto *repeatLayout = getQtObjectPtr<QGridLayout> (repeatGroup);

  auto *repeatDetailLayout = getQtObjectPtr<QFormLayout> ();
  repeatDetailLayout->setContentsMargins (
      repeatDetailMargin, repeatDetailMargin, repeatDetailMargin,
      repeatDetailMargin);
  repeatDetailLayout->setVerticalSpacing (repeatDetailSpacing);
  m_repeatBegin = getQtObjectPtr<QComboBox> (repeatGroup);
  m_repeatEnd = getQtObjectPtr<QComboBox> (repeatGroup);
  m_repeatTimes = getQtObjectPtr<QSpinBox> (repeatGroup);
  m_repeatTimes->setRange (1, maxRepeatCount);
  repeatDetailLayout->addRow (tr ("Begin"), m_repeatBegin);
  repeatDetailLayout->addRow (tr ("End"), m_repeatEnd);
  repeatDetailLayout->addRow (tr ("Times"), m_repeatTimes);
  repeatLayout->addLayout (repeatDetailLayout, 0, 0, 1, 0);
  auto *addRepeatButton
      = getQtObjectPtr<QPushButton> (tr ("&Add"), repeatGroup);
  m_addRepeatButton = addRepeatButton;
  QObject::connect (addRepeatButton, &QPushButton::clicked, this,
                    &MainWindowUI::addRepeatAction);
  repeatLayout->addWidget (addRepeatButton, 1, 0);
  auto *removeRepeatButton
      = getQtObjectPtr<QPushButton> (tr ("&Remove"), repeatGroup);
  m_removeRepeatButton = removeRepeatButton;
  removeRepeatButton->setEnabled (false);
  QObject::connect (removeRepeatButton, &QPushButton::clicked, this,
                    &MainWindowUI::removeRepeatAction);
  repeatLayout->addWidget (removeRepeatButton, 1, 1);
  m_repeatList = getQtObjectPtr<QListView> (repeatGroup);
  m_repeatListModel = getQtObjectPtr<QStandardItemModel> (m_repeatList);
  m_repeatList->setModel (m_repeatListModel);
  repeatLayout->addWidget (m_repeatList, 2, 0, 1, 2);
  // The repeat list selection drives both the Remove button state and the
  // Begin/End/Times widgets; the handlers take no arguments, so the
  // selection payload is dropped.
  QObject::connect (m_repeatList->selectionModel (),
                    &QItemSelectionModel::selectionChanged, this,
                    &MainWindowUI::onRepeatListSelectionChanged);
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
 *       the welcome view until a selection switches it.
 */
void MainWindowUI::createRightPanel ()
{
  m_rightPanelStack = getQtObjectPtr<QStackedWidget> (m_splitter);
  m_rightPanelStack->addWidget (initialView ());
  m_rightPanelStack->addWidget (workoutPanel ());
  m_rightPanelStack->addWidget (intervalPanel ());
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

/**
 * @brief Maps a 0-based zone row to its power zone.
 *
 * @param zoneIndex The 0-based zone row index.
 * @return The corresponding 1-based Workouts::PWZ enumerator (row 0 is P1);
 *         rows are 0-based, PWZ values are 1-based.
 */
Workouts::PWZ MainWindowUI::zoneOfIndex (qsizetype zoneIndex)
{ return static_cast<Workouts::PWZ> (zoneIndex + 1); }

/**
 * @brief Opens the color chooser for a zone and applies a valid choice.
 *
 * @param zoneIndex The 0-based zone row whose color is chosen.
 * @post A valid choice is applied and persisted via applyZoneColor;
 *       cancelling leaves the color untouched.
 */
void MainWindowUI::onZoneColorClicked (qsizetype zoneIndex)
{
  const auto chosen = QColorDialog::getColor (
      m_zoneColors.getZoneColor (zoneOfIndex (zoneIndex)), this,
      tr ("Select zone color"));
  if (chosen.isValid ())
    {
      applyZoneColor (zoneIndex, chosen);
    }
}

/**
 * @brief Applies a zone color and refreshes everything that shows it.
 *
 * @param zoneIndex The 0-based zone row; indices outside the zone button
 *        list are ignored.
 * @param color The color to apply.
 * @post The color is persisted in m_zoneColors, the zone's button is
 *       restyled, the tree and chart are refreshed (they resolve their
 *       colors through the same settings), and the tree selection is
 *       restored on the selected interval's new row. The dialog-free
 *       counterpart of onZoneColorClicked; tests drive it directly.
 */
void MainWindowUI::applyZoneColor (qsizetype zoneIndex, const QColor &color)
{
  if (zoneIndex < 0
      || zoneIndex >= static_cast<qsizetype> (m_zoneColorButtons.size ()))
    {
      return;
    }
  m_zoneColors.setZoneColor (zoneOfIndex (zoneIndex), color);
  applyZoneColorStyle (
      *m_zoneColorButtons.at (static_cast<std::size_t> (zoneIndex)), color);
  refreshModelAndView ();
  // The tree rebuild drops the selection; restore it on the selected
  // interval's new row.
  if (const auto selected{ selectedInterval () }; selected)
    {
      selectItemInTree (m_workoutTreeModel->itemForInterval (*selected));
    }
}

/**
 * @brief Styles a zone color square as a flat rounded button.
 *
 * @param button The zone's color button to style.
 * @param color The color the button displays.
 * @post The button shows @p color as a rounded rectangle without a button
 *       frame, keeping the look of the former color QLabel while staying
 *       clickable.
 */
void MainWindowUI::applyZoneColorStyle (QPushButton &button,
                                        const QColor &color)
{
  button.setStyleSheet (
      QString ("background-color: %1; border-radius: 3px; border: none;")
          .arg (color.name ()));
}

/**
 * @brief Asks for a workout file and opens the selected one.
 *
 * @post The dialog starts in the documents directory and offers workout
 *       files (*.fit *.plan *.erg *.mrc); an accepted, non-empty selection
 *       is opened via openFileSelected.
 */
void MainWindowUI::openFile ()
{
  const auto defaultDir
      = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

  QFileDialog dialog (this);
  dialog.setFileMode (QFileDialog::ExistingFile);
  dialog.setNameFilter (tr ("Workout files (*.fit *.plan *.erg *.mrc)"));
  dialog.setFilter (QDir::Files | QDir::Dirs | QDir::Drives | QDir::NoDot
                    | QDir::NoDotAndDotDot);
  dialog.setDirectory (defaultDir);

  if (dialog.exec () == QDialog::Accepted)
    {
      const auto fileName{ dialog.selectedFiles ().value (0) };
      if (!fileName.isEmpty ())
        {
          openFileSelected (std::optional<QString>{ fileName });
        }
    }
}

/**
 * @brief Opens the selected workout file with validation and error dialog.
 *
 * @param selectedFile The file to open; an empty optional is ignored.
 * @post On failure a critical error dialog reports the reason and the
 *       current workout is unchanged; on success the file becomes the
 *       current workout. The injectable counterpart of the dialog-driven
 *       open action, shared by tests and production.
 */
void
MainWindowUI::openFileSelected (const std::optional<QString> &selectedFile)
{
  if (!selectedFile)
    {
      return;
    }
  const std::filesystem::path file{ selectedFile->toStdString () };
  if (const auto result{ loadWorkout (file) }; !result)
    {
      QMessageBox::critical (
          this, QObject::tr ("Error opening file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot open file. %1"))
              .arg (QString::fromStdString (result.error ())));
    }
}

/**
 * @brief Opens a workout file from disk and adopts it.
 *
 * @param file The file to read.
 * @return Success, or the library's open error propagated as unexpected.
 */
Workouts::voidReturn
MainWindowUI::loadWorkout (const std::filesystem::path &file)
{
  auto opened{ Workouts::openFile (file) };
  if (!opened)
    {
      return std::unexpected (opened.error ());
    }
  return adoptWorkout (
      std::make_unique<Workouts::Workout> (std::move (opened.value ())),
      QString::fromStdString (file.string ()));
}

/**
 * @brief Adopts a freshly opened or created workout as the current one.
 *
 * @param openedWorkout The workout to adopt; must not be null.
 * @param fileName The file the workout came from; empty for a freshly
 *        created workout.
 * @return Success, or the power-zone validation error.
 * @post On success the selections are cleared, the workout and file name
 *       are replaced, the clean state is marked, and the controls, model
 *       and view are synchronized. On failure nothing changes. An adopted
 *       workout is either freshly opened or freshly created: both start
 *       without unsaved changes.
 */
Workouts::voidReturn
MainWindowUI::adoptWorkout (std::unique_ptr<Workouts::Workout> openedWorkout,
                            QString fileName)
{
  if (openedWorkout == nullptr)
    {
      return std::unexpected ("Cannot load a null workout.");
    }
  if (const auto zoneError{ validatePowerZones (*openedWorkout) }; !zoneError)
    {
      return zoneError;
    }

  m_workoutView->clearSelection ();
  clearIntervalSelection ();
  m_workout = std::move (openedWorkout);
  m_fileName = std::move (fileName);
  // An adopted workout is either freshly opened or freshly created: both
  // start without unsaved changes.
  markClean ();
  synchronizeWorkoutControls ();
  refreshModelAndView ();
  return {};
}

/**
 * @brief Starts a fresh workout after confirmation.
 *
 * @post Without workout input nothing happens. Otherwise the user is asked
 *       to confirm erasing all current inputs; on confirmation the initial
 *       empty workout replaces the current one, clearing the intervals,
 *       the file association and the selection, and re-syncing the
 *       controls to the default units.
 */
void MainWindowUI::newWorkoutAction ()
{
  // The button is disabled without input, but a programmatic trigger can
  // still reach this slot; there is nothing to confirm or clear then.
  if (!hasWorkoutInput ())
    {
      return;
    }
  if (!confirmNewWorkout ())
    {
      return;
    }
  // An empty workout always passes the adoption validation; handle the
  // error defensively to honour the nodiscard contract.
  if (!adoptWorkout (std::make_unique<Workouts::Workout> (initialWorkoutName,
                                                          initialWorkoutNotes),
                     QString{}))
    {
      return;
    }
}

/**
 * @brief Asks the user to confirm erasing the current inputs.
 *
 * @return true only when the user answered Yes; the dialog defaults to No.
 */
bool MainWindowUI::confirmNewWorkout ()
{
  const auto answer = QMessageBox::question (
      this, QObject::tr ("New workout"),
      QObject::tr ("Do you really want to start a new Workout? "
                   "This will erase all your current inputs!"),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return answer == QMessageBox::Yes;
}

/**
 * @brief Tests whether the workout carries any input to lose.
 *
 * @return true when the workout has intervals or an open file; the New
 *         button is enabled exactly then, so a click always confirms.
 */
bool MainWindowUI::hasWorkoutInput () const
{ return !m_workout->getIntervals ().empty () || !m_fileName.isEmpty (); }

/**
 * @brief Syncs the New action's enabled state with workout input.
 *
 * @post m_newAction is enabled exactly when hasWorkoutInput holds.
 */
void MainWindowUI::updateNewActionState ()
{ m_newAction->setEnabled (hasWorkoutInput ()); }

/**
 * @brief Tests whether unsaved user changes exist on top of input to save.
 *
 * @return true when the dirty flag is set and there is workout input;
 *         metadata edits on an empty workout leave the save actions
 *         disabled, since there is nothing worth writing.
 */
bool MainWindowUI::hasUnsavedChanges () const
{ return m_dirty && hasWorkoutInput (); }

/**
 * @brief Syncs the save actions' enabled state.
 *
 * @post m_saveAction and m_saveAsAction are enabled exactly when
 *       hasUnsavedChanges holds.
 */
void MainWindowUI::updateSaveActionState ()
{
  const auto enabled{ hasUnsavedChanges () };
  m_saveAction->setEnabled (enabled);
  m_saveAsAction->setEnabled (enabled);
}

/**
 * @brief Records a user data change.
 *
 * @post m_dirty is set and the save actions follow immediately.
 */
void MainWindowUI::markDirty ()
{
  m_dirty = true;
  updateSaveActionState ();
}

/**
 * @brief Records a clean state after open, new or a successful save.
 *
 * @post m_dirty is cleared and the save actions are disabled.
 */
void MainWindowUI::markClean ()
{
  m_dirty = false;
  updateSaveActionState ();
}

/**
 * @brief Synchronizes all workout controls to the current workout.
 *
 * @post The intensity basis, the capacity spinbox, the intensity unit combo
 *       (reset to the default display unit) and the duration unit combo are
 *       re-synced with signals blocked, the plot's time axis follows the
 *       duration unit, the intensity suffixes are refreshed, and
 *       m_previousIntensityUnit tracks the resolved current unit.
 */
void MainWindowUI::synchronizeWorkoutControls ()
{
  m_intensityBasis = basisForWorkout (*m_workout);
  {
    QSignalBlocker blocker{ m_workoutTypeBox };
    m_workoutTypeBox->setCurrentIndex (
        static_cast<int> (std::to_underlying (m_intensityBasis)));
  }
  rebindCapacitySpinbox ();
  populateIntensityUnitBox ();
  {
    QSignalBlocker blocker{ m_durationUnitBox };
    // Files carry no units: reset to the default display unit.
    m_durationUnitBox->setCurrentIndex (minutesDurationUnitIndex);
  }
  // The combo reset above blocks its signal, so sync the plot directly.
  m_workoutView->setTimeAxisInMinutes (durationInMinutes ());
  m_previousIntensityUnit
      = currentIntensityUnit ().value_or (m_previousIntensityUnit);
  updateIntensitySuffixes ();
}

/**
 * @brief Determines the intensity basis a workout's content implies.
 *
 * @param workout The workout whose intensities are examined.
 * @return HeartRate when the workout carries heart-rate intensities;
 *         otherwise the window's current basis is kept.
 */
IntensityBasis
MainWindowUI::basisForWorkout (const Workouts::Workout &workout) const
{
  return collectIntensities (workout).heartRate ? IntensityBasis::HeartRate
                                                : m_intensityBasis;
}

/**
 * @brief Collects the intensity kinds a workout carries.
 *
 * @param workout The workout to inspect, sub-intervals at any depth
 *        included.
 * @return The WorkoutIntensities flags of the collected kinds; drives the
 *         workout-type sync and the save-format limits.
 */
MainWindowUI::WorkoutIntensities
MainWindowUI::collectIntensities (const Workouts::Workout &workout)
{
  WorkoutIntensities intensities;
  for (const auto &interval : workout.getIntervals ())
    {
      collectIntervalIntensities (interval, intensities);
    }
  return intensities;
}

/**
 * @brief Records one interval's intensity kind and recurses into its
 *        sub-intervals.
 *
 * @param interval The interval whose intensity kind is classified.
 * @param intensities The accumulator updated in place with the interval's
 *        kind and those of all its sub-intervals.
 */
void MainWindowUI::collectIntervalIntensities (
    const Workouts::Interval &interval,
    MainWindowUI::WorkoutIntensities &intensities)
{
  using Workouts::IntensityUnit;
  switch (interval.getIntensity ().getType ())
    {
    case IntensityUnit::Watts: intensities.watts = true; break;
    case IntensityUnit::PercentFTP: intensities.percentFtp = true; break;
    case IntensityUnit::PowerZone: intensities.powerZone = true; break;
    case IntensityUnit::HeartRateBPM:
    case IntensityUnit::PercentMaxHR:
    case IntensityUnit::HeartRateZone: intensities.heartRate = true; break;
    }
  for (const auto &subInterval : interval.getSubIntervals ())
    {
      collectIntervalIntensities (subInterval, intensities);
    }
}

/**
 * @brief Saves the current workout to its file, or asks for one first.
 *
 * @post Without a file association saveFileAs runs instead. On a successful
 *       save the clean state is marked; on failure a critical error dialog
 *       reports the reason and the workout stays dirty.
 */
void MainWindowUI::saveFile ()
{
  if (m_fileName.isEmpty ())
    {
      saveFileAs ();
      return;
    }

  std::filesystem::path file (m_fileName.toStdString ());
  if (auto retVal{ m_workout->saveFile (file) }; !retVal)
    {
      QMessageBox::critical (
          this, QObject::tr ("Error saving file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot save file. %1"))
              .arg (QString::fromStdString (retVal.error ())));
      return;
    }
  markClean ();
}

/**
 * @brief Asks for a target file and saves the workout under it.
 *
 * @post The dialog starts in the documents directory, offers only the
 *       formats the current workout can be written to (saveFileFilter), and
 *       preselects the current file name; an accepted, non-empty selection
 *       is saved via saveFileAsSelected.
 */
void MainWindowUI::saveFileAs ()
{
  const auto defaultDir
      = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

  QFileDialog dialog (this, QObject::tr ("Save workout as"));
  dialog.setFileMode (QFileDialog::AnyFile);
  dialog.setAcceptMode (QFileDialog::AcceptMode::AcceptSave);
  // Only the formats the workout can actually be written to are offered.
  dialog.setNameFilter (saveFileFilter ());
  dialog.setDirectory (defaultDir);
  if (!m_fileName.isEmpty ())
    {
      dialog.selectFile (m_fileName);
    }

  if (dialog.exec () == QDialog::Accepted)
    {
      const auto fileName{ dialog.selectedFiles ().value (0) };
      if (!fileName.isEmpty ())
        {
          saveFileAsSelected (std::optional<QString>{ fileName });
        }
    }
}

/**
 * @brief Lists the save formats the current workout can be written to.
 *
 * @return FIT and PLAN always; ERG only when the content is power-only
 *         without %FTP entries, MRC only when it is power-only without
 *         absolute watts. Heart-rate or power-zone content, and workouts
 *         mixing both power kinds, are limited to FIT and PLAN. Drives the
 *         save dialog's name filter.
 */
std::vector<SaveFileFormat> MainWindowUI::allowedSaveFormats () const
{
  const auto intensities{ collectIntensities (*m_workout) };
  std::vector<SaveFileFormat> allowed{
    SaveFileFormat::Fit,
    SaveFileFormat::Plan,
  };
  const bool powerOnly{ !intensities.heartRate && !intensities.powerZone };
  if (powerOnly && !intensities.percentFtp)
    {
      allowed.push_back (SaveFileFormat::Erg);
    }
  if (powerOnly && !intensities.watts)
    {
      allowed.push_back (SaveFileFormat::Mrc);
    }
  return allowed;
}

/**
 * @brief Builds the save dialog's name filter.
 *
 * @return One entry per allowed format (saveFormatFilterText), joined with
 *         Qt's multi-filter separator ";;".
 */
QString MainWindowUI::saveFileFilter () const
{
  QStringList filters;
  for (const auto format : allowedSaveFormats ())
    {
      filters.append (saveFormatFilterText (format));
    }
  return filters.join (QStringLiteral (";;"));
}

/**
 * @brief Builds the dialog filter text of one save format.
 *
 * @param format The file format to describe.
 * @return The translated filter entry, e.g. "FIT files (*.fit)". Every
 *         SaveFileFormat enumerator is handled; the trailing unreachable
 *         documents that no other value exists.
 */
QString MainWindowUI::saveFormatFilterText (SaveFileFormat format)
{
  switch (format)
    {
    case SaveFileFormat::Fit: return QObject::tr ("FIT files (*.fit)");
    case SaveFileFormat::Plan: return QObject::tr ("PLAN files (*.plan)");
    case SaveFileFormat::Erg: return QObject::tr ("ERG files (*.erg)");
    case SaveFileFormat::Mrc: return QObject::tr ("MRC files (*.mrc)");
    }
  // SaveFileFormat is a closed scoped enum and every format is handled
  // above, so this point is unreachable.
  std::unreachable ();
}

/**
 * @brief Saves the workout under the selected file.
 *
 * @param selectedFile The target file; an empty optional is ignored.
 * @post On success the file name is adopted and the clean state is marked;
 *       on failure a critical error dialog reports the reason.
 */
void
MainWindowUI::saveFileAsSelected (const std::optional<QString> &selectedFile)
{
  if (!selectedFile)
    {
      return;
    }
  const std::filesystem::path file{ selectedFile->toStdString () };
  if (auto result{ m_workout->saveFile (file) }; result)
    {
      m_fileName = *selectedFile;
      markClean ();
    }
  else
    {
      QMessageBox::critical (
          this, QObject::tr ("Error saving file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot save file. %1"))
              .arg (QString::fromStdString (result.error ())));
    }
}

/**
 * @brief Validates the power zones of all top-level intervals.
 *
 * @param workout The workout to validate.
 * @return Success, or the first out-of-range zone error found; sub-intervals
 *         at any depth are included via validateIntervalZones.
 */
Workouts::voidReturn
MainWindowUI::validatePowerZones (const Workouts::Workout &workout)
{
  for (const auto &interval : workout.getIntervals ())
    {
      if (const auto error{ validateIntervalZones (interval) }; !error)
        {
          return error;
        }
    }
  return {};
}

/**
 * @brief Validates one interval's power zones and recurses into its
 *        sub-intervals.
 *
 * @param interval The interval to validate.
 * @return Success, or an error naming the first out-of-range zone (valid
 *         zones are 1-7); a non-power-zone intensity is not checked.
 */
Workouts::voidReturn
MainWindowUI::validateIntervalZones (const Workouts::Interval &interval)
{
  const auto &intensity{ interval.getIntensity () };
  if (intensity.getType () == Workouts::IntensityUnit::PowerZone)
    {
      for (const auto level :
           std::array{ Workouts::Level::Low, Workouts::Level::High })
        {
          const auto zone{ intensity.getTarget (level) };
          if (zone < std::to_underlying (Workouts::PWZ::P1)
              || zone > std::to_underlying (Workouts::PWZ::P7))
            {
              return std::unexpected (
                  std::format ("Power zone {} is out of range (1-7).", zone));
            }
        }
    }
  for (const auto &subInterval : interval.getSubIntervals ())
    {
      if (const auto error{ validateIntervalZones (subInterval) }; !error)
        {
          return error;
        }
    }
  return {};
}

/**
 * @brief Drives the selection state from the tree selection.
 *
 * @post An empty selection clears the interval selection; otherwise the
 *       selected tree row's interval (or the workout root) becomes the
 *       selection and the right panel and button states follow.
 */
void MainWindowUI::onTreeSelectionChanged ()
{
  const auto indexes{ m_treeView->selectionModel ()->selectedIndexes () };
  if (indexes.isEmpty ())
    {
      clearIntervalSelection ();
      return;
    }
  auto *item{ m_workoutTreeModel->itemFromIndex (indexes.first ()) };
  selectInterval (WorkoutModel::pathOf (item), WorkoutModel::nodeType (item));
}

/**
 * @brief Drives the selection state from a plot click.
 *
 * @param interval The interval under the cursor; nullptr when the click
 *        misses, which clears the selection.
 * @post A resolvable interval is selected in the tree and becomes the
 *       selection; a null interval or an unresolvable row clears the
 *       selection instead.
 */
void MainWindowUI::onViewIntervalSelected (const Workouts::Interval *interval)
{
  if (interval == nullptr)
    {
      clearIntervalSelection ();
      return;
    }
  auto *item{ m_workoutTreeModel->itemForInterval (interval) };
  if (item == nullptr)
    {
      clearIntervalSelection ();
      return;
    }
  selectItemInTree (item);
  selectInterval (WorkoutModel::pathOf (item), WorkoutModel::nodeType (item));
}

/**
 * @brief Makes the given path and node kind the current selection.
 *
 * @param path The interval path (top-level index followed by sub-interval
 *        indices); taken by move.
 * @param nodeType The kind of the selected node.
 * @post The selection is recorded; the workout root shows the workout panel
 *       (name, notes and statistics) instead of the interval panel, an
 *       interval shows the interval panel populated from the model, and the
 *       button states are refreshed.
 */
void MainWindowUI::selectInterval (std::vector<std::size_t> path,
                                   NodeType nodeType)
{
  m_selectedPath = std::move (path);
  m_selectedNodeType = nodeType;

  if (nodeType == NodeType::WorkoutType)
    {
      // The workout root: show the workout panel (name, notes and
      // statistics) instead of the interval panel.
      populateWorkoutPanel ();
      m_rightPanelStack->setCurrentIndex (workoutPanelIndex);
    }
  else
    {
      const auto interval{ m_workout->intervalAt (m_selectedPath) };
      if (interval)
        {
          populateIntervalPanel (interval.value ());
        }
      m_rightPanelStack->setCurrentIndex (intervalPanelIndex);
    }
  updateButtonStates ();
}

/**
 * @brief Clears the selection and returns to the initial view.
 *
 * @post The path is cleared, the node kind resets to the workout root, the
 *       panel stack shows the initial view, and the button states are
 *       refreshed.
 */
void MainWindowUI::clearIntervalSelection ()
{
  m_selectedPath.clear ();
  m_selectedNodeType = NodeType::WorkoutType;
  m_rightPanelStack->setCurrentIndex (initialViewIndex);
  updateButtonStates ();
}

/**
 * @brief Selects a tree row for its model item.
 *
 * @param item The item to select; nullptr is ignored.
 * @post When @p item is valid, its row becomes the tree's sole selection
 *       (clear-and-select, whole rows).
 */
void MainWindowUI::selectItemInTree (QStandardItem *item)
{
  if (item == nullptr)
    {
      return;
    }
  const auto index{ m_workoutTreeModel->indexFromItem (item) };
  m_treeView->selectionModel ()->select (
      index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
}

/**
 * @brief Selects a top-level tree row by index.
 *
 * @param row The 0-based top-level interval row.
 * @post When the row's index is valid, it becomes the tree's sole selection;
 *       an invalid index is ignored.
 */
void MainWindowUI::selectTopLevelRow (std::size_t row)
{
  const auto index{ m_workoutTreeModel->intervalIndex (row) };
  if (index.isValid ())
    {
      m_treeView->selectionModel ()->select (
          index,
          QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
}

/**
 * @brief Fills the interval panel from the selected interval.
 *
 * @param interval The interval to display; nullptr is ignored.
 * @post The intensity spinbox shows the interval's low target converted to
 *       the current global unit and clamped, the duration spinbox shows the
 *       duration in the current display unit, and the sub-interval list and
 *       repeat controls are populated. The m_populatingFields guard keeps
 *       the value-changed handlers from writing the populated values back.
 */
void MainWindowUI::populateIntervalPanel (Workouts::Interval *interval)
{
  if (interval == nullptr)
    {
      return;
    }
  m_populatingFields = true;

  // Units are workout-wide: convert the interval's intensity into the
  // current global unit through the workoutlib getters.
  auto intensity{ interval->getIntensity () };
  const auto rawTarget{ intensity.getTarget (Workouts::Level::Low) };
  const auto unit{ currentIntensityUnit () };
  const auto displayedIntensity
      = unit ? convertIntensityToUnit (intensity, *unit).value_or (rawTarget)
             : rawTarget;
  m_intensityValue->setValue (std::clamp<int> (
      static_cast<int> (displayedIntensity), 1, intensityMaxValue));

  // Duration display follows the global duration unit; the model always
  // stores seconds.
  const bool inMinutes{ durationInMinutes () };
  const auto seconds{ interval->getDuration ().count () };
  m_durationValue->setValue (inMinutes ? static_cast<double> (seconds)
                                             / secondsPerMinute
                                       : static_cast<double> (seconds));

  populateSubIntervalList (interval);
  populateRepeatControls (interval);
  m_populatingFields = false;
}

/**
 * @brief Fills the workout panel from the workout.
 *
 * @post The name and notes editors show the workout's name and notes, and
 *       the statistics labels are refreshed. The guard keeps textChanged
 *       from writing the populated values back into the workout.
 */
void MainWindowUI::populateWorkoutPanel ()
{
  m_populatingFields = true;
  m_workoutNameEdit->setText (QString::fromStdString (m_workout->getName ()));
  m_workoutNotesEdit->setPlainText (
      QString::fromStdString (m_workout->getNotes ()));
  m_populatingFields = false;
  updateWorkoutStatistics ();
}

/**
 * @brief Writes the name edit back to the workout.
 *
 * @param name The new workout name.
 * @post Runs only for user edits (population is guarded): the workout's name
 *       is updated, the tree root row is kept in sync, and the dirty state
 *       is marked.
 */
void MainWindowUI::onWorkoutNameChanged (const QString &name)
{
  if (m_populatingFields)
    {
      return;
    }
  m_workout->setName (name.toStdString ());
  if (auto *root{ m_workoutTreeModel->workoutItem () }; root != nullptr)
    {
      root->setText (name);
    }
  markDirty ();
}

/**
 * @brief Writes the notes edit back to the workout.
 *
 * @post Runs only for user edits (population is guarded): the workout's
 *       notes are updated and the dirty state is marked.
 */
void MainWindowUI::onWorkoutNotesChanged ()
{
  if (m_populatingFields)
    {
      return;
    }
  m_workout->setNotes (m_workoutNotesEdit->toPlainText ().toStdString ());
  markDirty ();
}

/**
 * @brief Refreshes the statistics labels from the workout.
 *
 * @post The duration label always shows the total duration as HH:MM:SS;
 *       TSS and intensity factor stay placeholders ("—") while the library
 *       cannot compute them (heart-rate workout, empty workout).
 */
void MainWindowUI::updateWorkoutStatistics ()
{
  m_statDurationLabel->setText (
      formatDuration (m_workout->getTotalDuration ()));

  const auto tss{ m_workout->getTSS () };
  m_statTssLabel->setText (tss ? QString::number (tss.value ())
                               : QStringLiteral ("—"));

  const auto intensityFactor{ m_workout->getIntensityFactor () };
  m_statIntensityFactorLabel->setText (
      intensityFactor ? QString::number (intensityFactor.value (), 'f',
                                         intensityFactorDecimals)
                      : QStringLiteral ("—"));
}

/**
 * @brief Formats a duration as HH:MM:SS.
 *
 * @param duration The duration to format.
 * @return The duration as "HH:MM:SS", the format the statistics labels use.
 */
QString MainWindowUI::formatDuration (std::chrono::seconds duration)
{
  const auto totalSeconds{ duration.count () };
  const auto hours{ totalSeconds / secondsPerHour };
  const auto minutes{ (totalSeconds % secondsPerHour) / secondsPerMinute };
  const auto seconds{ totalSeconds % secondsPerMinute };
  return QString::fromStdString (
      std::format ("{:02}:{:02}:{:02}", hours, minutes, seconds));
}

/**
 * @brief Lists the selected interval's sub-intervals in the panel's list view.
 *
 * @param interval The interval whose sub-intervals are listed; nullptr
 *        clears the list.
 * @post The list holds one non-editable entry per sub-interval.
 */
void MainWindowUI::populateSubIntervalList (const Workouts::Interval *interval)
{
  m_subIntervalListModel->clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &subIntervals{ interval->getSubIntervals () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      QStandardItem *item
          = new QStandardItem (tr ("Sub-interval %1").arg (index + 1));
      item->setEditable (false);
      m_subIntervalListModel->appendRow (item);
    }
}

/**
 * @brief Populates the repeat boundary combos and resets the times.
 *
 * @param interval The interval whose sub-intervals become boundary anchors.
 * @post The parent interval is always a valid anchor (index -1) and offered
 *       first, followed by one entry per sub-interval; the item data carries
 *       the anchor index that Repeat::begin/end expect, the times spinbox is
 *       reset to defaultRepeatTimes, and the repeat list is populated.
 */
void MainWindowUI::populateRepeatControls (Workouts::Interval *interval)
{
  m_repeatBegin->clear ();
  m_repeatEnd->clear ();
  const auto parentText{ tr ("Parent interval") };
  m_repeatBegin->addItem (parentText, parentRepeatIndex);
  m_repeatEnd->addItem (parentText, parentRepeatIndex);
  const auto &subIntervals{ interval->getSubIntervals () };
  for (std::size_t index{ 0 }; index < subIntervals.size (); ++index)
    {
      const auto text{ tr ("Sub-interval %1").arg (index + 1) };
      m_repeatBegin->addItem (text, static_cast<int> (index));
      m_repeatEnd->addItem (text, static_cast<int> (index));
    }
  m_repeatTimes->setValue (defaultRepeatTimes);
  populateRepeatList (interval);
}

/**
 * @brief Lists the selected interval's repeats.
 *
 * @param interval The interval whose repeats are listed; nullptr clears the
 *        list.
 * @post The list holds one non-editable entry per repeat, in the workout's
 *       repeat order, so the selected row is the repeat's index.
 */
void MainWindowUI::populateRepeatList (const Workouts::Interval *interval)
{
  m_repeatListModel->clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &repeats{ interval->getRepeats () };
  for (const auto &repeat : repeats)
    {
      auto *item{ new QStandardItem (tr ("Repeat %0x").arg (repeat.times)) };
      item->setEditable (false);
      m_repeatListModel->appendRow (item);
    }
}

/**
 * @brief Tests whether the repeat list has a selection.
 *
 * @return true when the repeat list exists and has a selection; false when
 *         either is missing.
 */
bool MainWindowUI::hasRepeatSelection () const
{
  if (m_repeatList == nullptr)
    {
      return false;
    }
  const auto *selection{ m_repeatList->selectionModel () };
  return selection != nullptr && selection->hasSelection ();
}

/**
 * @brief Syncs the panel's add/remove button states to the selection.
 *
 * @post The top-level remove is enabled only for a single selected interval,
 *       the sub-interval remove only for a nested selection (path length
 *       >= 2), and the add buttons only for a selected interval; the repeat
 *       remove additionally requires a repeat list selection.
 */
void MainWindowUI::updateButtonStates ()
{
  const bool isInterval{ m_selectedNodeType == NodeType::IntervalType };
  m_removeIntervalAction->setEnabled (isInterval
                                      && m_selectedPath.size () == 1);
  m_removeSubIntervalButton->setEnabled (isInterval
                                         && m_selectedPath.size () >= 2);
  m_addSubIntervalButton->setEnabled (isInterval);
  m_addRepeatButton->setEnabled (isInterval);
  m_removeRepeatButton->setEnabled (isInterval && hasRepeatSelection ());
}

/**
 * @brief Mirrors the selected repeat row into the panel controls.
 *
 * @post When an interval is selected and a repeat row is selected, the
 *       boundary combos and times spinbox mirror that repeat's anchors and
 *       count; the list rows follow the workout's repeat order, so the
 *       selected row is the repeat's index. The button states are refreshed
 *       in every case.
 */
void MainWindowUI::onRepeatListSelectionChanged ()
{
  const auto selected{ selectedInterval () };
  if (selected && hasRepeatSelection ())
    {
      const auto *selection{ m_repeatList->selectionModel () };
      const auto indexes{ selection->selectedIndexes () };
      const auto row{ indexes.first ().row () };
      const auto rowIndex{ static_cast<std::size_t> (row) };
      const auto &repeats{ (*selected)->getRepeats () };
      if (rowIndex < repeats.size ())
        {
          applyRepeatToControls (repeats.at (rowIndex));
        }
    }
  updateButtonStates ();
}

/**
 * @brief Selects the combo item carrying a repeat boundary anchor.
 *
 * @param box The boundary combo to update.
 * @param anchor The anchor index stored in the repeat's boundary.
 * @post The combo selects the item carrying @p anchor; an anchor missing
 *       from the combos (a sub-interval removed after the repeat was
 *       stored) falls back to the parent, which is always offered first.
 */
void MainWindowUI::selectRepeatAnchor (QComboBox &box, std::ptrdiff_t anchor)
{
  const int row{ box.findData (static_cast<int> (anchor)) };
  box.setCurrentIndex (row >= 0 ? row : firstBoundaryComboRow);
}

/**
 * @brief Writes a stored repeat's boundaries and times into the panel widgets.
 *
 * @param repeat The repeat to mirror.
 * @post The boundary combos select the items carrying the repeat's anchors
 *       and the times spinbox shows the repeat count.
 */
void MainWindowUI::applyRepeatToControls (const Workouts::Repeat &repeat)
{
  selectRepeatAnchor (*m_repeatBegin, repeat.begin);
  selectRepeatAnchor (*m_repeatEnd, repeat.end);
  m_repeatTimes->setValue (static_cast<int> (repeat.times));
}

/**
 * @brief Writes the capacity spinbox value to the workout's capacity.
 *
 * @param value The new capacity (FTP watts or max heart rate bpm).
 * @post Runs only for user edits (m_rebindingCapacity guards the rebound).
 *       In heart-rate mode the max heart rate is set and the intensity unit
 *       combo is rebuilt when heart-rate units become (un)available with it;
 *       in power mode the FTP is set. The dirty state is marked and the
 *       model and view are refreshed.
 */
void MainWindowUI::onCapacityChanged (int value)
{
  if (m_rebindingCapacity)
    {
      return;
    }
  if (m_intensityBasis == IntensityBasis::HeartRate)
    {
      Workouts::Workout::setMaxHeartRate (static_cast<std::uint8_t> (value));
      // Heart-rate units become available (or unavailable) with the
      // max heart rate; rebuild the unit combo when that state flips.
      const bool unitsAvailable{ Workouts::Workout::getMaxHeartRate () > 0 };
      if (unitsAvailable != (m_intensityUnitBox->count () > 0))
        {
          populateIntensityUnitBox ();
        }
    }
  else
    {
      Workouts::Workout::setFtp (static_cast<std::uint16_t> (value));
    }
  markDirty ();
  refreshModelAndView ();
}

/**
 * @brief Switches the workout's intensity basis.
 *
 * @post An unchanged basis is a no-op. Switching to a different basis erases
 *       the existing intervals after confirmation (declining reverts the
 *       combo); the selection is cleared, the dirty state is marked, the
 *       model and view are refreshed, the capacity spinbox is rebound, the
 *       intensity unit combo is rebuilt, and the sub-interval input is reset
 *       to the default intensity (it belonged to the old basis' units).
 */
void MainWindowUI::onWorkoutTypeChanged ()
{
  const auto basis = static_cast<IntensityBasis> (
      m_workoutTypeBox->currentData ().toUInt ());
  if (basis == m_intensityBasis)
    {
      return;
    }
  // Switching the basis invalidates existing intervals (they carry the
  // other basis' units), so ask before erasing them.
  if (!m_workout->getIntervals ().empty ()
      && !confirmWorkoutTypeChange (basis))
    {
      // Declined: revert the combo. The re-entrant handler call sees the
      // unchanged basis and returns early, so no guard is needed.
      m_workoutTypeBox->setCurrentIndex (
          static_cast<int> (std::to_underlying (m_intensityBasis)));
      return;
    }
  m_intensityBasis = basis;
  m_workout->setIntervals (Workouts::Intervals{});
  // Erasing the old intervals is an unsaved change; an empty workout
  // still leaves the save actions disabled via hasWorkoutInput.
  markDirty ();
  clearIntervalSelection ();
  refreshModelAndView ();
  rebindCapacitySpinbox ();
  populateIntensityUnitBox ();
  // The sub-interval input belonged to the old basis' units; reset it.
  m_subIntervalIntensity->setValue (defaultIntensity);
}

/**
 * @brief Asks the user to confirm switching the intensity basis.
 *
 * @param basis The basis the workout would switch to.
 * @return true only when the user answered Yes; the dialog names the target
 *         basis and defaults to No.
 */
bool MainWindowUI::confirmWorkoutTypeChange (IntensityBasis basis)
{
  const auto basisName = basis == IntensityBasis::HeartRate
                             ? QObject::tr ("heart rate")
                             : QObject::tr ("power");
  const auto answer = QMessageBox::question (
      this, QObject::tr ("Change workout type"),
      QObject::tr ("Do you really want to change to a %1 based Workout? "
                   "This will erase all your current inputs!")
          .arg (basisName),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return answer == QMessageBox::Yes;
}

/**
 * @brief Re-points the capacity spinbox at the current basis' capacity.
 *
 * @post The label, suffix, range and value follow the basis (max heart rate
 *       in heart-rate mode, FTP in power mode); the rebound setValue is
 *       suppressed via m_rebindingCapacity so it does not write back to the
 *       workout.
 */
void MainWindowUI::rebindCapacitySpinbox ()
{
  m_rebindingCapacity = true;
  if (m_intensityBasis == IntensityBasis::HeartRate)
    {
      m_capacityLabel->setText (QObject::tr ("Max HR: "));
      m_ftpSpinBox->setSuffix (QObject::tr (" bpm"));
      m_ftpSpinBox->setRange (heartRateMinBpm, heartRateMaxBpm);
      m_ftpSpinBox->setValue (
          static_cast<int> (Workouts::Workout::getMaxHeartRate ()));
    }
  else
    {
      m_capacityLabel->setText (QObject::tr ("FTP: "));
      m_ftpSpinBox->setSuffix (QObject::tr (" watts"));
      m_ftpSpinBox->setRange (ftpMinWatts, ftpMaxWatts);
      m_ftpSpinBox->setValue (static_cast<int> (Workouts::Workout::getFtp ()));
    }
  m_rebindingCapacity = false;
}

/**
 * @brief Rebuilds the intensity unit combo for the current basis.
 *
 * @post Power mode offers watts, %FTP and power zone with %FTP selected as
 *       the default intensity unit; heart-rate mode offers the heart-rate
 *       units only once a max heart rate is set. Signals are blocked so the
 *       rebuild does not masquerade as a user unit change (which would
 *       convert and write back the fields); the intensity suffixes are
 *       refreshed and m_previousIntensityUnit tracks the resolved current
 *       unit (the sub-interval input now represents it).
 */
void MainWindowUI::populateIntensityUnitBox ()
{
  m_intensityUnitBox->blockSignals (true);
  m_intensityUnitBox->clear ();
  const auto addUnit
      = [this] (Workouts::IntensityUnit unit, const QString &text)
    {
      m_intensityUnitBox->addItem (
          text, QVariant::fromValue (std::to_underlying (unit)));
    };
  if (m_intensityBasis == IntensityBasis::Power)
    {
      addUnit (Workouts::IntensityUnit::Watts, QObject::tr ("Watts"));
      addUnit (Workouts::IntensityUnit::PercentFTP, QObject::tr ("\% FTP"));
      addUnit (Workouts::IntensityUnit::PowerZone, QObject::tr ("Power Zone"));
      // Percent FTP is the default intensity unit for power workouts;
      // the item was just added, so findData always resolves it.
      m_intensityUnitBox->setCurrentIndex (
          m_intensityUnitBox->findData (QVariant::fromValue (
              std::to_underlying (Workouts::IntensityUnit::PercentFTP))));
    }
  else if (Workouts::Workout::getMaxHeartRate () > 0)
    {
      addUnit (Workouts::IntensityUnit::HeartRateBPM,
               QObject::tr ("Heart Rate"));
      addUnit (Workouts::IntensityUnit::PercentMaxHR,
               QObject::tr ("\% Max Heart Rate"));
      addUnit (Workouts::IntensityUnit::HeartRateZone,
               QObject::tr ("Heart Rate Zone"));
    }
  m_intensityUnitBox->blockSignals (false);
  updateIntensitySuffixes ();
  // The sub-interval input now represents the new current unit.
  m_previousIntensityUnit
      = currentIntensityUnit ().value_or (m_previousIntensityUnit);
}

/**
 * @brief Updates the intensity spinboxes' unit suffixes.
 *
 * @post The interval and sub-interval intensity spinboxes show the unit
 *       combo's current text as suffix, when those widgets exist.
 */
void MainWindowUI::updateIntensitySuffixes ()
{
  const auto unitText{ m_intensityUnitBox->currentText () };
  if (m_intensityValue != nullptr)
    {
      m_intensityValue->setSuffix (" " + unitText);
    }
  if (m_subIntervalIntensity != nullptr)
    {
      m_subIntervalIntensity->setSuffix (" " + unitText);
    }
}

/**
 * @brief Reads the intensity unit selected in the unit combo.
 *
 * @return The selected Workouts::IntensityUnit, or nullopt when the combo's
 *         current item carries no valid data.
 */
std::optional<Workouts::IntensityUnit> MainWindowUI::currentIntensityUnit ()
{
  const auto data{ m_intensityUnitBox->currentData () };
  if (!data.isValid ())
    {
      return std::nullopt;
    }
  return static_cast<Workouts::IntensityUnit> (data.toUInt ());
}

/**
 * @brief Handles a user intensity unit change.
 *
 * @post The intensity suffixes are refreshed; when the combo carries a unit,
 *       the selected interval's intensity and the sub-interval input are
 *       converted to it, and m_previousIntensityUnit tracks the new unit.
 */
void MainWindowUI::onIntensityUnitChanged ()
{
  updateIntensitySuffixes ();
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  convertSelectedIntensityToUnit (*unit);
  convertSubIntensityInputToUnit (*unit);
  m_previousIntensityUnit = *unit;
}

/**
 * @brief Converts the selected interval's intensity to a new unit.
 *
 * @param unit The unit to convert the interval's intensity to.
 * @post Without a selection or without a convertible intensity nothing
 *       changes. Otherwise the low and high targets are converted via the
 *       workoutlib getters, clamped to the spinbox range, written back to
 *       the model in the new unit, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void
MainWindowUI::convertSelectedIntensityToUnit (Workouts::IntensityUnit unit)
{
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  auto intensity{ interval->getIntensity () };
  const auto convertedLow
      = convertIntensityToUnit (intensity, unit, Workouts::Level::Low);
  const auto convertedHigh
      = convertIntensityToUnit (intensity, unit, Workouts::Level::High);
  if (!convertedLow || !convertedHigh)
    {
      return;
    }
  const auto clampedLow = std::clamp<int> (static_cast<int> (*convertedLow), 1,
                                           intensityMaxValue);
  const auto clampedHigh = std::clamp<int> (static_cast<int> (*convertedHigh),
                                            1, intensityMaxValue);
  m_populatingFields = true;
  m_intensityValue->setValue (clampedLow);
  m_populatingFields = false;
  interval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (clampedLow),
                               static_cast<std::uint16_t> (clampedHigh) },
      unit });
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Converts the sub-interval input value from the previous unit.
 *
 * @param unit The unit to convert the input value to.
 * @post No write-back path: the input only feeds addSubIntervalAction. When
 *       the conversion fails the input is unchanged; otherwise it is clamped
 *       to the spinbox range.
 */
void
MainWindowUI::convertSubIntensityInputToUnit (Workouts::IntensityUnit unit)
{
  auto intensity = Workouts::Intensity{
    Workouts::IntensityPair{
        static_cast<std::uint16_t> (m_subIntervalIntensity->value ()),
        static_cast<std::uint16_t> (m_subIntervalIntensity->value ()) },
    m_previousIntensityUnit
  };
  const auto converted{ convertIntensityToUnit (intensity, unit) };
  if (!converted)
    {
      return;
    }
  m_subIntervalIntensity->setValue (
      std::clamp<int> (static_cast<int> (*converted), 1, intensityMaxValue));
}

/**
 * @brief Converts an intensity's target into a unit via the workoutlib
 * getters.
 *
 * @param intensity The intensity to read the target from.
 * @param unit The unit to convert into.
 * @param level The target level to read; defaults to Low on the declaration.
 * @return The converted value, or unexpected when the library cannot
 *         convert. Every IntensityUnit is handled; the trailing unreachable
 *         documents that no other value exists, avoiding a misleading
 *         "unknown unit" error path that can never occur.
 */
Workouts::uintReturn
MainWindowUI::convertIntensityToUnit (Workouts::Intensity &intensity,
                                      Workouts::IntensityUnit unit,
                                      Workouts::Level level)
{
  using namespace Workouts;
  switch (unit)
    {
    case IntensityUnit::Watts: return intensity.getWatts (level);
    case IntensityUnit::PercentFTP: return intensity.getPercentFTP (level);
    case IntensityUnit::PowerZone: return intensity.getPowerZone (level);
    case IntensityUnit::HeartRateBPM: return intensity.getHeartRateBPM (level);
    case IntensityUnit::PercentMaxHR: return intensity.getPercentMaxHR (level);
    case IntensityUnit::HeartRateZone:
      return intensity.getHeartRateZone (level);
    }
  // IntensityUnit is a closed scoped enum and every unit is handled above,
  // so this point is unreachable. std::unreachable documents that without
  // a misleading "unknown unit" error path that can never occur.
  std::unreachable ();
}

/**
 * @brief Resolves the currently selected interval.
 *
 * @return The selected interval, or nullopt when the selection is not an
 *         interval or the path no longer resolves in the workout.
 */
std::optional<Workouts::Interval *> MainWindowUI::selectedInterval ()
{
  if (m_selectedPath.empty () || m_selectedNodeType != NodeType::IntervalType)
    {
      return std::nullopt;
    }
  const auto interval{ m_workout->intervalAt (m_selectedPath) };
  if (!interval)
    {
      return std::nullopt;
    }
  return interval.value ();
}

/**
 * @brief Writes the intensity spinbox value to the selected interval.
 *
 * @param value The new low intensity target in the current unit.
 * @post Runs only for user edits on a selected interval; population and
 *       transient zero values are guarded (zero is outside the editor's
 *       range and would draw a zero-height interval). Otherwise the low
 *       target is written in the current unit keeping the high target, the
 *       dirty state is marked, the model and view are refreshed, and the
 *       interval's tree row is re-selected.
 */
void MainWindowUI::onIntensityChanged (int value)
{
  // Clearing a spinbox can transiently report zero on some Qt versions.
  // Zero is outside the editor's range and would draw a zero-height
  // interval.
  if (m_populatingFields || value <= 0 || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  const auto highTarget
      = interval->getIntensity ().getTarget (Workouts::Level::High);
  interval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (value),
                               highTarget },
      *unit });
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Switches the duration display unit between seconds and minutes.
 *
 * @post The duration and sub-interval spinboxes are reconfigured (range,
 *       decimals, suffix) and their shown values are converted (45 s <->
 *       0.75 min); the model always stores seconds. The plot's time axis
 *       follows the new unit.
 */
void MainWindowUI::onDurationUnitChanged ()
{
  const bool inMinutes{ durationInMinutes () };
  const double previousDuration{ m_durationValue->value () };
  const double previousSubDuration{ m_subIntervalDuration->value () };
  m_populatingFields = true;
  configureDurationSpinbox (*m_durationValue, inMinutes);
  configureDurationSpinbox (*m_subIntervalDuration, inMinutes);
  m_durationValue->setValue (inMinutes ? previousDuration / secondsPerMinute
                                       : previousDuration * secondsPerMinute);
  m_subIntervalDuration->setValue (
      inMinutes ? previousSubDuration / secondsPerMinute
                : previousSubDuration * secondsPerMinute);
  m_populatingFields = false;
  m_workoutView->setTimeAxisInMinutes (inMinutes);
}

/**
 * @brief Tests whether the duration unit is minutes.
 *
 * @return true when the duration unit combo selects the minutes entry.
 */
bool MainWindowUI::durationInMinutes () const
{ return m_durationUnitBox->currentIndex () == minutesDurationUnitIndex; }

/**
 * @brief Computes the panel's default duration value.
 *
 * @return defaultDurationSeconds (60 s) displayed in the current unit
 *         (1.00 min with the default minutes unit).
 */
double MainWindowUI::defaultDurationValue () const
{
  return durationInMinutes ()
             ? static_cast<double> (defaultDurationSeconds) / secondsPerMinute
             : static_cast<double> (defaultDurationSeconds);
}

/**
 * @brief Configures a duration spinbox for a display unit.
 *
 * @param spinbox The spinbox to configure.
 * @param inMinutes true for minutes (minDurationMinutes to
 *        maxDurationMinutes, durationMinuteDecimals decimals, " min"
 *        suffix); false for seconds (1 to maxDurationSeconds, 0 decimals,
 *        " sec" suffix).
 * @post The spinbox's range, decimals and suffix match @p inMinutes.
 */
void MainWindowUI::configureDurationSpinbox (QDoubleSpinBox &spinbox,
                                             bool inMinutes)
{
  if (inMinutes)
    {
      spinbox.setRange (minDurationMinutes, maxDurationMinutes);
      spinbox.setDecimals (durationMinuteDecimals);
      spinbox.setSuffix (QStringLiteral (" min"));
    }
  else
    {
      spinbox.setRange (1, maxDurationSeconds);
      spinbox.setDecimals (0);
      spinbox.setSuffix (QStringLiteral (" sec"));
    }
}

/**
 * @brief Writes the duration spinbox value to the selected interval.
 *
 * @param value The new duration in the current display unit.
 * @post Runs only for user edits on a selected interval (population is
 *       guarded). The value is converted to seconds (the model unit),
 *       written to the interval, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void MainWindowUI::onDurationChanged (double value)
{
  if (m_populatingFields || m_selectedPath.empty ()
      || m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const bool inMinutes{ durationInMinutes () };
  const auto seconds = inMinutes ? std::lround (value * secondsPerMinute)
                                 : static_cast<long long> (value);
  interval->setDuration (std::chrono::seconds (seconds));
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Appends a top-level interval with the default values.
 *
 * @post Without a resolvable intensity unit nothing happens. Otherwise a new
 *       interval with the default intensity in the current unit and the
 *       default duration is appended, the dirty state is marked, the model
 *       and view are refreshed, and the new row is selected.
 */
void MainWindowUI::addTopLevelIntervalAction ()
{
  using namespace Workouts;
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  m_workout->addInterval (Interval{
      Intensity{ IntensityPair{ defaultIntensity, defaultIntensity }, *unit },
      std::chrono::seconds (defaultDurationSeconds) });
  markDirty ();
  refreshModelAndView ();
  selectTopLevelRow (m_workout->getIntervals ().size () - 1);
}

/**
 * @brief Removes the selected top-level interval.
 *
 * @post Only a single selected top-level interval is removed; other
 *       selections are ignored. On removal the dirty state is marked, the
 *       model and view are refreshed, and the selection is cleared.
 */
void MainWindowUI::removeTopLevelIntervalAction ()
{
  if (m_selectedNodeType != NodeType::IntervalType
      || m_selectedPath.size () != 1)
    {
      return;
    }
  const auto interval{ m_workout->intervalAt (m_selectedPath) };
  if (!interval)
    {
      return;
    }
  auto *target{ interval.value () };
  // removeIntervals takes a half-open iterator range; step past the
  // removed interval with the iterator's own increment rather than raw
  // pointer arithmetic.
  auto first{ Workouts::Intervals::iterator{ target } };
  auto last{ first };
  ++last;
  m_workout->removeIntervals (first, last);
  markDirty ();
  refreshModelAndView ();
  clearIntervalSelection ();
}

/**
 * @brief Appends a sub-interval built from the panel's inputs.
 *
 * @post Without a selected interval or a resolvable intensity unit nothing
 *       happens. Otherwise a sub-interval with the input intensity in the
 *       current unit and the input duration (converted to seconds) is added
 *       to the selected interval, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void MainWindowUI::addSubIntervalAction ()
{
  using namespace Workouts;
  if (m_selectedNodeType != NodeType::IntervalType)
    {
      return;
    }
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  const bool inMinutes{ durationInMinutes () };
  const auto seconds
      = inMinutes
            ? std::lround (m_subIntervalDuration->value () * secondsPerMinute)
            : static_cast<long long> (m_subIntervalDuration->value ());
  interval->addSubInterval (Interval{
      Intensity{
          IntensityPair{
              static_cast<std::uint16_t> (m_subIntervalIntensity->value ()),
              static_cast<std::uint16_t> (m_subIntervalIntensity->value ()) },
          *unit },
      std::chrono::seconds (seconds) });
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Removes the selected sub-interval.
 *
 * @post Only a nested selection (path length >= 2) removes a sub-interval;
 *       other selections are ignored. The index is resolved from the
 *       selection, so removal cannot fail (handled defensively to honour the
 *       nodiscard contract). On removal the dirty state is marked, the model
 *       and view are refreshed, and the selection is cleared.
 */
void MainWindowUI::removeSubIntervalAction ()
{
  if (m_selectedNodeType != NodeType::IntervalType
      || m_selectedPath.size () < 2)
    {
      return;
    }
  auto parentPath{ m_selectedPath };
  parentPath.pop_back ();
  const std::size_t subIndex{ m_selectedPath.back () };
  const auto parent{ m_workout->intervalAt (parentPath) };
  if (!parent)
    {
      return;
    }
  // The index was just resolved from the selection, so removal cannot fail;
  // handle the error defensively to honour the nodiscard contract.
  if (const auto removed{ parent.value ()->removeSubInterval (subIndex) };
      !removed)
    {
      return;
    }
  markDirty ();
  refreshModelAndView ();
  clearIntervalSelection ();
}

/**
 * @brief Adds the panel-configured repeat to the selected interval.
 *
 * @post Without a selection nothing happens. The boundary anchors come from
 *       the combos' item data: -1 is the parent interval, 0.. are
 *       sub-interval indices. A begin above end would make the library
 *       throw, so such a selection is ignored (the combos only offer anchors
 *       within the interval's sub-interval range). Otherwise the repeat is
 *       added, the dirty state is marked, the model and view are refreshed,
 *       and the interval is re-selected so the panel reflects the new
 *       repeat.
 */
void MainWindowUI::addRepeatAction ()
{
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto begin{ m_repeatBegin->currentData ().toInt () };
  const auto end{ m_repeatEnd->currentData ().toInt () };
  const auto times{ static_cast<unsigned int> (m_repeatTimes->value ()) };
  // A begin above end would make the library throw; ignore such a
  // selection instead. The combos only offer anchors within the
  // interval's sub-interval range, so no further validation is needed.
  if (begin > end)
    {
      return;
    }
  interval->addRepeat (Workouts::Repeat{
      .begin = begin,
      .end = end,
      .times = times,
  });
  markDirty ();
  refreshModelAndView ();
  // Re-select the interval so the panel reflects the new repeat.
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Removes the repeat selected in the panel's repeat list.
 *
 * @post Without a selection or a repeat list selection nothing happens.
 *       The list rows follow the workout's repeat order, so the row is the
 *       repeat's index; removeRepeat throws on an invalid index and the
 *       bounds check rules that out. On removal the dirty state is marked,
 *       the model and view are refreshed, and the interval is re-selected so
 *       the panel reflects the removal.
 */
void MainWindowUI::removeRepeatAction ()
{
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  auto *const selection{ m_repeatList->selectionModel () };
  if (selection == nullptr || !selection->hasSelection ())
    {
      return;
    }
  const auto indexes{ selection->selectedIndexes () };
  if (indexes.isEmpty ())
    {
      return;
    }
  // The list rows follow the workout's repeat order, so the row is the
  // repeat's index. removeRepeat throws on an invalid index; the bounds
  // check rules that out.
  const auto rowIndex{ indexes.first ().row () };
  const auto repeatIndex{ static_cast<std::size_t> (rowIndex) };
  if (repeatIndex >= interval->getRepeats ().size ())
    {
      return;
    }
  interval->removeRepeat (static_cast<std::ptrdiff_t> (repeatIndex));
  markDirty ();
  refreshModelAndView ();
  // Re-select the interval so the panel reflects the removal.
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Reloads the tree and plot from the current workout.
 *
 * @post Both views show the current workout, the New button's state stays in
 *       sync with the input existence, the save actions follow the dirty
 *       state (recorded via markDirty, reset via markClean), and the
 *       statistics labels are refreshed. Every data change funnels through
 *       here.
 */
void MainWindowUI::refreshModelAndView ()
{
  m_workoutTreeModel->reload (m_workout.get ());
  m_workoutView->reload (m_workout.get ());
  // Every data change funnels through here, so the New button's state
  // stays in sync with the input existence.
  updateNewActionState ();
  // The save actions follow the dirty state, which mutations record via
  // markDirty and adopt/save reset via markClean.
  updateSaveActionState ();
  // The statistics labels follow every data change as well.
  updateWorkoutStatistics ();
}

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
 * @brief Test-only observability accessor: the TSS statistics label.
 *
 * @param window The window to observe.
 * @return The TSS statistics label; assigned during construction.
 */
QLabel *MainWindowUITests::statTssLabel (MainWindowUI &window)
{ return window.m_statTssLabel; }

/**
 * @brief Test-only observability accessor: the intensity factor label.
 *
 * @param window The window to observe.
 * @return The intensity factor statistics label; assigned during
 *         construction.
 */
QLabel *MainWindowUITests::statIntensityFactorLabel (MainWindowUI &window)
{ return window.m_statIntensityFactorLabel; }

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
 * @brief Test-only observability accessor: the interval intensity spinbox.
 *
 * @param window The window to observe.
 * @return The interval panel's intensity spinbox; assigned during
 *         construction.
 */
QSpinBox *MainWindowUITests::intensityValue (MainWindowUI &window)
{ return window.m_intensityValue; }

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
 * @brief Test-only observability accessor: the sub-interval intensity input.
 *
 * @param window The window to observe.
 * @return The sub-interval group's intensity spinbox; assigned during
 *         construction.
 */
QSpinBox *MainWindowUITests::subIntervalIntensity (MainWindowUI &window)
{ return window.m_subIntervalIntensity; }

/**
 * @brief Test-only observability accessor: the sub-interval duration input.
 *
 * @param window The window to observe.
 * @return The sub-interval group's duration spinbox; assigned during
 *         construction.
 */
QDoubleSpinBox *MainWindowUITests::subIntervalDuration (MainWindowUI &window)
{ return window.m_subIntervalDuration; }

/**
 * @brief Test-only observability accessor: the sub-interval add button.
 *
 * @param window The window to observe.
 * @return The sub-interval group's Add button; assigned during construction.
 */
QPushButton *MainWindowUITests::addSubIntervalButton (MainWindowUI &window)
{ return window.m_addSubIntervalButton; }

/**
 * @brief Test-only observability accessor: the sub-interval remove button.
 *
 * @param window The window to observe.
 * @return The sub-interval group's Remove button; assigned during
 *         construction.
 */
QPushButton *MainWindowUITests::removeSubIntervalButton (MainWindowUI &window)
{ return window.m_removeSubIntervalButton; }

/**
 * @brief Test-only observability accessor: the sub-interval list view.
 *
 * @param window The window to observe.
 * @return The sub-interval group's list view; assigned during construction.
 */
QListView *MainWindowUITests::subIntervalList (MainWindowUI &window)
{ return window.m_subIntervalList; }

/**
 * @brief Test-only observability accessor: the repeat Begin combo.
 *
 * @param window The window to observe.
 * @return The repeat group's begin-boundary combo; assigned during
 *         construction.
 */
QComboBox *MainWindowUITests::repeatBegin (MainWindowUI &window)
{ return window.m_repeatBegin; }

/**
 * @brief Test-only observability accessor: the repeat End combo.
 *
 * @param window The window to observe.
 * @return The repeat group's end-boundary combo; assigned during
 *         construction.
 */
QComboBox *MainWindowUITests::repeatEnd (MainWindowUI &window)
{ return window.m_repeatEnd; }

/**
 * @brief Test-only observability accessor: the repeat times spinbox.
 *
 * @param window The window to observe.
 * @return The repeat group's times spinbox; assigned during construction.
 */
QSpinBox *MainWindowUITests::repeatTimes (MainWindowUI &window)
{ return window.m_repeatTimes; }

/**
 * @brief Test-only observability accessor: the repeat add button.
 *
 * @param window The window to observe.
 * @return The repeat group's Add button; assigned during construction.
 */
QPushButton *MainWindowUITests::addRepeatButton (MainWindowUI &window)
{ return window.m_addRepeatButton; }

/**
 * @brief Test-only observability accessor: the repeat remove button.
 *
 * @param window The window to observe.
 * @return The repeat group's Remove button; assigned during construction.
 */
QPushButton *MainWindowUITests::removeRepeatButton (MainWindowUI &window)
{ return window.m_removeRepeatButton; }

/**
 * @brief Test-only observability accessor: the repeat list view.
 *
 * @param window The window to observe.
 * @return The repeat group's list view; assigned during construction.
 */
QListView *MainWindowUITests::repeatList (MainWindowUI &window)
{ return window.m_repeatList; }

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
 * @param selectedFile The target file; an empty optional is ignored.
 * @post Shares the adoption and error handling with the production dialog
 *       action.
 */
void MainWindowUITests::saveFileAs (MainWindowUI &window,
                                    const std::optional<QString> &selectedFile)
{ window.saveFileAsSelected (selectedFile); }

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
