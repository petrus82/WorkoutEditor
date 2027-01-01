cmake_minimum_required(VERSION 4.0.0)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

include (stdlib-modules)

# Set Project name and version here
project(workouteditor
  VERSION 0.0.1
  DESCRIPTION "Qt6 workout editor with power-zone training visualization."
  LANGUAGES CXX
)

# Configuration switches
## Build tests
set(TESTING ON)
message("Testing: ${TESTING}")

## Sanitizers (ASan/UBSan/LSan) for test binaries only, never the app
option(ENABLE_SANITIZERS
       "Build test binaries with ASan/UBSan/LSan (coverage is disabled)" OFF)
message("Sanitizers: ${ENABLE_SANITIZERS}")

## Test coverage: instruments the test binary with Clang's profiling flags and
## adds the `coverage_target` ninja target (see cmake/coverage.cmake). It is a
## local development aid; CI disables it (the runners lack llvm-profdata/llvm-cov).
option(ENABLE_TEST_COVERAGE
       "Instrument the test binary with coverage (requires llvm-profdata/llvm-cov)" ON)
message("Test coverage: ${ENABLE_TEST_COVERAGE}")

## Link-time optimization (LTO/IPO) for Release builds; applied only when the
## compiler reports IPO support (check_ipo_supported below).
option(ENABLE_LTO "Enable link-time optimization for Release builds" ON)
message("LTO: ${ENABLE_LTO}")

# Strict warnings for our own Clang builds — a code-quality gate so latent
# issues fail the build instead of slipping downstream. Clang only: MSVC
# release builds deliberately stay warning-quiet, and third-party code
# (GarminFit, Qt) is compiled without these flags.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  add_compile_options(-Wall -Wextra -Werror)
endif()

# MinGW keeps libstdc++'s "unstable" library features - std::print/println and
# the terminal I/O internals they need - in a separate libstdc++exp archive
# that no compiler links by default; without it those symbols stay unresolved
# at link time (workoutlib's interval module uses std::println; the Windows CI
# runner failed with undefined reference to std::__open_terminal). Verified:
# link_libraries applies only to targets defined after it and places the
# library after the objects, so this must precede the workoutlib subdirectory
# and the app/test targets.
if(MINGW)
  link_libraries(stdc++exp)
endif()

# Qt stuff
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Export the compilation database (build/compile_commands.json) so clangd
# and the clang-tidy CLI find the build.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/WorkoutLib/CMakeLists.txt")
  add_subdirectory(external/WorkoutLib)
else()
  # Fallback for checkouts without the submodule (fresh clone without
  # submodule init): use the system-installed package instead.
  find_package(workoutlib CONFIG REQUIRED)
endif()

qt_standard_project_setup()

# Set source files
## module files
set(MODULE_FILES
  src/color.cppm
  src/mainwindow.cppm
  src/qobjectptr.cppm
  src/qtadapter.cppm
  src/settings.cppm
  src/signal.cppm
  src/workoutcommon.cppm
  src/workoutmodel.cppm
  src/workoutview.cppm
)
message("Module files: ${MODULE_FILES}")

## Module implementation units for the app modules: definitions of the
## functions declared in MODULE_FILES. The test binary compiles the app module
## interfaces too, so TEST_SOURCE_FILES pulls in SOURCE_FILES as well.
set(SOURCE_FILES
  src/color.cpp
  src/mainwindow.cpp
  src/mainwindow_editing.cpp
  src/mainwindow_file.cpp
  src/mainwindow_repeat.cpp
  src/mainwindow_selection.cpp
  src/mainwindow_units.cpp
  src/mainwindow_zone_colors.cpp
  src/mainwindowuitests.cpp
  src/settings.cpp
  src/workoutmodel.cpp
  src/workoutview.cpp
)

## Test sources: entry point + app module implementations (SOURCE_FILES) +
## test module implementations (added as the test modules are split).
set(TEST_SOURCE_FILES
  src/tests/tests_main.cpp
  src/tests/axis_tests.cpp
  src/tests/file_workflow_tests.cpp
  src/tests/fixture_tests.cpp
  src/tests/library_tests.cpp
  src/tests/low_high_tests.cpp
  src/tests/repeat_tests.cpp
  src/tests/runner_tests.cpp
  src/tests/settings_tests.cpp
  src/tests/testregistry.cpp
  src/tests/ui_test_fixtures.cpp
  src/tests/ui_tests.cpp
  src/tests/workout_type_tests.cpp
  ${SOURCE_FILES}
)

set(BASE_DIRS
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_BINARY_DIR}
)

message("Base dirs: ${BASE_DIRS}")

# LTO
include(CheckIPOSupported)
check_ipo_supported(RESULT LTO_SUPPORTED OUTPUT error)
if (LTO_SUPPORTED AND ENABLE_LTO AND CMAKE_BUILD_TYPE MATCHES Release)
    message(STATUS "LTO enabled")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

qt_add_executable(${PROJECT_NAME}
  src/main.cpp
  ${SOURCE_FILES}
)

target_sources(${PROJECT_NAME}
PUBLIC
  FILE_SET CXX_MODULES
  BASE_DIRS ${BASE_DIRS}
  FILES ${MODULE_FILES}
)

message("Include dirs: ${CMAKE_CURRENT_SOURCE_DIR}, ${CMAKE_CURRENT_BINARY_DIR}")

target_include_directories(${PROJECT_NAME} PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_BINARY_DIR}
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  workoutlib::workoutlib
)

# link libraries
# Don't forget to do this for tests as well below
target_link_libraries(${PROJECT_NAME} PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  workoutlib::workoutlib
)

# Testing
if(TESTING)

## test module files (registered suites; the app target doesn't need them)
set(TEST_MODULE_FILES
  src/tests/axis_tests.cppm
  src/tests/file_workflow_tests.cppm
  src/tests/fixture_tests.cppm
  src/tests/library_tests.cppm
  src/tests/low_high_tests.cppm
  src/tests/repeat_tests.cppm
  src/tests/runner_tests.cppm
  src/tests/settings_tests.cppm
  src/tests/testregistry.cppm
  src/tests/ui_test_fixtures.cppm
  src/tests/ui_tests.cppm
  src/tests/workout_type_tests.cppm
)

# Single test binary: custom macro-free test registry (testregistry + suite
# modules), no gtest, no moc. Runs offscreen for headless UI tests; the
# library tests run under the same QApplication but need no display.
add_executable(Tests
  ${TEST_SOURCE_FILES}
)
target_sources(Tests
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS ${BASE_DIRS}
    FILES
      ${MODULE_FILES}
      ${TEST_MODULE_FILES}
)
target_link_libraries(Tests PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  workoutlib::workoutlib
)

# Optional diagnostic in the test registry: std::stacktrace frames appended
# to exception messages. Some libstdc++ builds ship the <stacktrace> header
# without the library's stacktrace symbols (the link fails), so the
# diagnostic is enabled only where the toolchain actually links it; the
# registry then reports plain exception messages instead.
include(CheckCXXSourceCompiles)
set(SAVED_CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS}")
set(CMAKE_REQUIRED_FLAGS "-std=c++23")
check_cxx_source_compiles("
#include <stacktrace>
int main ()
{
  const std::stacktrace trace{ std::stacktrace::current () };
  return static_cast<int> (trace.size ());
}
" WORKOUTEDITOR_STACKTRACE_LINKS)
set(CMAKE_REQUIRED_FLAGS "${SAVED_CMAKE_REQUIRED_FLAGS}")

if(WORKOUTEDITOR_STACKTRACE_LINKS)
  message("Enabling std::stacktrace diagnostics in the test registry")
  target_compile_definitions(Tests PRIVATE WORKOUTEDITOR_HAS_STACKTRACE=1)
else()
  message("std::stacktrace diagnostics disabled: toolchain cannot link them")
endif()

include(CTest)
enable_testing()

# Add test coverage flags for Clang (coverage is incompatible with sanitizers,
# so it is disabled in sanitizer builds; CI disables it entirely)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT ENABLE_SANITIZERS
   AND ENABLE_TEST_COVERAGE)
  message("Enabling test coverage flags for Clang")
  target_compile_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
endif()

# Sanitizer flags for the test binary (Clang only)
if(ENABLE_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(WARNING "ENABLE_SANITIZERS is only supported with Clang; ignoring.")
  else()
    message("Enabling ASan/UBSan/LSan for the test binary")
    target_compile_options(Tests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer
      -fno-sanitize-recover=address)
    target_link_options(Tests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer)
  endif()
endif()

# Copy additional files into build tree
# file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/testfiles/" DESTINATION ${CMAKE_BINARY_DIR})

# Sanitizer runtime settings for the test binary. Note: manual runs without
# these env vars get UBSan's recover mode (report + continue); ASan still
# aborts regardless.
set(SANITIZER_ENVIRONMENT
  "ASAN_OPTIONS=detect_leaks=1:halt_on_error=1:abort_on_error=0;UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1")

if(ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # Sanitizer builds: fail fast on any UB detection; no coverage dependency.
  add_test(NAME Tests COMMAND Tests -platform offscreen)
  set_tests_properties(Tests PROPERTIES
    ENVIRONMENT "${SANITIZER_ENVIRONMENT}")
else()
  # Coverage is produced by the separate `coverage_target` ninja target (see
  # cmake/coverage.cmake). ctest's DEPENDS property only links tests, not
  # build targets, and add_test has no DEPENDS keyword, so no linkage is set
  # here; run `ninja coverage_target` for lcov data.
  #
  # The test binary is coverage-instrumented in this configuration. Point its
  # profile file into the build directory: ctest runs (from any working
  # directory) never drop profraw files into the source tree.
  add_test(NAME Tests COMMAND Tests -platform offscreen)
  set_tests_properties(Tests PROPERTIES
    ENVIRONMENT "LLVM_PROFILE_FILE=${CMAKE_BINARY_DIR}/tests.profraw")
endif()

# Get test coverage data (disabled in sanitizer builds and when CI turns off
# ENABLE_TEST_COVERAGE; the option is declared with the other configuration
# switches above)
if(NOT ENABLE_SANITIZERS AND ENABLE_TEST_COVERAGE)
  include(coverage)
endif()

endif()

# Packaging and distribution (CPack, runtime bundling, install RPATHs).
# See cmake/packaging.cmake; the plain developer build is unaffected unless
# BUNDLE_RUNTIME_DEPENDENCIES is enabled.
include(packaging)