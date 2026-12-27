export module ui_tests;

import std;
import Qt;
import testregistry;
import runner_tests;
import fixture_tests;
import ui_test_fixtures;
import workout_type_tests;
import file_workflow_tests;
import repeat_tests;
import axis_tests;
import settings_tests;
import mainwindow;
import workoutmodel;
import workoutview;
import workoutcommon;
import workoutlib;
import color;
import interval;
import signal;
import qobjectptr;

// Registers all UI test suites. Defined in the module implementation unit.
export void registerUiTests ();
