import std;
import Qt;
import testregistry;
import ui_tests;

int main (int argc, char **argv)
{
  QLoggingCategory::setFilterRules (
      QStringLiteral ("qt.gui.icc.warning=false"));
  // On the runner's stack: destroyed at exit, so LSan sees a clean state.
  QApplication appInstance (argc, argv);
  registerUiTests ();
  return testing::Registry::instance ().run (argc, argv);
}