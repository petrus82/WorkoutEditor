import std;
import Qt;
import testregistry;
import library_tests;
import ui_tests;

int main (int argc, char **argv)
{
  QLoggingCategory::setFilterRules (
      QStringLiteral ("qt.gui.icc.warning=false"));
  // On the runner's stack: destroyed at exit, so LSan sees a clean state.
  QApplication appInstance (argc, argv);
  // Sandbox persistent settings: redirect the user-scope INI location to a
  // temporary directory so windows built outside a fixture never touch the
  // real user configuration. Fixtures add their own per-test sandbox on top.
  QTemporaryDir settingsSandbox;
  QSettings::setPath (QSettings::IniFormat, QSettings::UserScope,
                      settingsSandbox.path ());
  registerLibraryTests ();
  registerUiTests ();
  return testing::Registry::instance ().run (argc, argv);
}