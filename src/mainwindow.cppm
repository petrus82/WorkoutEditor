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

public:
  explicit MainWindowUI ()
      : m_menu (new QMenuBar (this)), m_toolBar (new QToolBar (this)),
        m_workout (std::make_unique<Workouts::Workout> ("My workout",
                                                        "My workout notes."))
  {
    using namespace Workouts;
    m_workout->addInterval (
        Interval{ Intensity{ IntensityPair{ 160, 210 }, IntensityUnit::Watts },
                  std::chrono::seconds (600) });
    m_workout->setFtp (320);
    Interval hit{ Intensity{ IntensityPair{ 105, 120 },
                             IntensityUnit::PercentFTP },
                  std::chrono::seconds (30) };
    hit.addSubInterval (Interval{
        Intensity{ IntensityPair{ 55, 60 }, IntensityUnit::PercentFTP },
        std::chrono::seconds (30) });
    hit.addSubInterval (Interval{
        Intensity{ IntensityPair{ 50, 54 }, IntensityUnit::PercentFTP },
        std::chrono::minutes (5) });
    hit.addRepeat (Repeat{ .begin = -1, .end = 0, .times = 12 });
    hit.addRepeat (Repeat{ .begin = 1, .end = 1, .times = 4 });
    m_workout->addInterval (std::move (hit));

    addMenues ();
    setWindowState (Qt::WindowMaximized);
    QWidget *center = new QWidget ();
    this->setCentralWidget (center);
    QHBoxLayout *centralLayout = new QHBoxLayout (center);
    m_splitter = new QSplitter ();
    centralLayout->addWidget (m_splitter);

    createLeftPanel ();
    createCenterPanel ();
    createRightPanel ();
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
    auto *leftFrame = new QFrame ();
    leftFrame->setFrameShape (QFrame::NoFrame);
    leftFrame->setMinimumWidth (minimumFrameWidth);
    leftFrame->setStyleSheet (frameStyleSheet);
    auto *leftLayout = new QVBoxLayout (leftFrame);
    leftLayout->setContentsMargins (layoutMargin);
    leftLayout->setSpacing (layoutSpacing);
    auto *leftLabel = new QLabel (tr ("Workout"));
    leftLabel->setFont (titleFont);
    leftLayout->addWidget (leftLabel);

    m_treeView = new QTreeView (leftFrame);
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
    auto *centerPanel = new QWidget (m_splitter);
    auto *centerLayout = new QVBoxLayout (centerPanel);
    centerLayout->setContentsMargins (layoutMargin);
    centerLayout->setSpacing (layoutSpacing);

    // Top row: power zone labels
    auto *topFrame = new QFrame (centerPanel);
    topFrame->setFrameShape (QFrame::NoFrame);

    auto *topLayout = new QHBoxLayout (topFrame);
    topLayout->setContentsMargins (0, 0, 0, 0);
    topLayout->setSpacing (6);

    auto *ftpLabel = new QLabel ("FTP: ");
    auto *ftp = new QSpinBox ();
    ftp->setSuffix (tr (" watts"));
    ftp->setRange (1, 700);
    ftp->setValue (m_workout->getFtp ());
    ftp->setAlignment (Qt::AlignHCenter);
    ftp->setStyleSheet (R"(
        margin-left: 8 px;
        margin-right: 8 px;
        )");
    ftpLabel->setBuddy (ftp);

    topLayout->addWidget (ftpLabel);
    topLayout->addWidget (ftp);

    // Push labels to the right
    topLayout->addStretch (1);
    for (int i = 0; i < zoneColors.size (); ++i)
      {
        auto *zoneWidget = new QWidget (topFrame);
        auto *zoneLayout = new QHBoxLayout (zoneWidget);
        zoneLayout->setContentsMargins (0, 0, 0, 0);
        zoneLayout->setSpacing (5);

        // Colored square
        auto *colorLabel = new QLabel (zoneWidget);
        colorLabel->setFixedSize (14, 14);
        colorLabel->setStyleSheet (
            QString ("background-color: %1; border-radius: 3px;")
                .arg (zoneColors[i].name ()));

        // Zone name
        auto *textLabel = new QLabel (QString ("Z%1").arg (i + 1), zoneWidget);

        // Power range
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
    m_workoutView = new WorkoutView (m_workout.get (), centerPanel);
    centerLayout->addWidget (m_workoutView, 1);

    // Add the entire center panel to the splitter
    m_splitter->addWidget (centerPanel);
  }

  QFrame *initialView ()
  {
    auto *initialFrame = new QFrame ();
    initialFrame->setFrameShape (QFrame::NoFrame);

    auto *initialLayout = new QVBoxLayout (initialFrame);
    initialLayout->setContentsMargins (layoutMargin);
    initialLayout->setSpacing (layoutSpacing);

    // Header
    auto *initialLabel = new QLabel (tr ("Workout Editor"));
    initialLabel->setObjectName ("panelTitle");
    initialLabel->setFont (titleFont);

    initialLayout->addWidget (initialLabel);

    // Separator
    auto *separator = new QFrame ();
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);

    initialLayout->addWidget (separator);

    // Welcome card
    auto *welcomeCard = new QFrame ();
    welcomeCard->setObjectName ("welcomeCard");
    welcomeCard->setFrameShape (QFrame::StyledPanel);
    welcomeCard->setStyleSheet ("QFrame#welcomeCard {"
                                "    background-color: palette(base);"
                                "    border: 1px solid palette(mid);"
                                "    border-radius: 5px;"
                                "}");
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
    auto *workoutFrame = new QFrame ();
    workoutFrame->setObjectName ("workoutPropertiesPanel");
    workoutFrame->setFrameShape (QFrame::NoFrame);
    workoutFrame->setMinimumWidth (minimumFrameWidth);
    auto *workoutLayout = new QVBoxLayout (workoutFrame);
    workoutLayout->setContentsMargins (layoutMargin);
    workoutLayout->setSpacing (layoutSpacing);

    // Header
    auto *rightLabel = new QLabel (tr ("Workout Properties"));
    rightLabel->setObjectName ("panelTitle");
    rightLabel->setFont (titleFont);

    workoutLayout->addWidget (rightLabel);

    // Horizontal separator
    auto *separator = new QFrame (workoutFrame);
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);
    workoutLayout->addWidget (separator);

    // Workout details
    auto *workoutDetails
        = new QGroupBox (tr ("Workout Details"), workoutFrame);
    auto *detailsLayout = new QVBoxLayout (workoutDetails);

    auto *nameLabel = new QLabel (tr ("Workout name"));
    auto *name = new QLineEdit ();
    name->setPlaceholderText (tr ("Workout name"));
    nameLabel->setBuddy (name);
    detailsLayout->addWidget (nameLabel);
    detailsLayout->addSpacing (20);
    detailsLayout->addWidget (name);
    detailsLayout->addSpacing (25);

    auto *notesLabel = new QLabel (tr ("Workout notes"));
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
    auto *intervalFrame = new QFrame ();
    intervalFrame->setObjectName ("intervalPropertiesPanel");
    intervalFrame->setFrameShape (QFrame::NoFrame);
    intervalFrame->setMinimumWidth (minimumFrameWidth);
    auto *intervalLayout = new QVBoxLayout (intervalFrame);
    intervalLayout->setContentsMargins (layoutMargin);
    intervalLayout->setSpacing (layoutSpacing);

    // Header
    auto *rightLabel = new QLabel (tr ("Interval Properties"));
    rightLabel->setObjectName ("panelTitle");
    rightLabel->setFont (titleFont);

    intervalLayout->addWidget (rightLabel);

    // Horizontal separator
    auto *separator = new QFrame (intervalFrame);
    separator->setFrameShape (QFrame::HLine);
    separator->setFrameShadow (QFrame::Sunken);
    intervalLayout->addWidget (separator);

    auto *unitGroup = new QGroupBox (tr ("Units"), intervalFrame);
    auto *unitLayout = new QFormLayout (unitGroup);
    unitLayout->setContentsMargins (12, 20, 20, 12);
    unitLayout->setVerticalSpacing (25);
    auto *unitBox = new QComboBox (unitGroup);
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
    auto *durationUnitBox = new QComboBox (unitGroup);
    durationUnitBox->addItem (tr ("Seconds"), 0);
    durationUnitBox->addItem (tr ("Minutes"), 1);
    unitLayout->addRow (tr ("Duration"), durationUnitBox);
    intervalLayout->addWidget (unitGroup);

    auto *intensityGroup = new QGroupBox (tr ("Intensity"), intervalFrame);
    auto *intensityLayout = new QFormLayout (intensityGroup);
    intensityLayout->setContentsMargins (12, 20, 20, 12);
    intensityLayout->setVerticalSpacing (25);

    auto *intensityValue = new QSpinBox (intensityGroup);
    intensityValue->setRange (1, 2000);
    intensityValue->setSuffix (" " + unitBox->currentText ());
    QObject::connect (unitBox, &QComboBox::currentTextChanged,
                      [intensityValue, unitBox] (const QString &text)
                        { intensityValue->setSuffix (" " + text); });
    intensityValue->setValue (100);
    intensityLayout->addRow (tr ("Intensity"), intensityValue);
    intervalLayout->addWidget (intensityGroup);

    auto *durationGroup = new QGroupBox (tr ("Duration"), intervalFrame);
    auto *durationLayout = new QFormLayout (durationGroup);
    durationLayout->setContentsMargins (12, 20, 20, 12);
    durationLayout->setVerticalSpacing (25);

    auto *durationValue = new QSpinBox (durationGroup);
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
    durationLayout->addRow (tr ("Duration"), durationValue);
    intervalLayout->addWidget (durationGroup);

    auto *subIntervalGroup
        = new QGroupBox (tr ("Sub-intervals"), intervalFrame);
    auto *subIntervalLayout = new QGridLayout (subIntervalGroup);

    auto *subIntervalIntensity = new QSpinBox (subIntervalGroup);
    subIntervalIntensity->setRange (1, 2000);
    subIntervalIntensity->setSuffix (" " + unitBox->currentText ());
    QObject::connect (unitBox, &QComboBox::currentTextChanged,
                      [subIntervalIntensity, unitBox] (const QString &text)
                        { subIntervalIntensity->setSuffix (" " + text); });
    subIntervalLayout->addWidget (new QLabel (tr ("Intensity")), 0, 0);
    subIntervalLayout->addWidget (subIntervalIntensity, 0, 1);

    auto *subIntervalDuration = new QSpinBox (subIntervalGroup);
    subIntervalDuration->setRange (1, 3600);
    subIntervalDuration->setSuffix (QStringLiteral (" sec"));
    subIntervalLayout->addWidget (new QLabel (tr ("Duration")), 1, 0);
    subIntervalLayout->addWidget (subIntervalDuration, 1, 1);

    auto *addSubIntervalButton
        = new QPushButton (tr ("&Add"), subIntervalGroup);
    subIntervalLayout->addWidget (addSubIntervalButton, 2, 0);
    auto *removeSubIntervalButton
        = new QPushButton (tr ("&Remove"), subIntervalGroup);
    removeSubIntervalButton->setEnabled (false);
    subIntervalLayout->addWidget (removeSubIntervalButton, 2, 1);
    auto *subIntervalList = new QListView (subIntervalGroup);
    subIntervalList->setModel (new QStandardItemModel (subIntervalList));
    subIntervalLayout->addWidget (subIntervalList, 3, 0, 1, 2);
    intervalLayout->addWidget (subIntervalGroup);

    auto *repeatGroup = new QGroupBox (tr ("Repeats"), intervalFrame);
    auto *repeatLayout = new QGridLayout (repeatGroup);

    auto *repeatDetailLayout = new QFormLayout ();
    repeatDetailLayout->setContentsMargins (6, 6, 6, 6);
    repeatDetailLayout->setVerticalSpacing (10);
    auto *repeatBegin = new QComboBox (repeatGroup);
    auto *repeatEnd = new QComboBox (repeatGroup);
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
    auto *repeatList = new QListView (repeatGroup);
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
    auto *stackedWidget = new QStackedWidget (m_splitter);
    stackedWidget->addWidget (initialView ());
    stackedWidget->addWidget (workoutPanel ());
    stackedWidget->addWidget (intervalPanel ());
    stackedWidget->setCurrentIndex (2);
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
            m_workout = std::make_unique<Workouts::Workout> (
                std::move (retVal.value ()));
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
};