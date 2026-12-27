export module library_tests;

import std;
import testregistry;
import signal;
import workoutview;
import interval;

// Registers the non-UI regression tests: signal wiring and view
// calculations. They run under the same QApplication as the UI suites but
// need no window or display. Defined in the module implementation unit.
export void registerLibraryTests ();