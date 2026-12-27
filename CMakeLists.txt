cmake_minimum_required(VERSION 4.0.0)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

include (stdlib-modules)

# Set Project name and version here
project(workouteditor
  VERSION 0.0.1
  DESCRIPTION "Qt6 workout editor with power-zone training visualization."
  LANGUAGES CXX
)

# Add required libraries
## find_package(GarminFit REQUIRED)

# Configuration switches
## Build tests
set(TESTING ON)
message("Testing: ${TESTING}")

## Sanitizers (ASan/UBSan/LSan) for test binaries only, never the app
option(ENABLE_SANITIZERS
       "Build test binaries with ASan/UBSan/LSan (coverage is disabled)" OFF)
message("Sanitizers: ${ENABLE_SANITIZERS}")

# Qt stuff
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Export the compilation database (build/compile_commands.json) so clangd
# and the clang-tidy CLI find the build.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/WorkoutLib/CMakeLists.txt")
  add_subdirectory(external/WorkoutLib)
else()
  # Fallback for checkouts without the submodule (fresh clone without
  # submodule init): use the system-installed package instead.
  find_package(workoutlib CONFIG REQUIRED)
endif()

qt_standard_project_setup()

# Set source files
## module files (listed explicitly; add ${CMAKE_CURRENT_BINARY_DIR}/config.cppm
## here if the commented-out file(GENERATE) block below is re-enabled)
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

file (GLOB SOURCE_FILES
  src/main.cpp
)

set(BASE_DIRS
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_BINARY_DIR}
)

message("Base dirs: ${BASE_DIRS}")

# LTO
include(CheckIPOSupported)
check_ipo_supported(RESULT LTO_SUPPORTED OUTPUT error)
if (LTO_SUPPORTED AND CMAKE_BUILD_TYPE MATCHES Release)
    message(STATUS "LTO enabled")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

qt_add_executable(${PROJECT_NAME}
    ${SOURCE_FILES}
)

target_sources(${PROJECT_NAME}
PUBLIC
  ${SOURCE_FILES}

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

# Generate config.cppm
# file(GENERATE
#     OUTPUT "editorconfig.cppm"
#     CONTENT 
#         "
#         export module config;
#         import std;
#         export constexpr const bool TESTING = $<IF:$<STREQUAL:${TESTING},ON>,true,false>;
#         "
# )

# Testing
if(TESTING)

file (GLOB TEST_FILES
  src/tests/main_tests.cpp      
)

## test module files (UiTests only; the app and Tests targets don't need them)
set(TEST_MODULE_FILES
  src/tests/axis_tests.cppm
  src/tests/file_workflow_tests.cppm
  src/tests/fixture_tests.cppm
  src/tests/repeat_tests.cppm
  src/tests/runner_tests.cppm
  src/tests/settings_tests.cppm
  src/tests/testregistry.cppm
  src/tests/ui_test_fixtures.cppm
  src/tests/ui_tests.cppm
  src/tests/workout_type_tests.cppm
)

add_executable(Tests
  ${TEST_FILES}
)
target_sources(Tests
  PUBLIC
    ${TEST_FILES}
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS ${BASE_DIRS}
    FILES ${MODULE_FILES}
)

target_link_libraries(Tests PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  workoutlib::workoutlib
  gtest
)

# UI test binary: custom macro-free test registry (testregistry + ui_tests
# modules), no gtest, no moc. Uses MODULE_FILES (the app modules) plus the
# test modules from TEST_MODULE_FILES.
add_executable(UiTests
  src/tests/ui_tests_main.cpp
)
target_sources(UiTests
  PUBLIC
    src/tests/ui_tests_main.cpp
  PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS ${BASE_DIRS}
    FILES
      ${MODULE_FILES}
      ${TEST_MODULE_FILES}
)
target_link_libraries(UiTests PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Test
  workoutlib::workoutlib
)

include(CTest)
enable_testing()

# Add test coverage flags for Clang (coverage is incompatible with sanitizers,
# so it is disabled in sanitizer builds)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT ENABLE_SANITIZERS)
  message("Enabling test coverage flags for Clang")
  target_compile_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
  target_compile_options(UiTests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(UiTests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
endif()

# Sanitizer flags for test binaries (Clang only)
if(ENABLE_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(WARNING "ENABLE_SANITIZERS is only supported with Clang; ignoring.")
  else()
    message("Enabling ASan/UBSan/LSan for test binaries")
    target_compile_options(Tests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer
      -fno-sanitize-recover=address)
    target_link_options(Tests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer)
    target_compile_options(UiTests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer
      -fno-sanitize-recover=address)
    target_link_options(UiTests PRIVATE
      -fsanitize=address,undefined
      -fno-omit-frame-pointer)
  endif()
endif()

# Copy additional files into build tree
# file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/testfiles/" DESTINATION ${CMAKE_BINARY_DIR})

# Sanitizer runtime settings shared by both test binaries. Note: manual runs
# without these env vars get UBSan's recover mode (report + continue); ASan
# still aborts regardless.
set(SANITIZER_ENVIRONMENT
  "ASAN_OPTIONS=detect_leaks=1:halt_on_error=1:abort_on_error=0;UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1")

if(ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # Sanitizer builds: fail fast on any UB detection; no coverage dependency.
  add_test(NAME LibraryTests COMMAND Tests)
  set_tests_properties(LibraryTests PROPERTIES
    ENVIRONMENT "${SANITIZER_ENVIRONMENT}")
  add_test(NAME UiTests COMMAND UiTests -platform offscreen)
  set_tests_properties(UiTests PROPERTIES
    ENVIRONMENT "${SANITIZER_ENVIRONMENT}")
else()
  # Coverage is produced by the separate `coverage_target` ninja target (see
  # cmake/coverage.cmake). ctest's DEPENDS property only links tests, not
  # build targets, and add_test has no DEPENDS keyword, so no linkage is set
  # here; run `ninja coverage_target` for lcov data.
  #
  # Both test binaries are coverage-instrumented in this configuration.
  # Point every run's profile file into the build directory with a distinct
  # name per binary: ctest runs (from any working directory) never drop
  # profraw files into the source tree, and the two binaries cannot
  # overwrite each other's profile data.
  add_test(NAME LibraryTests COMMAND Tests)
  set_tests_properties(LibraryTests PROPERTIES
    ENVIRONMENT "LLVM_PROFILE_FILE=${CMAKE_BINARY_DIR}/default.profraw")
  add_test(NAME UiTests COMMAND UiTests -platform offscreen)
  set_tests_properties(UiTests PROPERTIES
    ENVIRONMENT "LLVM_PROFILE_FILE=${CMAKE_BINARY_DIR}/ui_tests.profraw")
endif()

# Get test coverage data (disabled in sanitizer builds)
if(NOT ENABLE_SANITIZERS)
  include(coverage)
endif()

endif()