set(CMAKE_C_COMPILER "gcc")
set(CMAKE_CXX_COMPILER "g++")
set(CMAKE_CXX_MODULE_MAP_FORMAT "gcc")

# The libstdc++.modules.json file may neet patching to point to the correct location of std.cc and std.compat.cc
#set(CMAKE_CXX_STDLIB_MODULES_JSON "/usr/lib/gcc/x86_64-pc-linux-gnu/16/libstdc++.modules.json")
set(CMAKE_CXX_STDLIB_MODULES_JSON "/usr/lib/libstdc++.modules.json")
