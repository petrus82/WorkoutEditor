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

export class MainWindowUI : public QMainWindow
{
  friend class MainWindowUITests;

public:
  explicit MainWindowUI ()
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
    m_splitter->setSizes (
        { leftPanelWidth, centerPanelWidth, rightPanelWidth });
  }

  void addMenues ()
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

  // Workout-wide controls in the toolbar: the intensity basis, the capacity
  // spinbox (FTP in power mode, max heart rate in heart-rate mode) and the
  // intensity/duration unit combos. Units are global, not per interval.
  void createToolbarControls ()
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
    QObject::connect (m_intensityUnitBox, &QComboBox::currentIndexChanged,
                      this, &MainWindowUI::onIntensityUnitChanged);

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

  void createLeftPanel ()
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

  void createCenterPanel ()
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
                          [this, zoneIndex]
                            { onZoneColorClicked (zoneIndex); });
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
    m_workoutView = getQtObjectPtr<WorkoutView> (m_workout.get (),
                                                 m_zoneColors, centerPanel);
    centerLayout->addWidget (m_workoutView, 1);

    // Add the entire center panel to the splitter
    m_splitter->addWidget (centerPanel);
  }

  QFrame *initialView ()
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
    auto *instructions = getQtObjectPtr<QLabel> (tr (
        "<ol>"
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

  QFrame *workoutPanel ()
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
                           + notes->contentsMargins ().bottom ()
                           + notesPadding);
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

  QFrame *intervalPanel ()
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
  void createRightPanel ()
  {
    m_rightPanelStack = getQtObjectPtr<QStackedWidget> (m_splitter);
    m_rightPanelStack->addWidget (initialView ());
    m_rightPanelStack->addWidget (workoutPanel ());
    m_rightPanelStack->addWidget (intervalPanel ());
    m_rightPanelStack->setCurrentIndex (initialViewIndex);
    m_splitter->addWidget (m_rightPanelStack);
  }

protected:
  // Persists the window geometry and state when the window closes, so the
  // next start restores the last window settings. The zone colors persist
  // immediately on every change (see applyZoneColor).
  void closeEvent (QCloseEvent *event) override
  {
    m_settings.saveWindow (*this);
    QMainWindow::closeEvent (event);
  }

private:
  // --- Window settings and zone colors (persisted via m_settings and
  // m_zoneColors) ---

  // Restores the last window geometry and state; without stored settings the
  // window starts maximized as before.
  void restoreWindowState ()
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

  // The power zone of a zone row: rows are 0-based, PWZ values are 1-based.
  static Workouts::PWZ zoneOfIndex (qsizetype zoneIndex)
  { return static_cast<Workouts::PWZ> (zoneIndex + 1); }

  // Opens the color chooser for a zone label. A valid choice is applied and
  // persisted; cancelling leaves the color untouched.
  void onZoneColorClicked (qsizetype zoneIndex)
  {
    const auto chosen = QColorDialog::getColor (
        m_zoneColors.getZoneColor (zoneOfIndex (zoneIndex)), this,
        tr ("Select zone color"));
    if (chosen.isValid ())
      {
        applyZoneColor (zoneIndex, chosen);
      }
  }

  // Applies a zone color: persists it, restyles the zone's button, and
  // refreshes the tree and chart, which resolve their colors through the
  // same settings. The dialog-free counterpart of onZoneColorClicked; tests
  // drive it directly.
  void applyZoneColor (qsizetype zoneIndex, const QColor &color)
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

  // The zone color square as a flat rounded button: keeps the look of the
  // former color QLabel (rounded rectangle, no button frame) while being
  // clickable.
  static void applyZoneColorStyle (QPushButton &button, const QColor &color)
  {
    button.setStyleSheet (
        QString ("background-color: %1; border-radius: 3px; border: none;")
            .arg (color.name ()));
  }

  void openFile ()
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

  // Injectable counterpart of the dialog-driven open action. Tests and the
  // production action share validation, adoption, and error handling.
  void openFileSelected (const std::optional<QString> &selectedFile)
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

  Workouts::voidReturn loadWorkout (const std::filesystem::path &file)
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

  Workouts::voidReturn
  adoptWorkout (std::unique_ptr<Workouts::Workout> openedWorkout,
                QString fileName)
  {
    if (openedWorkout == nullptr)
      {
        return std::unexpected ("Cannot load a null workout.");
      }
    if (const auto zoneError{ validatePowerZones (*openedWorkout) };
        !zoneError)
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

  // Starts a fresh workout. Erasing all existing data is destructive, so
  // the action always confirms first; adopting the initial empty workout
  // clears the intervals, the file association and the selection, and
  // re-syncs the controls to the default units.
  void newWorkoutAction ()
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
    if (!adoptWorkout (std::make_unique<Workouts::Workout> (
                           initialWorkoutName, initialWorkoutNotes),
                       QString{}))
      {
        return;
      }
  }

  bool confirmNewWorkout ()
  {
    const auto answer = QMessageBox::question (
        this, QObject::tr ("New workout"),
        QObject::tr ("Do you really want to start a new Workout? "
                     "This will erase all your current inputs!"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return answer == QMessageBox::Yes;
  }

  // Input exists when the workout carries intervals or an open file; the
  // New button is enabled exactly then, so a click always confirms.
  bool hasWorkoutInput () const
  { return !m_workout->getIntervals ().empty () || !m_fileName.isEmpty (); }

  void updateNewActionState ()
  { m_newAction->setEnabled (hasWorkoutInput ()); }

  // The save actions are enabled exactly when unsaved changes exist on top
  // of something to save: metadata edits on an empty workout leave them
  // disabled, since there is nothing worth writing.
  bool hasUnsavedChanges () const { return m_dirty && hasWorkoutInput (); }

  void updateSaveActionState ()
  {
    const auto enabled{ hasUnsavedChanges () };
    m_saveAction->setEnabled (enabled);
    m_saveAsAction->setEnabled (enabled);
  }

  // Records a user data change; the save actions follow immediately.
  void markDirty ()
  {
    m_dirty = true;
    updateSaveActionState ();
  }

  // Records a clean state after open, new or a successful save.
  void markClean ()
  {
    m_dirty = false;
    updateSaveActionState ();
  }

  void synchronizeWorkoutControls ()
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

  IntensityBasis basisForWorkout (const Workouts::Workout &workout) const
  {
    return collectIntensities (workout).heartRate ? IntensityBasis::HeartRate
                                                  : m_intensityBasis;
  }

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
  collectIntensities (const Workouts::Workout &workout)
  {
    WorkoutIntensities intensities;
    for (const auto &interval : workout.getIntervals ())
      {
        collectIntervalIntensities (interval, intensities);
      }
    return intensities;
  }

  static void collectIntervalIntensities (const Workouts::Interval &interval,
                                          WorkoutIntensities &intensities)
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

  void saveFile ()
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

  void saveFileAs ()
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

  // The save dialog offers one filter per format the current workout can be
  // written to. FIT and PLAN carry every intensity kind; ERG stores absolute
  // watts and MRC stores %FTP values, so heart-rate or power-zone content —
  // and workouts mixing both power kinds — are limited to FIT and PLAN.
  std::vector<SaveFileFormat> allowedSaveFormats () const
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

  // The dialog's name filter: one entry per allowed format, joined with
  // Qt's multi-filter separator.
  QString saveFileFilter () const
  {
    QStringList filters;
    for (const auto format : allowedSaveFormats ())
      {
        filters.append (saveFormatFilterText (format));
      }
    return filters.join (QStringLiteral (";;"));
  }

  static QString saveFormatFilterText (SaveFileFormat format)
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

  void saveFileAsSelected (const std::optional<QString> &selectedFile)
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

  // --- File validation ---

  Workouts::voidReturn validatePowerZones (const Workouts::Workout &workout)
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

  Workouts::voidReturn
  validateIntervalZones (const Workouts::Interval &interval)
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
                return std::unexpected (std::format (
                    "Power zone {} is out of range (1-7).", zone));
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

  // --- Selection handling ---

  void onTreeSelectionChanged ()
  {
    const auto indexes{ m_treeView->selectionModel ()->selectedIndexes () };
    if (indexes.isEmpty ())
      {
        clearIntervalSelection ();
        return;
      }
    auto *item{ m_workoutTreeModel->itemFromIndex (indexes.first ()) };
    selectInterval (WorkoutModel::pathOf (item),
                    WorkoutModel::nodeType (item));
  }

  void onViewIntervalSelected (const Workouts::Interval *interval)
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
    selectInterval (WorkoutModel::pathOf (item),
                    WorkoutModel::nodeType (item));
  }

  void selectInterval (std::vector<std::size_t> path, NodeType nodeType)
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

  void clearIntervalSelection ()
  {
    m_selectedPath.clear ();
    m_selectedNodeType = NodeType::WorkoutType;
    m_rightPanelStack->setCurrentIndex (initialViewIndex);
    updateButtonStates ();
  }

  void selectItemInTree (QStandardItem *item)
  {
    if (item == nullptr)
      {
        return;
      }
    const auto index{ m_workoutTreeModel->indexFromItem (item) };
    m_treeView->selectionModel ()->select (index,
                                           QItemSelectionModel::ClearAndSelect
                                               | QItemSelectionModel::Rows);
  }

  void selectTopLevelRow (std::size_t row)
  {
    const auto index{ m_workoutTreeModel->intervalIndex (row) };
    if (index.isValid ())
      {
        m_treeView->selectionModel ()->select (
            index,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
      }
  }

  void populateIntervalPanel (Workouts::Interval *interval)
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

  // Fills the workout panel from the workout: name, notes and the
  // statistics labels. The guard keeps textChanged from writing the
  // populated values back into the workout.
  void populateWorkoutPanel ()
  {
    m_populatingFields = true;
    m_workoutNameEdit->setText (
        QString::fromStdString (m_workout->getName ()));
    m_workoutNotesEdit->setPlainText (
        QString::fromStdString (m_workout->getNotes ()));
    m_populatingFields = false;
    updateWorkoutStatistics ();
  }

  // Writes the name edit back to the workout and keeps the tree root row
  // in sync. Runs only for user edits; population is guarded.
  void onWorkoutNameChanged (const QString &name)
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

  // Writes the notes edit back to the workout. Runs only for user edits;
  // population is guarded.
  void onWorkoutNotesChanged ()
  {
    if (m_populatingFields)
      {
        return;
      }
    m_workout->setNotes (m_workoutNotesEdit->toPlainText ().toStdString ());
    markDirty ();
  }

  // Refreshes the statistics labels from the workout. The duration always
  // resolves; TSS and intensity factor stay placeholders while the
  // library cannot compute them (heart-rate workout, empty workout).
  void updateWorkoutStatistics ()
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

  // Formats a duration as HH:MM:SS, the format the statistics labels use.
  static QString formatDuration (std::chrono::seconds duration)
  {
    const auto totalSeconds{ duration.count () };
    const auto hours{ totalSeconds / secondsPerHour };
    const auto minutes{ (totalSeconds % secondsPerHour) / secondsPerMinute };
    const auto seconds{ totalSeconds % secondsPerMinute };
    return QString::fromStdString (
        std::format ("{:02}:{:02}:{:02}", hours, minutes, seconds));
  }

  // Lists the selected interval's sub-intervals in the panel's list view.
  void populateSubIntervalList (const Workouts::Interval *interval)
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

  // Populates the repeat boundary combos: the parent interval is always a
  // valid anchor (index -1), followed by one entry per sub-interval. The
  // item data carries the anchor index that Repeat::begin/end expect.
  void populateRepeatControls (Workouts::Interval *interval)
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

  // Lists the selected interval's repeats. The row order matches the
  // workout's repeat order, so the selected row is the repeat's index.
  void populateRepeatList (const Workouts::Interval *interval)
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

  bool hasRepeatSelection () const
  {
    if (m_repeatList == nullptr)
      {
        return false;
      }
    const auto *selection{ m_repeatList->selectionModel () };
    return selection != nullptr && selection->hasSelection ();
  }

  void updateButtonStates ()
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

  // Mirrors the repeat selected in the list into the panel: the boundary
  // combos select the item carrying the repeat's anchor and the times
  // spinbox shows the repeat count. The list rows follow the workout's
  // repeat order, so the selected row is the repeat's index.
  void onRepeatListSelectionChanged ()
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

  // Selects the combo item carrying the repeat's boundary anchor. An anchor
  // missing from the combos (a sub-interval removed after the repeat was
  // stored) falls back to the parent, which is always offered first.
  static void selectRepeatAnchor (QComboBox &box, std::ptrdiff_t anchor)
  {
    const int row{ box.findData (static_cast<int> (anchor)) };
    box.setCurrentIndex (row >= 0 ? row : firstBoundaryComboRow);
  }

  // Writes a stored repeat's boundaries and times into the panel widgets.
  void applyRepeatToControls (const Workouts::Repeat &repeat)
  {
    selectRepeatAnchor (*m_repeatBegin, repeat.begin);
    selectRepeatAnchor (*m_repeatEnd, repeat.end);
    m_repeatTimes->setValue (static_cast<int> (repeat.times));
  }

  // --- Mutation actions (writes go through the workoutlib public API) ---

  // --- Workout-wide unit and basis handling ---

  // The capacity spinbox binds to FTP in power mode and to the max heart
  // rate in heart-rate mode.
  void onCapacityChanged (int value)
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

  void onWorkoutTypeChanged ()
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

  bool confirmWorkoutTypeChange (IntensityBasis basis)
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

  // Re-points the capacity spinbox (label, suffix, range, value) at the
  // current basis' capacity. The rebound setValue is suppressed via
  // m_rebindingCapacity so it does not write back to the workout.
  void rebindCapacitySpinbox ()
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
        m_ftpSpinBox->setValue (
            static_cast<int> (Workouts::Workout::getFtp ()));
      }
    m_rebindingCapacity = false;
  }

  // Rebuilds the intensity unit combo for the current basis: power units
  // in power mode, heart-rate units only once a max heart rate is set.
  // Signals are blocked so the rebuild does not masquerade as a user unit
  // change (which would convert and write back the fields).
  void populateIntensityUnitBox ()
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
        addUnit (Workouts::IntensityUnit::PowerZone,
                 QObject::tr ("Power Zone"));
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

  void updateIntensitySuffixes ()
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

  std::optional<Workouts::IntensityUnit> currentIntensityUnit ()
  {
    const auto data{ m_intensityUnitBox->currentData () };
    if (!data.isValid ())
      {
        return std::nullopt;
      }
    return static_cast<Workouts::IntensityUnit> (data.toUInt ());
  }

  void onIntensityUnitChanged ()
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

  // Converts the selected interval's model value into the new unit through
  // the workoutlib getters and writes the converted value back.
  void convertSelectedIntensityToUnit (Workouts::IntensityUnit unit)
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
    const auto clampedLow = std::clamp<int> (static_cast<int> (*convertedLow),
                                             1, intensityMaxValue);
    const auto clampedHigh = std::clamp<int> (
        static_cast<int> (*convertedHigh), 1, intensityMaxValue);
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

  // Converts the sub-interval input value from the previous unit (no
  // write-back path: it only feeds addSubIntervalAction).
  void convertSubIntensityInputToUnit (Workouts::IntensityUnit unit)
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

  static Workouts::uintReturn
  convertIntensityToUnit (Workouts::Intensity &intensity,
                          Workouts::IntensityUnit unit,
                          Workouts::Level level = Workouts::Level::Low)
  {
    using namespace Workouts;
    switch (unit)
      {
      case IntensityUnit::Watts: return intensity.getWatts (level);
      case IntensityUnit::PercentFTP: return intensity.getPercentFTP (level);
      case IntensityUnit::PowerZone: return intensity.getPowerZone (level);
      case IntensityUnit::HeartRateBPM:
        return intensity.getHeartRateBPM (level);
      case IntensityUnit::PercentMaxHR:
        return intensity.getPercentMaxHR (level);
      case IntensityUnit::HeartRateZone:
        return intensity.getHeartRateZone (level);
      }
    // IntensityUnit is a closed scoped enum and every unit is handled above,
    // so this point is unreachable. std::unreachable documents that without
    // a misleading "unknown unit" error path that can never occur.
    std::unreachable ();
  }

  std::optional<Workouts::Interval *> selectedInterval ()
  {
    if (m_selectedPath.empty ()
        || m_selectedNodeType != NodeType::IntervalType)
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

  void onIntensityChanged (int value)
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

  // Duration is display-only: the model always stores seconds. Switching
  // the unit converts the shown values (45 s <-> 0.75 min).
  void onDurationUnitChanged ()
  {
    const bool inMinutes{ durationInMinutes () };
    const double previousDuration{ m_durationValue->value () };
    const double previousSubDuration{ m_subIntervalDuration->value () };
    m_populatingFields = true;
    configureDurationSpinbox (*m_durationValue, inMinutes);
    configureDurationSpinbox (*m_subIntervalDuration, inMinutes);
    m_durationValue->setValue (inMinutes
                                   ? previousDuration / secondsPerMinute
                                   : previousDuration * secondsPerMinute);
    m_subIntervalDuration->setValue (
        inMinutes ? previousSubDuration / secondsPerMinute
                  : previousSubDuration * secondsPerMinute);
    m_populatingFields = false;
    m_workoutView->setTimeAxisInMinutes (inMinutes);
  }

  // The duration unit combo stores 0 for seconds and 1 for minutes; the
  // item index of the minutes entry.
  static constexpr int minutesDurationUnitIndex{ 1 };

  bool durationInMinutes () const
  { return m_durationUnitBox->currentIndex () == minutesDurationUnitIndex; }

  // The panel's duration inputs default to 60 s, displayed in the current
  // unit (1.00 min with the default minutes unit).
  double defaultDurationValue () const
  {
    return durationInMinutes () ? static_cast<double> (defaultDurationSeconds)
                                      / secondsPerMinute
                                : static_cast<double> (defaultDurationSeconds);
  }

  static void configureDurationSpinbox (QDoubleSpinBox &spinbox,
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

  void onDurationChanged (double value)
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

  void addTopLevelIntervalAction ()
  {
    using namespace Workouts;
    const auto unit{ currentIntensityUnit () };
    if (!unit)
      {
        return;
      }
    m_workout->addInterval (Interval{
        Intensity{ IntensityPair{ defaultIntensity, defaultIntensity },
                   *unit },
        std::chrono::seconds (defaultDurationSeconds) });
    markDirty ();
    refreshModelAndView ();
    selectTopLevelRow (m_workout->getIntervals ().size () - 1);
  }

  void removeTopLevelIntervalAction ()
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

  void addSubIntervalAction ()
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
        = inMinutes ? std::lround (m_subIntervalDuration->value ()
                                   * secondsPerMinute)
                    : static_cast<long long> (m_subIntervalDuration->value ());
    interval->addSubInterval (Interval{
        Intensity{ IntensityPair{ static_cast<std::uint16_t> (
                                      m_subIntervalIntensity->value ()),
                                  static_cast<std::uint16_t> (
                                      m_subIntervalIntensity->value ()) },
                   *unit },
        std::chrono::seconds (seconds) });
    markDirty ();
    refreshModelAndView ();
    selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
  }

  void removeSubIntervalAction ()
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

  // Adds the repeat configured in the panel (Begin, End, Times) to the
  // selected interval. The boundary anchors come from the combos' item
  // data: -1 is the parent interval, 0.. are sub-interval indices.
  void addRepeatAction ()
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

  // Removes the repeat selected in the panel's repeat list from the
  // selected interval.
  void removeRepeatAction ()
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

  void refreshModelAndView ()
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
      )");
  const QMargins layoutMargin{ 16, 12, 16, 16 };
  // Margins shared by the property-panel group boxes.
  const QMargins groupBoxMargins{ 12, 20, 20, 12 };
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
  static constexpr int repeatDetailMargin{ 6 };
  static constexpr int repeatDetailSpacing{ 10 };
  // Extra height slack so the notes editor shows two full text lines.
  static constexpr int notesPadding{ 12 };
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
  const QFont titleFont{ "Adwaita sans", 14, QFont::DemiBold };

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

  // Right-panel stack and interval-panel widgets (assigned during
  // construction; handlers only run once the window is built).
  QStackedWidget *m_rightPanelStack{ nullptr };
  // Workout-panel widgets: name/notes fields and the statistics labels.
  QLineEdit *m_workoutNameEdit{ nullptr };
  QPlainTextEdit *m_workoutNotesEdit{ nullptr };
  QLabel *m_statDurationLabel{ nullptr };
  QLabel *m_statTssLabel{ nullptr };
  QLabel *m_statIntensityFactorLabel{ nullptr };
  QComboBox *m_workoutTypeBox{ nullptr };
  QLabel *m_capacityLabel{ nullptr };
  QSpinBox *m_ftpSpinBox{ nullptr };
  QComboBox *m_intensityUnitBox{ nullptr };
  QComboBox *m_durationUnitBox{ nullptr };
  QSpinBox *m_intensityValue{ nullptr };
  QDoubleSpinBox *m_durationValue{ nullptr };
  QSpinBox *m_subIntervalIntensity{ nullptr };
  QDoubleSpinBox *m_subIntervalDuration{ nullptr };
  QPushButton *m_addSubIntervalButton{ nullptr };
  QPushButton *m_removeSubIntervalButton{ nullptr };
  QListView *m_subIntervalList{ nullptr };
  QStandardItemModel *m_subIntervalListModel{ nullptr };
  QComboBox *m_repeatBegin{ nullptr };
  QComboBox *m_repeatEnd{ nullptr };
  QSpinBox *m_repeatTimes{ nullptr };
  QPushButton *m_addRepeatButton{ nullptr };
  QPushButton *m_removeRepeatButton{ nullptr };
  QListView *m_repeatList{ nullptr };
  QStandardItemModel *m_repeatListModel{ nullptr };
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
  // sub-interval indices) and the node kind of the selected row.
  std::vector<std::size_t> m_selectedPath;
  NodeType m_selectedNodeType{ NodeType::WorkoutType };

  // Suppresses field write-back while the panel is populated on selection.
  bool m_populatingFields{ false };
  // Unsaved user changes exist; the save actions are enabled exactly then,
  // together with workout input to save (see hasUnsavedChanges).
  bool m_dirty{ false };
  // Suppresses capacity write-back while the spinbox is rebound to the
  // other basis (FTP <-> max heart rate).
  bool m_rebindingCapacity{ false };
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
  static constexpr int intensityFactorDecimals{ 2 };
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
  static const Workouts::Workout *workout (const MainWindowUI &window)
  { return window.m_workout.get (); }

  static Workouts::Workout *workout (MainWindowUI &window)
  { return window.m_workout.get (); }

  // In-memory fixtures use the same validated adoption path as file open.
  static Workouts::voidReturn loadWorkout (MainWindowUI &window,
                                           Workouts::Workout workout)
  {
    return window.adoptWorkout (
        std::make_unique<Workouts::Workout> (std::move (workout)), QString{});
  }

  static QTreeView *treeView (MainWindowUI &window)
  { return window.m_treeView; }

  static WorkoutModel *treeModel (MainWindowUI &window)
  { return window.m_workoutTreeModel; }

  static WorkoutView *workoutView (MainWindowUI &window)
  { return window.m_workoutView; }

  static QStackedWidget *panelStack (MainWindowUI &window)
  { return window.m_rightPanelStack; }

  static QLineEdit *workoutNameEdit (MainWindowUI &window)
  { return window.m_workoutNameEdit; }

  static QPlainTextEdit *workoutNotesEdit (MainWindowUI &window)
  { return window.m_workoutNotesEdit; }

  static QLabel *statDurationLabel (MainWindowUI &window)
  { return window.m_statDurationLabel; }

  static QLabel *statTssLabel (MainWindowUI &window)
  { return window.m_statTssLabel; }

  static QLabel *statIntensityFactorLabel (MainWindowUI &window)
  { return window.m_statIntensityFactorLabel; }

  static int workoutPanelIndex () { return MainWindowUI::workoutPanelIndex; }

  static QComboBox *workoutTypeBox (MainWindowUI &window)
  { return window.m_workoutTypeBox; }

  static QLabel *capacityLabel (MainWindowUI &window)
  { return window.m_capacityLabel; }

  static QSpinBox *ftpSpinBox (MainWindowUI &window)
  { return window.m_ftpSpinBox; }

  static QComboBox *intensityUnitBox (MainWindowUI &window)
  { return window.m_intensityUnitBox; }

  static QComboBox *durationUnitBox (MainWindowUI &window)
  { return window.m_durationUnitBox; }

  static QSpinBox *intensityValue (MainWindowUI &window)
  { return window.m_intensityValue; }

  static QDoubleSpinBox *durationValue (MainWindowUI &window)
  { return window.m_durationValue; }

  static QSpinBox *subIntervalIntensity (MainWindowUI &window)
  { return window.m_subIntervalIntensity; }

  static QDoubleSpinBox *subIntervalDuration (MainWindowUI &window)
  { return window.m_subIntervalDuration; }

  static QPushButton *addSubIntervalButton (MainWindowUI &window)
  { return window.m_addSubIntervalButton; }

  static QPushButton *removeSubIntervalButton (MainWindowUI &window)
  { return window.m_removeSubIntervalButton; }

  static QListView *subIntervalList (MainWindowUI &window)
  { return window.m_subIntervalList; }

  static QComboBox *repeatBegin (MainWindowUI &window)
  { return window.m_repeatBegin; }

  static QComboBox *repeatEnd (MainWindowUI &window)
  { return window.m_repeatEnd; }

  static QSpinBox *repeatTimes (MainWindowUI &window)
  { return window.m_repeatTimes; }

  static QPushButton *addRepeatButton (MainWindowUI &window)
  { return window.m_addRepeatButton; }

  static QPushButton *removeRepeatButton (MainWindowUI &window)
  { return window.m_removeRepeatButton; }

  static QListView *repeatList (MainWindowUI &window)
  { return window.m_repeatList; }

  static QAction *removeIntervalAction (MainWindowUI &window)
  { return window.m_removeIntervalAction; }

  static std::vector<std::size_t> selectedPath (const MainWindowUI &window)
  { return window.m_selectedPath; }

  static NodeType selectedNodeType (const MainWindowUI &window)
  { return window.m_selectedNodeType; }

  static int intervalPanelIndex () { return MainWindowUI::intervalPanelIndex; }

  static void openFile (MainWindowUI &window,
                        const std::optional<QString> &selectedFile)
  { window.openFileSelected (selectedFile); }

  static void saveFileAs (MainWindowUI &window,
                          const std::optional<QString> &selectedFile)
  { window.saveFileAsSelected (selectedFile); }

  static void saveFile (MainWindowUI &window) { window.saveFile (); }

  static QString fileName (const MainWindowUI &window)
  { return window.m_fileName; }

  // The name filter the save dialog builds for the current workout.
  static QString saveFileFilter (const MainWindowUI &window)
  { return window.saveFileFilter (); }

  static IntensityBasis intensityBasis (const MainWindowUI &window)
  { return window.m_intensityBasis; }

  static Workouts::voidReturn
  validatePowerZones (MainWindowUI &window, const Workouts::Workout &workout)
  { return window.validatePowerZones (workout); }

  // Zone-label color buttons and their persisted colors. applyZoneColor is
  // the dialog-free counterpart of the clicked handler, so tests can drive
  // the color change without opening the color chooser.
  static const std::vector<QPushButton *> &
  zoneColorButtons (const MainWindowUI &window)
  { return window.m_zoneColorButtons; }

  static void applyZoneColor (MainWindowUI &window, qsizetype zoneIndex,
                              const QColor &color)
  { window.applyZoneColor (zoneIndex, color); }

  // The color the window's settings resolve for a zone row (0-based).
  static QColor zoneColor (const MainWindowUI &window, qsizetype zoneIndex)
  {
    return window.m_zoneColors.getZoneColor (
        MainWindowUI::zoneOfIndex (zoneIndex));
  }
};
