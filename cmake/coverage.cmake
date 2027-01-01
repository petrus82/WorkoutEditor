# Generate coverage data using llvm-cov and llvm-profdata
# Can be used by the "Coverage Gutters" vscode extension to display test coverage data
#
# Production-only artifacts: llvm-cov >= 23 filters them via
# --include-filename-regex; older llvm-cov (e.g. LLVM 21) falls back to
# cmake/lcov-production.awk, which filters the full lcov export.
#
# All artifacts use absolute paths inside the build directory, so profile data
# never lands in the source directory — regardless of the working directory
# the commands are invoked from.
#
# The steps are phony targets (no cached OUTPUT files): every invocation of
# coverage_target re-runs the test binaries, so the profile data always
# matches the current binaries (a stale profraw produces "mismatched data"
# warnings from llvm-cov).

find_program(LLVM_PROFDATA_EXECUTABLE llvm-profdata REQUIRED)
find_program(LLVM_COV_EXECUTABLE llvm-cov REQUIRED)
find_program(AWK_EXECUTABLE awk REQUIRED)

# llvm-cov gained --include-filename-regex in LLVM 23 (PR 175779); older
# llvm-cov (e.g. the LLVM 21 on the CI runners) rejects the option on both
# export and report. Probe the tool once at configure time; without the
# option, the production-only artifacts are derived from the full lcov
# export with cmake/lcov-production.awk instead, so every toolchain
# produces the same artifacts.
execute_process(
  COMMAND "${LLVM_COV_EXECUTABLE}" export --help
  OUTPUT_VARIABLE LLVM_COV_HELP_OUTPUT
  ERROR_VARIABLE LLVM_COV_HELP_OUTPUT
  RESULT_VARIABLE LLVM_COV_HELP_RESULT
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if(LLVM_COV_HELP_RESULT EQUAL 0
   AND LLVM_COV_HELP_OUTPUT MATCHES "include-filename-regex")
  set(LLVM_COV_HAS_INCLUDE_FILENAME_REGEX ON)
else()
  set(LLVM_COV_HAS_INCLUDE_FILENAME_REGEX OFF)
  message(STATUS "llvm-cov lacks --include-filename-regex (LLVM < 23); "
                 "production coverage artifacts fall back to lcov filtering")
endif()

set(COVERAGE_RAW_FILE     "${CMAKE_BINARY_DIR}/tests.profraw")
set(COVERAGE_DATA_FILE    "${CMAKE_BINARY_DIR}/default.profdata")
set(COVERAGE_OUT          "${CMAKE_BINARY_DIR}/lcov.info")
set(PRODUCTION_COVERAGE_OUT "${CMAKE_BINARY_DIR}/production_lcov.info")
set(PRODUCTION_REPORT_OUT   "${CMAKE_BINARY_DIR}/production_coverage.txt")
# Production module code: top-level src interfaces, their implementation
# units, and the app entry point; exclude src/tests and WorkoutLib.
set(PRODUCTION_SOURCE_REGEX "${CMAKE_CURRENT_SOURCE_DIR}/src/[^/]+\\.(cppm|cpp)$")

# Run the test binary with LLVM_PROFILE_FILE set so instrumentation writes
# profraw data into the build directory. It runs offscreen (no display).
add_custom_target(coverage_run_tests
    COMMAND ${CMAKE_COMMAND} -E env LLVM_PROFILE_FILE=${COVERAGE_RAW_FILE} $<TARGET_FILE:Tests> -platform offscreen
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    VERBATIM
)

# Merge the raw profile into profdata.
add_custom_target(coverage_merge
    DEPENDS coverage_run_tests
    COMMAND "${LLVM_PROFDATA_EXECUTABLE}" merge --sparse
            "${COVERAGE_RAW_FILE}"
            -o "${COVERAGE_DATA_FILE}"
    BYPRODUCTS "${COVERAGE_DATA_FILE}"
    VERBATIM
)

# Generate the full lcov data; the production-only artifacts are derived
# separately (see coverage_export_production below).
add_custom_target(coverage_export
    DEPENDS coverage_merge
    COMMAND "${LLVM_COV_EXECUTABLE}" export
        --format=lcov
        --object=$<TARGET_FILE:Tests>
        --instr-profile=${COVERAGE_DATA_FILE}
        > ${COVERAGE_OUT}
    BYPRODUCTS "${COVERAGE_OUT}"
    VERBATIM
)

# Production-only lcov data plus a per-file text report; the production
# regex excludes src/tests and all external WorkoutLib modules. With
# --include-filename-regex (LLVM >= 23) llvm-cov filters and reports
# directly; older llvm-cov uses the awk fallback (same records, same
# artifacts).
if(LLVM_COV_HAS_INCLUDE_FILENAME_REGEX)
  add_custom_target(coverage_export_production
      DEPENDS coverage_export
      COMMAND "${LLVM_COV_EXECUTABLE}" export
          --format=lcov
          --object=$<TARGET_FILE:Tests>
          --instr-profile=${COVERAGE_DATA_FILE}
          --include-filename-regex=${PRODUCTION_SOURCE_REGEX}
          > ${PRODUCTION_COVERAGE_OUT}
      COMMAND "${LLVM_COV_EXECUTABLE}" report
          --object=$<TARGET_FILE:Tests>
          --instr-profile=${COVERAGE_DATA_FILE}
          --show-branch-summary
          --include-filename-regex=${PRODUCTION_SOURCE_REGEX}
          > ${PRODUCTION_REPORT_OUT}
      BYPRODUCTS "${PRODUCTION_COVERAGE_OUT}" "${PRODUCTION_REPORT_OUT}"
      VERBATIM
  )
else()
  add_custom_target(coverage_export_production
      DEPENDS coverage_export
      COMMAND "${AWK_EXECUTABLE}"
          -v "prefix=${CMAKE_CURRENT_SOURCE_DIR}/src/"
          -v "filtered_out=${PRODUCTION_COVERAGE_OUT}"
          -f "${CMAKE_CURRENT_SOURCE_DIR}/cmake/lcov-production.awk"
          "${COVERAGE_OUT}"
          > "${PRODUCTION_REPORT_OUT}"
      BYPRODUCTS "${PRODUCTION_COVERAGE_OUT}" "${PRODUCTION_REPORT_OUT}"
      VERBATIM
  )
endif()

add_custom_target(coverage_target
    DEPENDS coverage_export_production
)