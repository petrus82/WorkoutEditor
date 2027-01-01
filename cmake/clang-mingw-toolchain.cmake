# CMake toolchain: build WorkoutEditor on Windows with LLVM-MinGW.
#
# clang targeting MinGW-w64/UCRT with GCC's libstdc++ - the ABI Qt's
# win64_mingw binaries use (that package is GCC-built). This sidesteps the
# MSVC modules internal compiler error (C1001) the v143 toolset hits when a
# translation unit imports the Qt module interface and instantiates QFlags
# templates. Mirrors cmake/clang-toolchain.cmake (Linux): clang + libstdc++
# + C++20 modules + import std.
#
# Prerequisites (the CI windows job and docs/CI-CD.md provide these):
#   - MSYS2 UCRT64 toolchain first on PATH: clang, clang++, linker, ninja.
#   - GCC's libstdc++ (>= 15) installed; it ships the import-std module
#     manifest (libstdc++.modules.json) and bits/std.cc. Verified with
#     libstdc++ 16.2 + clang 23 on the windows-2025 runner.
#   - Qt 6.12's win64_mingw package (aqt arch win64_mingw): GCC-built, so
#     its libstdc++ ABI matches this toolchain. win64_llvm_mingw is
#     libc++-built - its std-crossing exports do not link against a
#     libstdc++ build.

set(CMAKE_C_COMPILER "clang")
set(CMAKE_CXX_COMPILER "clang++")
set(CMAKE_CXX_MODULE_MAP_FORMAT "clang")

# libstdc++, not libc++: the MinGW libstdc++ ships the import-std manifest.
set(CMAKE_CXX_FLAGS_INIT "-stdlib=libstdc++")

# import std module manifest shipped by GCC's libstdc++. MSYS2's UCRT64
# libstdc++ places it under <msys2-root>/ucrt64/lib. Pinned to the default
# MSYS2 root; override with -DCMAKE_CXX_STDLIB_MODULES_JSON if MSYS2 lives
# elsewhere.
if(NOT DEFINED CMAKE_CXX_STDLIB_MODULES_JSON)
    set(CMAKE_CXX_STDLIB_MODULES_JSON "C:/msys64/ucrt64/lib/libstdc++.modules.json")
endif()