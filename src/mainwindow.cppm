module;

#include <QObject>
#include <QMainWindow>
#include <QMenuBar>
#include <QLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QPlainTextEdit>
#include <QFont>
#include <QFrame>
#include <QToolBar>
#include <QSplitter>
#include <QTreeView>
#include <QStandardItemModel>
#include <QListView>
#include <QWidget>
#include <QColor>
#include <QGraphicsScene>
#include <QGraphicsView>

export module mainwindow;
import std;
import workoutlib;
import workoutitem;

using namespace Qt::StringLiterals;
using namespace QColorConstants;
using Workout = std::unique_ptr<Workouts::Workout>;

export class MainWindowUI : public QMainWindow
{
  Q_OBJECT

public:
  explicit MainWindowUI () : 
    m_menu(new QMenuBar(this)),
    m_toolBar (new QToolBar(this)), 
    m_workout (std::make_unique<Workouts::Workout>("My workout", "My workout notes."))
    {
      using namespace Workouts;
      m_workout->addInterval(Interval{Intensity{IntensityPair{160, 210}, IntensityUnit::Watts, 320}, std::chrono::seconds(600)});
      m_workout->setFtp(320);
      Interval hit{Intensity{IntensityPair{105, 120}, IntensityUnit::PercentFTP, 320}, std::chrono::seconds(30)};
      hit.addSubInterval(Interval{Intensity{IntensityPair{55,60}, IntensityUnit::Watts, 320}, std::chrono::seconds(30)});
      hit.addSubInterval(Interval{Intensity{IntensityPair{1,1}, IntensityUnit::PowerZone, 320}, std::chrono::minutes(10)});
      hit.addRepeat(Repeat{.begin=-1, .end=0, .times=12});
      hit.addRepeat(Repeat{.begin=1, .end=1, .times=4});
      m_workout->addInterval(std::move(hit));

      addMenues();
      setWindowState(Qt::WindowMaximized);
      QWidget *center = new QWidget();
      this->setCentralWidget(center);
      QHBoxLayout *centralLayout = new QHBoxLayout(center);
      m_splitter = new QSplitter();
      centralLayout->addWidget(m_splitter);

      createLeftPanel();
      createCenterPanel();
      createRightPanel();
      m_splitter->setOrientation(Qt::Horizontal);
      m_splitter->setChildrenCollapsible(false);
      m_splitter->setStretchFactor(0, 0);
      m_splitter->setStretchFactor(1, 1);
      m_splitter->setStretchFactor(2, 0);
      m_splitter->setSizes({260, 900, 310});
    }

  void addMenues () 
  {
    m_fileMenu = menuBar()->addMenu(QObject::tr("&Files"));
    
    QAction* newAction = new QAction(QIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentNew)), "&New", m_menu);
    QAction* openAction = new QAction(QIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentOpen)), "&Open...", m_menu);
    QAction* saveAction = new QAction(QIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentSave)), "&Save", m_menu);
    QAction* saveAsAction = new QAction(QIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentSaveAs)), "Save &as...", m_menu);
    QAction* quitAction = new QAction(QIcon(QIcon::fromTheme(QIcon::ThemeIcon::ApplicationExit)), "&Quit", m_menu);
    
    m_fileMenu->addAction(newAction);
    m_fileMenu->addAction(openAction);
    m_fileMenu->addAction(saveAction);
    m_fileMenu->addAction(saveAsAction);
    m_fileMenu->addAction(quitAction);

    addToolBar(Qt::ToolBarArea::TopToolBarArea, m_toolBar);
    m_toolBar->addAction(newAction);
    m_toolBar->addAction(openAction);
    m_toolBar->addAction(saveAction);
    m_toolBar->addAction(saveAsAction);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonStyle::ToolButtonTextBesideIcon);
    m_toolBar->setStyleSheet(R"(
      QToolButton {
          margin-left: 6px;
          margin-right: 6px;
      })");
    m_toolBar->setContentsMargins(10, 10, 10, 10);
  }

  void createLeftPanel()
  {
      auto *leftFrame = new QFrame();
      leftFrame->setFrameShape(QFrame::NoFrame);
      leftFrame->setMinimumWidth(minimumFrameWidth);
      leftFrame->setStyleSheet(frameStyleSheet);
      auto *leftLayout = new QVBoxLayout(leftFrame);
      leftLayout->setContentsMargins(layoutMargin);
      leftLayout->setSpacing(layoutSpacing);
      auto *leftLabel = new QLabel(tr("Workout"));
      leftLabel->setFont(titleFont);
      leftLayout->addWidget(leftLabel);

      m_treeView = new QTreeView(leftFrame);
      m_workoutTreeModel = new WorkoutModel(m_workout.get(), zoneColors, this);
      m_treeView->setModel(m_workoutTreeModel);
      m_treeView->setHeaderHidden(true);
      m_treeView->setUniformRowHeights(true);
      m_treeView->expandAll();
      leftLayout->addWidget(m_treeView);

      m_splitter->addWidget(leftFrame);
  }  
  
  void createCenterPanel()
  {
      auto *centerPanel = new QWidget(m_splitter);
      auto *centerLayout = new QVBoxLayout(centerPanel);
      centerLayout->setContentsMargins(layoutMargin);
      centerLayout->setSpacing(layoutSpacing);

      // Top row: power zone labels
      auto *topFrame = new QFrame(centerPanel);
      topFrame->setFrameShape(QFrame::NoFrame);

      auto *topLayout = new QHBoxLayout(topFrame);
      topLayout->setContentsMargins(0, 0, 0, 0);
      topLayout->setSpacing(6);
      
      auto *ftpLabel = new QLabel("FTP: ");
      auto *ftp = new QSpinBox();
      ftp->setSuffix(tr(" watts"));
      ftp->setRange(1,700);
      ftp->setValue(m_workout->getFtp());
      ftp->setAlignment(Qt::AlignHCenter);
      ftp->setStyleSheet(R"(
        margin-left: 8 px;
        margin-right: 8 px;
        )");
      ftpLabel->setBuddy(ftp);
      
      topLayout->addWidget(ftpLabel);
      topLayout->addWidget(ftp);

      // Push labels to the right
      topLayout->addStretch(1);
      for (int i = 0; i < zoneColors.size(); ++i) {
        auto *zoneWidget = new QWidget(topFrame);
        auto *zoneLayout = new QHBoxLayout(zoneWidget);
        zoneLayout->setContentsMargins(0, 0, 0, 0);
        zoneLayout->setSpacing(5);

        // Colored square
        auto *colorLabel = new QLabel(zoneWidget);
        colorLabel->setFixedSize(14, 14);
        colorLabel->setStyleSheet(QString(
            "background-color: %1; border-radius: 3px;"
        ).arg(zoneColors[i].name()));

        // Zone name
        auto *textLabel = new QLabel(QString("Z%1").arg(i + 1), zoneWidget);
        
        // Power range
        auto *rangeLabel = new QLabel(zoneRanges[i], zoneWidget);
        rangeLabel->setStyleSheet(R"(
          color: gray;
          margin-left: 4 px;
          margin-right: 8 px;
          )");

        zoneLayout->addWidget(colorLabel);
        zoneLayout->addWidget(textLabel);
        zoneLayout->addWidget(rangeLabel);

        topLayout->addWidget(zoneWidget);
      }
      centerLayout->addWidget(topFrame);

      // Workout graphics
      m_scene = new QGraphicsScene(centerPanel);
      m_scene->setSceneRect(0, 0, 1000, 300);

      m_scene->addRect(0, 0, 60, 200, zone1Pen, QBrush(zone1));
      m_scene->addRect(60, 0, 60, 250, zone2Pen, QBrush(zone2));

      auto *view = new QGraphicsView(m_scene, centerPanel);
      view->scale(1, -1);
      view->setRenderHint(QPainter::Antialiasing);
      view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      centerLayout->addWidget(view, 1);
      view->show();

      // Add the entire center panel to the splitter
      m_splitter->addWidget(centerPanel);
  }
  
  void createRightPanel()
  {
      // Right side: Workout Properties
      auto *rightFrame = new QFrame();
      rightFrame->setObjectName("workoutPropertiesPanel");
      rightFrame->setFrameShape(QFrame::NoFrame);
      rightFrame->setMinimumWidth(minimumFrameWidth);
      auto *rightLayout = new QVBoxLayout(rightFrame);
      rightLayout->setContentsMargins(layoutMargin);
      rightLayout->setSpacing(layoutSpacing);

      // Header
      auto *rightLabel = new QLabel(tr("Workout Properties"));
      rightLabel->setObjectName("panelTitle");
      rightLabel->setFont(titleFont);

      rightLayout->addWidget(rightLabel);

      // Horizontal separator
      auto *separator = new QFrame(rightFrame);
      separator->setFrameShape(QFrame::HLine);
      separator->setFrameShadow(QFrame::Sunken);
      rightLayout->addWidget(separator);

      // Workout details
      auto *workoutDetails = new QGroupBox(tr("Workout Details"), rightFrame);
      auto *detailsLayout = new QVBoxLayout(workoutDetails);

      auto *nameLabel = new QLabel(tr("Workout name"));
      auto *name = new QLineEdit();
      name->setPlaceholderText(tr("Workout name"));
      nameLabel->setBuddy(name);
      detailsLayout->addWidget(nameLabel);
      detailsLayout->addSpacing(20);
      detailsLayout->addWidget(name);
      detailsLayout->addSpacing(25);

      auto *notesLabel = new QLabel(tr("Workout notes"));
      auto *notes = new QPlainTextEdit(workoutDetails);
      notes->setPlaceholderText(tr("Enter workout notes..."));
      notes->setFixedHeight(
          notes->fontMetrics().lineSpacing() * 2
          + notes->contentsMargins().top()
          + notes->contentsMargins().bottom()
          + 12
      );
      notesLabel->setBuddy(notes);
      detailsLayout->addWidget(notesLabel);
      detailsLayout->addSpacing(20);
      detailsLayout->addWidget(notes);
      detailsLayout->addSpacing(25);
      detailsLayout->setContentsMargins(12, 20, 20, 12);

      rightLayout->addWidget(workoutDetails);

      // Workout statistics
      auto *statistics = new QGroupBox(tr("Workout Statistics"), rightFrame);
      auto *statisticsLayout = new QFormLayout(statistics);
      statisticsLayout->setContentsMargins(12, 20, 20, 12);
      statisticsLayout->setHorizontalSpacing(12);
      statisticsLayout->setVerticalSpacing(30);

      auto *duration = new QLabel(tr("01:00:00"), statistics);
      auto *tss = new QLabel(tr("—"), statistics);
      auto *intensityFactor = new QLabel(tr("—"), statistics);
      auto *averagePower = new QLabel(tr("—"), statistics);
      auto *maximumPower = new QLabel(tr("—"), statistics);

      statisticsLayout->addRow(tr("Total duration"), duration);
      statisticsLayout->addRow(tr("TSS"), tss);
      statisticsLayout->addRow(tr("Intensity factor"), intensityFactor);
      statisticsLayout->addRow(tr("Average power"), averagePower);
      statisticsLayout->addRow(tr("Maximum power"), maximumPower);

      rightLayout->addWidget(statistics);

      // Keep sections at the top instead of stretching them vertically.
      rightLayout->addStretch(1);

      // Add the panel to the splitter explicitly.
      m_splitter->addWidget(rightFrame);
      rightFrame->setStyleSheet(frameStyleSheet);
  }

public slots:
  void menuClicked (QAction *action) {}
  void toolbarClicked (QAction *action) {}

private:

private:
  QColor zone1 {Qt::gray};
  QColor zone2 {Qt::blue};
  QColor zone3 {Qt::darkBlue};
  QColor zone4 {Qt::green};
  QColor zone5 {Qt::yellow};
  QColor zone6 {Qt::red};
  QColor zone7 {Qt::darkMagenta};
  const QList<QColor> zoneColors {zone1, zone2, zone3, zone4, zone5, zone6, zone7};
  const QStringList zoneRanges = 
  { QString("0\%-%1\%").arg(Workouts::pwZone.Z1.second),
    QString("%1\%-%2\%").arg<quint8>(Workouts::pwZone.Z2.first).arg<quint8>(Workouts::pwZone.Z2.second),
    QString("%1\%-%2\%").arg<quint8>(Workouts::pwZone.Z3.first).arg<quint8>(Workouts::pwZone.Z3.second),
    QString("%1\%-%2\%").arg<quint8>(Workouts::pwZone.Z4.first).arg<quint8>(Workouts::pwZone.Z4.second),
    QString("%1\%-%2\%").arg<quint8>(Workouts::pwZone.Z5.first).arg<quint8>(Workouts::pwZone.Z5.second),
    QString("%1\%-%2\%").arg<quint8>(Workouts::pwZone.Z6.first).arg<quint8>(Workouts::pwZone.Z6.second),
    QString(">%1\%").arg<quint8>(Workouts::pwZone.Z7.first)
  };

  QBrush zone1Brush {zone1};
  QPen zone1Pen     {zone1};
  QBrush zone2Brush {zone2};
  QPen zone2Pen     {zone2};
  QBrush zone3Brush {zone3};
  QPen zone3Pen     {zone3};
  QBrush zone4Brush {zone4};
  QPen zone4Pen     {zone4};
  QBrush zone5Brush {zone5};
  QPen zone5Pen     {zone5};
  QBrush zone6Brush {zone6};
  QPen zone6Pen     {zone6};
  QBrush zone7Brush {zone7};
  QPen zone7Pen     {zone7};

  const QString frameStyleSheet = QStringLiteral(R"(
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
  const QMargins layoutMargin {16,12,16,16};
  static const constexpr int minimumFrameWidth {270};
  static const constexpr int layoutSpacing {14};
  const QFont titleFont {"Adwaita sans", 14, QFont::DemiBold};
  
  QFont title;
  QMenuBar* m_menu;
  QToolBar* m_toolBar;
  QMenu* m_fileMenu;
  QSplitter *m_splitter;
  WorkoutModel *m_workoutTreeModel;
  QTreeView *m_treeView;
  QGraphicsScene *m_scene;
  Workout m_workout;
};

#include "mainwindow.moc"