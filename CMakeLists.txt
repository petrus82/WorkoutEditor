cmake_minimum_required(VERSION 4.0.0)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

include (stdlib-modules)

# Set Project name and version here
project(workouteditor 
  VERSION 0.0.1
  DESCRIPTION "Template for a C++ library project using cmake and C++-20 modules."
  LANGUAGES CXX
  HOMEPAGE_URL https://github.com/petrus82/ccct
)

# Add required libraries
## find_package(GarminFit REQUIRED)

# Configuration switches
## Build tests
set(TESTING ON)
message("Testing: ${TESTING}")

# Qt stuff
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)
find_package(workoutlib CONFIG REQUIRED)

qt_standard_project_setup()

# Set source files
## module files
file (GLOB MODULE_FILES
  src/*.cppm
  ${CMAKE_CURRENT_BINARY_DIR}/config.cppm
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

install(TARGETS ${LIBRARY_NAME} 
  DESTINATION ${CMAKE_BINARY_DIR}/build
  COMPONENT lib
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
include(CTest)
enable_testing()

# Add test coverage flags for Clang
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message("Enabling test coverage flags for Clang")
  target_compile_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(Tests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
endif()

# Copy additional files into build tree
# file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/testfiles/" DESTINATION ${CMAKE_BINARY_DIR})

add_test(
  NAME LibraryTests
  COMMAND Tests
  DEPENDS coverage_target
)

# Get test coverage data
include(coverage)

endif()