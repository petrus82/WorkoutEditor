# Generate coverage data using llvm-cov and llvm-profdata
# Can be used by the "Coverage Gutters" vscode extension to display test coverage data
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

set(COVERAGE_RAW_FILE     "${CMAKE_BINARY_DIR}/default.profraw")
set(UI_TESTS_RAW_FILE     "${CMAKE_BINARY_DIR}/ui_tests.profraw")
set(COVERAGE_DATA_FILE    "${CMAKE_BINARY_DIR}/default.profdata")
set(COVERAGE_OUT          "${CMAKE_BINARY_DIR}/lcov.info")
set(PRODUCTION_COVERAGE_OUT "${CMAKE_BINARY_DIR}/production_lcov.info")
set(PRODUCTION_REPORT_OUT   "${CMAKE_BINARY_DIR}/production_coverage.txt")
# Only direct production module units: exclude src/tests and WorkoutLib.
set(PRODUCTION_SOURCE_REGEX "${CMAKE_CURRENT_SOURCE_DIR}/src/[^/]+\\.cppm$")

# Run both test binaries with LLVM_PROFILE_FILE set so instrumentation writes
# profraw data into the build directory. UiTests runs offscreen (no display).
add_custom_target(coverage_run_tests
    COMMAND ${CMAKE_COMMAND} -E env LLVM_PROFILE_FILE=${COVERAGE_RAW_FILE} $<TARGET_FILE:Tests>
    COMMAND ${CMAKE_COMMAND} -E env LLVM_PROFILE_FILE=${UI_TESTS_RAW_FILE} $<TARGET_FILE:UiTests> -platform offscreen
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    VERBATIM
)

# Merge the raw profiles into profdata.
add_custom_target(coverage_merge
    DEPENDS coverage_run_tests
    COMMAND "${LLVM_PROFDATA_EXECUTABLE}" merge --sparse
            "${COVERAGE_RAW_FILE}"
            "${UI_TESTS_RAW_FILE}"
            -o "${COVERAGE_DATA_FILE}"
    BYPRODUCTS "${COVERAGE_DATA_FILE}"
    VERBATIM
)

# Generate full and production-only lcov data plus a per-file text report.
# The production regex excludes src/tests and all external WorkoutLib modules.
add_custom_target(coverage_export
    DEPENDS coverage_merge
    COMMAND "${LLVM_COV_EXECUTABLE}" export
        --format=lcov
        --object=$<TARGET_FILE:Tests>
        --object=$<TARGET_FILE:UiTests>
        --instr-profile=${COVERAGE_DATA_FILE}
        > ${COVERAGE_OUT}
    COMMAND "${LLVM_COV_EXECUTABLE}" export
        --format=lcov
        --object=$<TARGET_FILE:Tests>
        --object=$<TARGET_FILE:UiTests>
        --instr-profile=${COVERAGE_DATA_FILE}
        --include-filename-regex=${PRODUCTION_SOURCE_REGEX}
        > ${PRODUCTION_COVERAGE_OUT}
    COMMAND "${LLVM_COV_EXECUTABLE}" report
        --object=$<TARGET_FILE:Tests>
        --object=$<TARGET_FILE:UiTests>
        --instr-profile=${COVERAGE_DATA_FILE}
        --show-branch-summary
        --include-filename-regex=${PRODUCTION_SOURCE_REGEX}
        > ${PRODUCTION_REPORT_OUT}
    BYPRODUCTS "${COVERAGE_OUT}" "${PRODUCTION_COVERAGE_OUT}"
               "${PRODUCTION_REPORT_OUT}"
    VERBATIM
)

add_custom_target(coverage_target
    DEPENDS coverage_export
)