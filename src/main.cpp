#include <QApplication>
#include <QLoggingCategory>
#include <QStringLiteral>

import std;
import mainwindow;

int
main (int argc, char **argv)
{
  QLoggingCategory::setFilterRules (
      QStringLiteral ("qt.gui.icc.warning=false"));
  QApplication appInstance (argc, argv);

  MainWindowUI mainWindow;
  mainWindow.show();
  return QApplication::exec ();
}
