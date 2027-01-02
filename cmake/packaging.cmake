# Packaging and distribution configuration for WorkoutEditor.
#
# Included at the end of the root CMakeLists.txt. Everything in here is
# packaging infrastructure; the plain developer build is unaffected unless
# BUNDLE_RUNTIME_DEPENDENCIES is turned on.
#
# BUNDLE_RUNTIME_DEPENDENCIES (default OFF)
#   Adds the runtime pieces that are missing from a bare install tree so the
#   result is distributable:
#     - the GarminFit runtime library is installed into the tree when it is a
#       shared library: lib/ on Linux (found via the install RPATHs set
#       below). On Windows the CI build is static and no artifact is bundled.
#     - on Windows, windeployqt is run over the staged executable during
#       install, pulling the Qt runtime DLLs and plugins into the tree.
#     - on Windows with the clang/MinGW toolchain, the MinGW runtime DLLs
#       (libstdc++, libgcc, winpthread) are installed next to the executable;
#       windeployqt ships only Qt.
#   CPack discovers package contents by diffing the staging tree before and
#   after the install, so files created during install (windeployqt output)
#   end up in the generated packages as well.
#
# CPack
#   Windows: WIX (MSI, built with the WiX Toolset v3 tools candle/light that
#            CI provides on PATH; CPack locates them via find_program, which
#            falls back to the system PATH) plus ZIP (portable application
#            tree).
#   Linux:   TGZ (portable tarball; the Qt6 runtime is a system requirement
#            of the target machine and is not bundled).

option(BUNDLE_RUNTIME_DEPENDENCIES
       "Bundle runtime dependencies (GarminFit, Qt via windeployqt) into the install tree"
       OFF)
message("Bundle runtime dependencies: ${BUNDLE_RUNTIME_DEPENDENCIES}")

include(GNUInstallDirs)

# --- Install rules ---------------------------------------------------------

# The application itself. qt_add_executable adds no install rules, so the
# executable needs an explicit one for packaging.
install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUNDLE_RUNTIME_DEPENDENCIES)
  # Bundle the GarminFit runtime library next to the app. On Linux the shared
  # library lands in lib/ and is found through the install RPATHs. On Windows
  # the CI build is static (the SDK headers have no dllexport macros), so its
  # code is already linked into workoutlib.dll and there is no runtime
  # artifact to bundle; the guard below keeps the bundling correct for both.
  #
  # workoutlib's own find_package(GarminFit) ran inside the submodule's
  # directory scope, and imported targets do not propagate upwards, so find
  # the package again here to access the target.
  find_package(GarminFit REQUIRED)

  get_target_property(_garminfit_type Garmin::GarminFit TYPE)
  if(_garminfit_type STREQUAL "SHARED_LIBRARY")
    install(IMPORTED_RUNTIME_ARTIFACTS Garmin::GarminFit
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
  else()
    message("GarminFit is ${_garminfit_type}; no runtime artifact to bundle.")
  endif()

  if(WIN32)
    # Run windeployqt over the staged executable during install so the Qt
    # runtime (DLLs and plugins) lands in the install tree. CPack's file
    # discovery is directory-based, so the deployed files are included in the
    # MSI/ZIP packages.
    #
    # ${WINDEPLOYQT_EXECUTABLE} is baked into cmake_install.cmake at configure
    # time; ${CMAKE_INSTALL_PREFIX} resolves at install time (to the real
    # install prefix, or to CPack's staging directory).
    get_target_property(_qt6_core_location Qt6::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(_qt6_bin_dir "${_qt6_core_location}" DIRECTORY)
    set(WINDEPLOYQT_EXECUTABLE "${_qt6_bin_dir}/windeployqt.exe")
    if(NOT EXISTS "${WINDEPLOYQT_EXECUTABLE}")
      message(WARNING
              "windeployqt not found at ${WINDEPLOYQT_EXECUTABLE}; Qt runtime "
              "bundling will fail during install.")
    endif()

    install(CODE "
      execute_process(
        COMMAND \"${WINDEPLOYQT_EXECUTABLE}\"
                \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/${PROJECT_NAME}.exe\"
                --dir \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\"
                --no-translations
                --no-system-d3d-compiler
                --no-opengl-sw
        RESULT_VARIABLE _windeployqt_result)
      if(NOT _windeployqt_result EQUAL 0)
        message(FATAL_ERROR \"windeployqt failed; see the install output above.\")
      endif()
    ")

    # A clang/MinGW build needs the MinGW runtime DLLs bundled next to the
    # executable (windeployqt ships only Qt). The MSVC build uses the system
    # VC++ runtime, so the DLLs are absent next to cl.exe and no install rule
    # is added there. CMAKE_CXX_COMPILER can be a bare name (toolchain file)
    # or a full path; find_program resolves either to the executable CMake
    # actually uses, so the DLL directory is found reliably.
    find_program(_cxx_compiler_exe "${CMAKE_CXX_COMPILER}")
    if(_cxx_compiler_exe)
      get_filename_component(_mingw_bin "${_cxx_compiler_exe}" DIRECTORY)
      foreach(_runtime_dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if(EXISTS "${_mingw_bin}/${_runtime_dll}")
          install(FILES "${_mingw_bin}/${_runtime_dll}" DESTINATION ${CMAKE_INSTALL_BINDIR})
        endif()
      endforeach()
    endif()
  endif()
endif()

# --- Install RPATHs (Linux only) -------------------------------------------
# workoutlib installs into lib/workoutlib and the bundled GarminFit library
# into lib/, so the app needs to look in both places and workoutlib needs the
# parent directory to find libGarminFit.so. Windows has no RPATH concept; the
# DLLs are bundled next to the executable instead.
if(NOT WIN32)
  set_target_properties(${PROJECT_NAME} PROPERTIES
    INSTALL_RPATH
    "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}/workoutlib;$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
  if(TARGET workoutlib)
    set_target_properties(workoutlib PROPERTIES
      INSTALL_RPATH "$ORIGIN/..")
  endif()
endif()

# --- CPack -----------------------------------------------------------------

set(CPACK_PACKAGE_NAME "WorkoutEditor")

if(NOT DEFINED CPACK_PACKAGE_VENDOR OR CPACK_PACKAGE_VENDOR STREQUAL "")
  set(CPACK_PACKAGE_VENDOR "petrus82")
endif()

# The CI overrides the version with the git tag version on v* releases; the
# project version is the default everywhere else.
if(NOT DEFINED CPACK_PACKAGE_VERSION OR CPACK_PACKAGE_VERSION STREQUAL "")
  set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
endif()

# Predictable package file names based on the executable name (CPack's default
# would use the capitalized CPACK_PACKAGE_NAME):
# workouteditor-<version>-Linux.tar.gz / workouteditor-<version>-Windows.msi.
if(WIN32)
  set(_package_platform "Windows")
else()
  set(_package_platform "Linux")
endif()
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${CPACK_PACKAGE_VERSION}-${_package_platform}")

if(WIN32)
  set(CPACK_GENERATOR "WIX;ZIP")

  # The WiX v3 schema requires a numeric package version (digits and dots
  # only), so a prerelease version like 0.0.1-beta cannot be used verbatim as
  # the MSI product version. The file name (computed above) keeps the full
  # version; the MSI-internal version gets its numeric prefix.
  if(CPACK_PACKAGE_VERSION MATCHES "^([0-9]+(\\.[0-9]+)*)")
    set(CPACK_PACKAGE_VERSION "${CMAKE_MATCH_1}")
  else()
    set(CPACK_PACKAGE_VERSION "0.0.0")
  endif()

  # WiX Toolset v3 (candle/light). CPack locates the tools via find_program:
  # CPACK_WIX_ROOT / $ENV{WIX} are searched with a "bin" suffix appended, but
  # find_program also falls back to the system PATH - which is how CI provides
  # them (the official wix314-binaries.zip is flat: candle.exe, light.exe and
  # WixUIExtension.dll in one directory, added to PATH by the workflow).
  set(CPACK_WIX_VERSION 3)

  # Stable GUIDs so that a new installer upgrades the previous installation
  # (CPack's default WiX template emits MajorUpgrade with
  # AllowSameVersionUpgrades). Changing these would break upgrades.
  set(CPACK_WIX_UPGRADE_GUID "dbce2157-c2d9-4920-886d-f6d6ecbb80a4")
  set(CPACK_WIX_PRODUCT_GUID "0750b112-c721-43c0-a09d-8916cdc1bd16")

  # Installer license text (the GPL-3 LICENSE of this repository). The WIX
  # generator takes it from CPACK_RESOURCE_FILE_LICENSE, but only converts
  # files ending in .txt to RTF (a .rtf is copied verbatim) - anything else
  # is rejected, and when the variable is unset CPack silently falls back to
  # its "no license provided" placeholder. The LICENSE file has no
  # extension, so copy it to LICENSE.txt in the build tree and point CPack
  # at that; CPack's conversion produces the RTF the license dialog renders.
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
                 "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt" COPYONLY)
  set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt")

  # Start menu entry: the WIX generator creates shortcuts only for the
  # executables listed in CPACK_PACKAGE_EXECUTABLES - pairs of an executable
  # file name (without extension; CPack appends ".exe" when matching) and the
  # shortcut label. Without this the installer leaves no Start menu entry,
  # and no uninstall shortcut either (CPack emits that only alongside menu
  # shortcuts). The label matches the application name in settings.cppm; the
  # Start menu folder defaults to CPACK_PACKAGE_NAME.
  set(CPACK_PACKAGE_EXECUTABLES "workouteditor" "WorkoutEditor")
else()
  set(CPACK_GENERATOR "TGZ")
endif()

include(CPack)