export module mainwindow;
import std;
import Qt;
import workoutlib;
import workoutmodel;
import workoutcommon;
import workoutview;

using namespace Qt::StringLiterals;
using namespace QColorConstants;
using Workout = std::unique_ptr<Workouts::Workout>;
using namespace Colors;

export class MainWindowUI : public QMainWindow
{
  friend class MainWindowUITests;

public:
  explicit MainWindowUI ()
      : m_menu (new QMenuBar (this)), m_toolBar (new QToolBar (this)),
        m_workout (std::make_unique<Workouts::Workout> ("My workout",
                                                        "My workout notes."))
  {
    addMenues ();
    setWindowState (Qt::WindowMaximized);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    QWidget *center = new QWidget ();
    this->setCentralWidget (center);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    QHBoxLayout *centralLayout = new QHBoxLayout (center);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_splitter = new QSplitter ();
    centralLayout->addWidget (m_splitter);

    createLeftPanel ();
    createCenterPanel ();
    createRightPanel ();

    // Selection wiring: tree selection and view clicks both drive the
    // interval panel through the same selection state.
    QObject::connect (m_treeView->selectionModel (),
                      &QItemSelectionModel::selectionChanged, this,
                      &MainWindowUI::onTreeSelectionChanged);
    m_workoutView->intervalSelected.connect (
        this, &MainWindowUI::onViewIntervalSelected);

    m_splitter->setOrientation (Qt::Horizontal);
    m_splitter->setChildrenCollapsible (false);
    m_splitter->setStretchFactor (0, 0);
    m_splitter->setStretchFactor (1, 1);
    m_splitter->setStretchFactor (2, 0);
    m_splitter->setSizes ({ 260, 900, 310 });
  }

  void addMenues ()
  {
    m_fileMenu = menuBar ()->addMenu (QObject::tr ("&Files"));

    QAction *newAction = new QAction (
        QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentNew)), "&New",
        m_menu);
    QAction *openAction = new QAction (
        QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentOpen)), "&Open...",
        m_menu);
    QObject::connect (openAction, &QAction::triggered, this,
                      &MainWindowUI::openFile);
    QAction *saveAction = new QAction (
        QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentSave)), "&Save",
        m_menu);
    QObject::connect (saveAction, &QAction::triggered, this,
                      &MainWindowUI::saveFile);
    QAction *saveAsAction = new QAction (
        QIcon (QIcon::fromTheme (QIcon::ThemeIcon::DocumentSaveAs)),
        "Save &as...", m_menu);
    QObject::connect (saveAsAction, &QAction::triggered, this,
                      &MainWindowUI::saveFileAs);
    QAction *quitAction = new QAction (
        QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ApplicationExit)), "&Quit",
        m_menu);

    // Editing actions: the top-level interval add/remove pair lives in the
    // toolbar. Remove is disabled until a top-level interval is selected.
    QAction *addIntervalAction
        = new QAction (QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ListAdd)),
                       "&Add Interval", this);
    QObject::connect (addIntervalAction, &QAction::triggered, this,
                      &MainWindowUI::addTopLevelIntervalAction);
    QAction *removeIntervalAction
        = new QAction (QIcon (QIcon::fromTheme (QIcon::ThemeIcon::ListRemove)),
                       "&Remove Interval", this);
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
    m_toolBar->setToolButtonStyle (
        Qt::ToolButtonStyle::ToolButtonTextBesideIcon);
    m_toolBar->setStyleSheet (R"(
      QToolButton {
          margin-left: 6px;
          margin-right: 6px;
      })");
    m_toolBar->setContentsMargins (10, 10, 10, 10);
  }

  void createLeftPanel ()
  {
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *leftFrame = new QFrame ();
    leftFrame->setFrameShape (QFrame::NoFrame);
    leftFrame->setMinimumWidth (minimumFrameWidth);
    leftFrame->setStyleSheet (frameStyleSheet);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *leftLayout = new QVBoxLayout (leftFrame);
    leftLayout->setContentsMargins (layoutMargin);
    leftLayout->setSpacing (layoutSpacing);
    auto *leftLabel = new QLabel (tr ("Workout"));
    leftLabel->setFont (titleFont);
    leftLayout->addWidget (leftLabel);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_treeView = new QTreeView (leftFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_workoutTreeModel = new WorkoutModel (m_workout.get (), zoneColors, this);
    m_treeView->setModel (m_workoutTreeModel);
    m_treeView->setHeaderHidden (true);
    m_treeView->setUniformRowHeights (true);
    m_treeView->expandAll ();
    leftLayout->addWidget (m_treeView);

    m_splitter->addWidget (leftFrame);
  }

  void createCenterPanel ()
  {
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *centerPanel = new QWidget (m_splitter);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *centerLayout = new QVBoxLayout (centerPanel);
    centerLayout->setContentsMargins (layoutMargin);
    centerLayout->setSpacing (layoutSpacing);

    // Top row: power zone labels
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *topFrame = new QFrame (centerPanel);
    topFrame->setFrameShape (QFrame::NoFrame);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *topLayout = new QHBoxLayout (topFrame);
    topLayout->setContentsMargins (0, 0, 0, 0);
    topLayout->setSpacing (6);

    auto *ftpLabel = new QLabel ("FTP: ");
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_ftpSpinBox = new QSpinBox ();
    m_ftpSpinBox->setSuffix (tr (" watts"));
    m_ftpSpinBox->setRange (ftpMinWatts, ftpMaxWatts);
    m_ftpSpinBox->setValue (static_cast<int> (m_workout->getFtp ()));
    m_ftpSpinBox->setAlignment (Qt::AlignHCenter);
    m_ftpSpinBox->setStyleSheet (R"(
        margin-left: 8 px;
        margin-right: 8 px;
        )");
    ftpLabel->setBuddy (m_ftpSpinBox);
    QObject::connect (m_ftpSpinBox, &QSpinBox::valueChanged, this,
                      &MainWindowUI::onFtpChanged);

    topLayout->addWidget (ftpLabel);
    topLayout->addWidget (m_ftpSpinBox);

    // Push labels to the right
    topLayout->addStretch (1);
    for (int i = 0; i < zoneColors.size (); ++i)
      {
        // Qt parent or layout owns the widget.
        // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
        auto *zoneWidget = new QWidget (topFrame);
        // Qt parent or layout owns the widget.
        // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
        auto *zoneLayout = new QHBoxLayout (zoneWidget);
        zoneLayout->setContentsMargins (0, 0, 0, 0);
        zoneLayout->setSpacing (5);

        // Colored square
        // Qt parent or layout owns the widget.
        // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
        auto *colorLabel = new QLabel (zoneWidget);
        colorLabel->setFixedSize (14, 14);
        colorLabel->setStyleSheet (
            QString ("background-color: %1; border-radius: 3px;")
                .arg (zoneColors[i].name ()));

        // Zone name
        auto *textLabel = new QLabel (QString ("Z%1").arg (i + 1), zoneWidget);

        // Power range
        // Qt parent or layout owns the widget.
        // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
        auto *rangeLabel = new QLabel (zoneRanges[i], zoneWidget);
        rangeLabel->setStyleSheet (R"(
          color: gray;
          margin-left: 4 px;
          margin-right: 8 px;
          )");

        zoneLayout->addWidget (colorLabel);
        zoneLayout->addWidget (textLabel);
        zoneLayout->addWidget (rangeLabel);

        topLayout->addWidget (zoneWidget);
      }
    centerLayout->addWidget (topFrame, 0);

    // Workout graphics
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_workoutView = new WorkoutView (m_workout.get (), centerPanel);
    centerLayout->addWidget (m_workoutView, 1);

    // Add the entire center panel to the splitter
    m_splitter->addWidget (centerPanel);
  }

  QFrame *initialView ()
  {
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *initialFrame = new QFrame ();
    initialFrame->setFrameShape (QFrame::NoFrame);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *initialLayout = new QVBoxLayout (initialFrame);
    initialLayout->setContentsMargins (layoutMargin);
    initialLayout->setSpacing (layoutSpacing);

    // Header
    auto *initialLabel = new QLabel (tr ("Workout Editor"));
    initialLabel->setObjectName ("panelTitle");
    initialLabel->setFont (titleFont);

    initialLayout->addWidget (initialLabel);

    // Separator
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *separator = new QFrame ();
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);

    initialLayout->addWidget (separator);

    // Welcome card
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *welcomeCard = new QFrame ();
    welcomeCard->setObjectName ("welcomeCard");
    welcomeCard->setFrameShape (QFrame::StyledPanel);
    welcomeCard->setStyleSheet ("QFrame#welcomeCard {"
                                "    background-color: palette(base);"
                                "    border: 1px solid palette(mid);"
                                "    border-radius: 5px;"
                                "}");
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *welcomeLayout = new QVBoxLayout (welcomeCard);
    welcomeLayout->setContentsMargins (14, 14, 14, 14);
    welcomeLayout->setSpacing (10);

    // Card heading
    auto *welcomeTitle = new QLabel (tr ("Create a 4 x 12 30/30 workout"));

    QFont headingFont = welcomeTitle->font ();
    headingFont.setWeight (QFont::DemiBold);
    headingFont.setPointSize (headingFont.pointSize () + 1);
    welcomeTitle->setFont (headingFont);

    welcomeLayout->addWidget (welcomeTitle);

    // Introduction
    auto *introLabel
        = new QLabel (tr ("Follow these steps to build your first workout:"));

    introLabel->setWordWrap (true);
    introLabel->setStyleSheet ("color: gray;");

    welcomeLayout->addWidget (introLabel);

    // Instructions
    auto *instructions = new QLabel (tr (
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
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *workoutFrame = new QFrame ();
    workoutFrame->setObjectName ("workoutPropertiesPanel");
    workoutFrame->setFrameShape (QFrame::NoFrame);
    workoutFrame->setMinimumWidth (minimumFrameWidth);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *workoutLayout = new QVBoxLayout (workoutFrame);
    workoutLayout->setContentsMargins (layoutMargin);
    workoutLayout->setSpacing (layoutSpacing);

    // Header
    auto *rightLabel = new QLabel (tr ("Workout Properties"));
    rightLabel->setObjectName ("panelTitle");
    rightLabel->setFont (titleFont);

    workoutLayout->addWidget (rightLabel);

    // Horizontal separator
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *separator = new QFrame (workoutFrame);
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);
    workoutLayout->addWidget (separator);

    // Workout details
    auto *workoutDetails
        = new QGroupBox (tr ("Workout Details"), workoutFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *detailsLayout = new QVBoxLayout (workoutDetails);

    auto *nameLabel = new QLabel (tr ("Workout name"));
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *name = new QLineEdit ();
    name->setPlaceholderText (tr ("Workout name"));
    nameLabel->setBuddy (name);
    detailsLayout->addWidget (nameLabel);
    detailsLayout->addSpacing (20);
    detailsLayout->addWidget (name);
    detailsLayout->addSpacing (25);

    auto *notesLabel = new QLabel (tr ("Workout notes"));
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *notes = new QPlainTextEdit (workoutDetails);
    notes->setPlaceholderText (tr ("Enter workout notes..."));
    notes->setFixedHeight (notes->fontMetrics ().lineSpacing () * 2
                           + notes->contentsMargins ().top ()
                           + notes->contentsMargins ().bottom () + 12);
    notesLabel->setBuddy (notes);
    detailsLayout->addWidget (notesLabel);
    detailsLayout->addSpacing (20);
    detailsLayout->addWidget (notes);
    detailsLayout->addSpacing (25);
    detailsLayout->setContentsMargins (12, 20, 20, 12);

    workoutLayout->addWidget (workoutDetails);

    // Workout statistics
    auto *statistics = new QGroupBox (tr ("Workout Statistics"), workoutFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *statisticsLayout = new QFormLayout (statistics);
    statisticsLayout->setContentsMargins (12, 20, 20, 12);
    statisticsLayout->setHorizontalSpacing (12);
    statisticsLayout->setVerticalSpacing (30);

    auto *duration = new QLabel (tr ("01:00:00"), statistics);
    auto *tss = new QLabel (tr ("—"), statistics);
    auto *intensityFactor = new QLabel (tr ("—"), statistics);
    auto *averagePower = new QLabel (tr ("—"), statistics);
    auto *maximumPower = new QLabel (tr ("—"), statistics);

    statisticsLayout->addRow (tr ("Total duration"), duration);
    statisticsLayout->addRow (tr ("TSS"), tss);
    statisticsLayout->addRow (tr ("Intensity factor"), intensityFactor);
    statisticsLayout->addRow (tr ("Average power"), averagePower);
    statisticsLayout->addRow (tr ("Maximum power"), maximumPower);

    workoutLayout->addWidget (statistics);

    // Keep sections at the top instead of stretching them vertically.
    workoutLayout->addStretch (1);
    workoutFrame->setStyleSheet (frameStyleSheet);
    return workoutFrame;
  }

  QFrame *intervalPanel ()
  {
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *intervalFrame = new QFrame ();
    intervalFrame->setObjectName ("intervalPropertiesPanel");
    intervalFrame->setFrameShape (QFrame::NoFrame);
    intervalFrame->setMinimumWidth (minimumFrameWidth);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *intervalLayout = new QVBoxLayout (intervalFrame);
    intervalLayout->setContentsMargins (layoutMargin);
    intervalLayout->setSpacing (layoutSpacing);

    // Header
    auto *rightLabel = new QLabel (tr ("Interval Properties"));
    rightLabel->setObjectName ("panelTitle");
    rightLabel->setFont (titleFont);

    intervalLayout->addWidget (rightLabel);

    // Horizontal separator
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *separator = new QFrame (intervalFrame);
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);
    intervalLayout->addWidget (separator);

    auto *unitGroup = new QGroupBox (tr ("Units"), intervalFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *unitLayout = new QFormLayout (unitGroup);
    unitLayout->setContentsMargins (12, 20, 20, 12);
    unitLayout->setVerticalSpacing (25);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *unitBox = new QComboBox (unitGroup);
    m_unitBox = unitBox;
    unitBox->addItem (tr ("Watts"), QVariant::fromValue (std::to_underlying (
                                        Workouts::IntensityUnit::Watts)));
    unitBox->addItem (tr ("\% FTP"),
                      QVariant::fromValue (std::to_underlying (
                          Workouts::IntensityUnit::PercentFTP)));
    unitBox->addItem (tr ("Power Zone"),
                      QVariant::fromValue (std::to_underlying (
                          Workouts::IntensityUnit::PowerZone)));
    unitBox->addItem (tr ("Heart Rate"),
                      QVariant::fromValue (std::to_underlying (
                          Workouts::IntensityUnit::HeartRateBPM)));
    unitBox->addItem (tr ("\% Max Heart Rate"),
                      QVariant::fromValue (std::to_underlying (
                          Workouts::IntensityUnit::PercentMaxHR)));
    unitBox->addItem (tr ("Heart Rate Zone"),
                      QVariant::fromValue (std::to_underlying (
                          Workouts::IntensityUnit::HeartRateZone)));
    unitLayout->addRow (tr ("Intensity"), unitBox);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *durationUnitBox = new QComboBox (unitGroup);
    m_durationUnitBox = durationUnitBox;
    durationUnitBox->addItem (tr ("Seconds"), 0);
    durationUnitBox->addItem (tr ("Minutes"), 1);
    unitLayout->addRow (tr ("Duration"), durationUnitBox);
    intervalLayout->addWidget (unitGroup);

    auto *intensityGroup = new QGroupBox (tr ("Intensity"), intervalFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *intensityLayout = new QFormLayout (intensityGroup);
    intensityLayout->setContentsMargins (12, 20, 20, 12);
    intensityLayout->setVerticalSpacing (25);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *intensityValue = new QSpinBox (intensityGroup);
    m_intensityValue = intensityValue;
    intensityValue->setRange (1, 2000);
    intensityValue->setSuffix (" " + unitBox->currentText ());
    QObject::connect (unitBox, &QComboBox::currentTextChanged,
                      [intensityValue, unitBox] (const QString &text)
                        { intensityValue->setSuffix (" " + text); });
    intensityValue->setValue (100);
    QObject::connect (intensityValue, &QSpinBox::valueChanged, this,
                      &MainWindowUI::onIntensityChanged);
    intensityLayout->addRow (tr ("Intensity"), intensityValue);
    intervalLayout->addWidget (intensityGroup);

    auto *durationGroup = new QGroupBox (tr ("Duration"), intervalFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *durationLayout = new QFormLayout (durationGroup);
    durationLayout->setContentsMargins (12, 20, 20, 12);
    durationLayout->setVerticalSpacing (25);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *durationValue = new QSpinBox (durationGroup);
    m_durationValue = durationValue;
    durationValue->setRange (1, 3600);
    durationValue->setSuffix (QStringLiteral (" sec"));
    QObject::connect (
        durationUnitBox, &QComboBox::currentIndexChanged,
        [durationValue] (int index)
          {
            if (index == 0)
              { // Seconds
                durationValue->setRange (1, 3600);
                durationValue->setSuffix (QStringLiteral (" sec"));
              }
            else
              { // Minutes
                durationValue->setRange (1, 60);
                durationValue->setSuffix (QStringLiteral (" min"));
              }
          });
    durationValue->setValue (60);
    QObject::connect (durationValue, &QSpinBox::valueChanged, this,
                      &MainWindowUI::onDurationChanged);
    durationLayout->addRow (tr ("Duration"), durationValue);
    intervalLayout->addWidget (durationGroup);

    auto *subIntervalGroup
        = new QGroupBox (tr ("Sub-intervals"), intervalFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *subIntervalLayout = new QGridLayout (subIntervalGroup);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *subIntervalIntensity = new QSpinBox (subIntervalGroup);
    m_subIntervalIntensity = subIntervalIntensity;
    subIntervalIntensity->setRange (1, 2000);
    subIntervalIntensity->setSuffix (" " + unitBox->currentText ());
    QObject::connect (unitBox, &QComboBox::currentTextChanged,
                      [subIntervalIntensity, unitBox] (const QString &text)
                        { subIntervalIntensity->setSuffix (" " + text); });
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    subIntervalLayout->addWidget (new QLabel (tr ("Intensity")), 0, 0);
    subIntervalLayout->addWidget (subIntervalIntensity, 0, 1);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *subIntervalDuration = new QSpinBox (subIntervalGroup);
    m_subIntervalDuration = subIntervalDuration;
    subIntervalDuration->setRange (1, 3600);
    subIntervalDuration->setSuffix (QStringLiteral (" sec"));
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    subIntervalLayout->addWidget (new QLabel (tr ("Duration")), 1, 0);
    subIntervalLayout->addWidget (subIntervalDuration, 1, 1);

    auto *addSubIntervalButton
        = new QPushButton (tr ("&Add"), subIntervalGroup);
    m_addSubIntervalButton = addSubIntervalButton;
    QObject::connect (addSubIntervalButton, &QPushButton::clicked, this,
                      &MainWindowUI::addSubIntervalAction);
    subIntervalLayout->addWidget (addSubIntervalButton, 2, 0);
    auto *removeSubIntervalButton
        = new QPushButton (tr ("&Remove"), subIntervalGroup);
    m_removeSubIntervalButton = removeSubIntervalButton;
    removeSubIntervalButton->setEnabled (false);
    QObject::connect (removeSubIntervalButton, &QPushButton::clicked, this,
                      &MainWindowUI::removeSubIntervalAction);
    subIntervalLayout->addWidget (removeSubIntervalButton, 2, 1);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *subIntervalList = new QListView (subIntervalGroup);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    subIntervalList->setModel (new QStandardItemModel (subIntervalList));
    subIntervalLayout->addWidget (subIntervalList, 3, 0, 1, 2);
    intervalLayout->addWidget (subIntervalGroup);

    auto *repeatGroup = new QGroupBox (tr ("Repeats"), intervalFrame);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatLayout = new QGridLayout (repeatGroup);

    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatDetailLayout = new QFormLayout ();
    repeatDetailLayout->setContentsMargins (6, 6, 6, 6);
    repeatDetailLayout->setVerticalSpacing (10);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatBegin = new QComboBox (repeatGroup);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatEnd = new QComboBox (repeatGroup);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatTimes = new QSpinBox (repeatGroup);
    repeatTimes->setRange (1, 100);
    repeatDetailLayout->addRow (tr ("Begin"), repeatBegin);
    repeatDetailLayout->addRow (tr ("End"), repeatEnd);
    repeatDetailLayout->addRow (tr ("Times"), repeatTimes);
    repeatLayout->addLayout (repeatDetailLayout, 0, 0, 1, 0);
    auto *addRepeatButton = new QPushButton (tr ("&Add"), repeatGroup);
    repeatLayout->addWidget (addRepeatButton, 1, 0);
    auto *removeRepeatButton = new QPushButton (tr ("&Remove"), repeatGroup);
    removeRepeatButton->setEnabled (false);
    repeatLayout->addWidget (removeRepeatButton, 1, 1);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto *repeatList = new QListView (repeatGroup);
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    repeatList->setModel (new QStandardItemModel (repeatList));
    repeatLayout->addWidget (repeatList, 2, 0, 1, 2);
    intervalLayout->addWidget (repeatGroup);

    // Keep sections at the top instead of stretching them vertically.
    intervalLayout->addStretch (1);
    intervalFrame->setStyleSheet (frameStyleSheet);
    return intervalFrame;
  }
  void createRightPanel ()
  {
    // Qt parent or layout owns the widget.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    m_rightPanelStack = new QStackedWidget (m_splitter);
    m_rightPanelStack->addWidget (initialView ());
    m_rightPanelStack->addWidget (workoutPanel ());
    m_rightPanelStack->addWidget (intervalPanel ());
    m_rightPanelStack->setCurrentIndex (initialViewIndex);
    m_splitter->addWidget (m_rightPanelStack);
  }

private:
  void openFile ()
  {
    auto defaultDir
        = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

    QFileDialog dialog (this);
    dialog.setFileMode (QFileDialog::ExistingFile);
    dialog.setNameFilter (tr ("Workout files (*.fit *.plan *.erg *.mrc)"));
    dialog.setFilter (QDir::Files | QDir::Dirs | QDir::Drives | QDir::NoDot
                      | QDir::NoDotAndDotDot);
    dialog.setDirectory (defaultDir);

    if (dialog.exec () == QDialog::Accepted)
      {

        const auto &fileNameString = dialog.selectedFiles ().value (0);
        std::filesystem::path file (fileNameString.toStdString ());

        if (auto retVal{ Workouts::openFile (file) }; retVal)
          {
            auto openedWorkout = std::make_unique<Workouts::Workout> (
                std::move (retVal.value ()));

            // PowerZone intensities outside 1-7 are developer errors once
            // loaded (the colour lookup terminates); reject the file here so
            // the user is informed instead.
            if (const auto zoneError{ validatePowerZones (*openedWorkout) };
                !zoneError)
              {
                QMessageBox::critical (
                    this, QObject::tr ("Error opening file"),
                    QString::fromStdString (zoneError.error ()));
                return;
              }

            m_workout = std::move (openedWorkout);
            m_workoutTreeModel->reload (m_workout.get ());
            m_workoutView->reload (m_workout.get ());
            m_fileName = fileNameString;
          }
        else
          {
            QMessageBox::critical (
                this, QObject::tr ("Error opening file"),
                QString (QObject::tr ("Cannot open file. "))
                    .arg (QString::fromStdString (retVal.error ())));
          }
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
            QString (QObject::tr ("Cannot save file. "))
                .arg (QString::fromStdString (retVal.error ())));
      }
  }

  void saveFileAs ()
  {
    auto defaultDir
        = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

    QFileDialog dialog (this, QObject::tr ("Save workout as"));
    dialog.setFileMode (QFileDialog::AnyFile);
    dialog.setAcceptMode (QFileDialog::AcceptMode::AcceptSave);
    dialog.setNameFilter (tr ("Workout files (*.fit *.plan *.erg *.mrc)"));
    dialog.setDirectory (defaultDir);
    if (!m_fileName.isEmpty ())
      {
        dialog.selectFile (m_fileName);
      }

    if (dialog.exec () == QDialog::Accepted)
      {
        const auto &fileNameString = dialog.selectedFiles ().value (0);
        std::filesystem::path file (fileNameString.toStdString ());

        if (auto retVal{ m_workout->saveFile (file) }; retVal)
          {
            m_fileName = fileNameString;
          }
        else
          {
            QMessageBox::critical (
                this, QObject::tr ("Error saving file"),
                QString (QObject::tr ("Cannot save file. "))
                    .arg (QString::fromStdString (retVal.error ())));
          }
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
        const auto zone{ intensity.getTarget (Workouts::Level::Low) };
        if (zone < std::to_underlying (Workouts::PWZ::P1)
            || zone > std::to_underlying (Workouts::PWZ::P7))
          {
            return std::unexpected (
                std::format ("Power zone {} is out of range (1-7).", zone));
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

    const auto interval{ m_workout->intervalAt (m_selectedPath) };
    if (interval)
      {
        populateIntervalPanel (interval.value ());
      }
    m_rightPanelStack->setCurrentIndex (intervalPanelIndex);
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
    const auto index{ m_workoutTreeModel->index (static_cast<int> (row), 0) };
    if (index.isValid ())
      {
        m_treeView->selectionModel ()->select (
            index,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
      }
  }

  void populateIntervalPanel (const Workouts::Interval *interval)
  {
    if (interval == nullptr)
      {
        return;
      }
    m_populatingFields = true;

    const auto unitIndex = m_unitBox->findData (QVariant::fromValue (
        std::to_underlying (interval->getIntensity ().getType ())));
    if (unitIndex >= 0)
      {
        m_unitBox->setCurrentIndex (unitIndex);
      }

    m_intensityValue->setValue (static_cast<int> (
        interval->getIntensity ().getTarget (Workouts::Level::Low)));

    m_durationUnitBox->setCurrentIndex (0); // seconds
    m_durationValue->setValue (
        static_cast<int> (interval->getDuration ().count ()));

    m_populatingFields = false;
  }

  void updateButtonStates ()
  {
    const bool isInterval{ m_selectedNodeType == NodeType::IntervalType };
    m_removeIntervalAction->setEnabled (isInterval
                                        && m_selectedPath.size () == 1);
    m_removeSubIntervalButton->setEnabled (isInterval
                                           && m_selectedPath.size () >= 2);
    m_addSubIntervalButton->setEnabled (isInterval);
  }

  // --- Mutation actions (writes go through the workoutlib public API) ---

  void onFtpChanged (int ftp)
  {
    m_workout->setFtp (static_cast<std::uint16_t> (ftp));
    refreshModelAndView ();
  }

  void onIntensityChanged (int value)
  {
    using namespace Workouts;
    if (m_populatingFields || m_selectedPath.empty ()
        || m_selectedNodeType != NodeType::IntervalType)
      {
        return;
      }
    const auto interval{ m_workout->intervalAt (m_selectedPath) };
    if (!interval)
      {
        return;
      }
    const auto unit
        = static_cast<IntensityUnit> (m_unitBox->currentData ().toUInt ());
    interval.value ()->setIntensity (
        Intensity{ IntensityPair{ static_cast<std::uint16_t> (value),
                                  static_cast<std::uint16_t> (value) },
                   unit });
    refreshModelAndView ();
    selectItemInTree (m_workoutTreeModel->itemForInterval (interval.value ()));
  }

  void onDurationChanged (int value)
  {
    if (m_populatingFields || m_selectedPath.empty ()
        || m_selectedNodeType != NodeType::IntervalType)
      {
        return;
      }
    const auto interval{ m_workout->intervalAt (m_selectedPath) };
    if (!interval)
      {
        return;
      }
    const bool inMinutes{ m_durationUnitBox->currentData ().toInt () == 1 };
    interval.value ()->setDuration (
        std::chrono::seconds (inMinutes ? value * secondsPerMinute : value));
    refreshModelAndView ();
    selectItemInTree (m_workoutTreeModel->itemForInterval (interval.value ()));
  }

  void addTopLevelIntervalAction ()
  {
    using namespace Workouts;
    m_workout->addInterval (Interval{
        Intensity{ IntensityPair{ defaultIntensity, defaultIntensity },
                   IntensityUnit::Watts },
        std::chrono::seconds (defaultDurationSeconds) });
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
    const auto interval{ m_workout->intervalAt (m_selectedPath) };
    if (!interval)
      {
        return;
      }
    const auto unit
        = static_cast<IntensityUnit> (m_unitBox->currentData ().toUInt ());
    interval.value ()->addSubInterval (Interval{
        Intensity{ IntensityPair{ static_cast<std::uint16_t> (
                                      m_subIntervalIntensity->value ()),
                                  static_cast<std::uint16_t> (
                                      m_subIntervalIntensity->value ()) },
                   unit },
        std::chrono::seconds (m_subIntervalDuration->value ()) });
    refreshModelAndView ();
    selectItemInTree (m_workoutTreeModel->itemForInterval (interval.value ()));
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
    refreshModelAndView ();
    clearIntervalSelection ();
  }

  void refreshModelAndView ()
  {
    m_workoutTreeModel->reload (m_workout.get ());
    m_workoutView->reload (m_workout.get ());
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
  static const constexpr int minimumFrameWidth{ 270 };
  static const constexpr int layoutSpacing{ 14 };
  const QFont titleFont{ "Adwaita sans", 14, QFont::DemiBold };

  QFont title;
  QMenuBar *m_menu;
  QToolBar *m_toolBar;
  QMenu *m_fileMenu;
  QSplitter *m_splitter;
  WorkoutModel *m_workoutTreeModel;
  WorkoutView *m_workoutView;
  QTreeView *m_treeView;
  QGraphicsScene *m_scene;
  Workout m_workout;
  QString m_fileName;

  // Right-panel stack and interval-panel widgets (assigned during
  // construction; handlers only run once the window is built).
  QStackedWidget *m_rightPanelStack{ nullptr };
  QSpinBox *m_ftpSpinBox{ nullptr };
  QComboBox *m_unitBox{ nullptr };
  QComboBox *m_durationUnitBox{ nullptr };
  QSpinBox *m_intensityValue{ nullptr };
  QSpinBox *m_durationValue{ nullptr };
  QSpinBox *m_subIntervalIntensity{ nullptr };
  QSpinBox *m_subIntervalDuration{ nullptr };
  QPushButton *m_addSubIntervalButton{ nullptr };
  QPushButton *m_removeSubIntervalButton{ nullptr };
  QAction *m_removeIntervalAction{ nullptr };

  // Current selection: the interval path (top-level index followed by
  // sub-interval indices) and the node kind of the selected row.
  std::vector<std::size_t> m_selectedPath;
  NodeType m_selectedNodeType{ NodeType::WorkoutType };

  // Suppresses field write-back while the panel is populated on selection.
  bool m_populatingFields{ false };

  static constexpr int initialViewIndex{ 0 };
  static constexpr int intervalPanelIndex{ 2 };
  static constexpr std::uint16_t defaultIntensity{ 100 };
  static constexpr int defaultDurationSeconds{ 60 };
  static constexpr int ftpMinWatts{ 1 };
  static constexpr int ftpMaxWatts{ 700 };
  static constexpr int secondsPerMinute{ 60 };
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

  // Replaces the loaded workout the way openFile does (minus the dialog):
  // new workout, model/view reload, cleared selection.
  static void loadWorkout (MainWindowUI &window, Workouts::Workout workout)
  {
    window.m_workout
        = std::make_unique<Workouts::Workout> (std::move (workout));
    window.refreshModelAndView ();
    window.clearIntervalSelection ();
  }

  static QTreeView *treeView (MainWindowUI &window)
  { return window.m_treeView; }

  static WorkoutModel *treeModel (MainWindowUI &window)
  { return window.m_workoutTreeModel; }

  static WorkoutView *workoutView (MainWindowUI &window)
  { return window.m_workoutView; }

  static QStackedWidget *panelStack (MainWindowUI &window)
  { return window.m_rightPanelStack; }

  static QSpinBox *ftpSpinBox (MainWindowUI &window)
  { return window.m_ftpSpinBox; }

  static QSpinBox *intensityValue (MainWindowUI &window)
  { return window.m_intensityValue; }

  static QSpinBox *durationValue (MainWindowUI &window)
  { return window.m_durationValue; }

  static QSpinBox *subIntervalIntensity (MainWindowUI &window)
  { return window.m_subIntervalIntensity; }

  static QSpinBox *subIntervalDuration (MainWindowUI &window)
  { return window.m_subIntervalDuration; }

  static QPushButton *addSubIntervalButton (MainWindowUI &window)
  { return window.m_addSubIntervalButton; }

  static QPushButton *removeSubIntervalButton (MainWindowUI &window)
  { return window.m_removeSubIntervalButton; }

  static QAction *removeIntervalAction (MainWindowUI &window)
  { return window.m_removeIntervalAction; }

  static std::vector<std::size_t> selectedPath (const MainWindowUI &window)
  { return window.m_selectedPath; }

  static NodeType selectedNodeType (const MainWindowUI &window)
  { return window.m_selectedNodeType; }

  static int intervalPanelIndex () { return MainWindowUI::intervalPanelIndex; }

  static Workouts::voidReturn
  validatePowerZones (MainWindowUI &window, const Workouts::Workout &workout)
  { return window.validatePowerZones (workout); }
};
