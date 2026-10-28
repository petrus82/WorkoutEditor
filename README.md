# CMake C++ Clang Template

Template for C++ project for use with Visual Studio Code, clang, CMake with lldb debugger and code coverage analysis. This was created for linux.

Hopefully this will get you around all the fighting with cmake to support `import std` and C++20-modules.

This sets up a starting point to have a C++ project ready in VSCode to debug and compile.

Recommended packages:
- [ ] clang or gcc
- [ ] vscode
- [ ] cmake
- [ ] [CMake Tools extension](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools)
- [ ] [clangd extension](https://marketplace.visualstudio.com/items?itemName=llvm-vs-code-extensions.vscode-clangd) for clang-format and clangd
- [ ] [LLDB DAP extension](https://marketplace.visualstudio.com/items?itemName=llvm-vs-code-extensions.lldb-dap) for debugging
- [ ] [Coverage Gutters extension](https://marketplace.visualstudio.com/items?itemName=ryanluker.vscode-coverage-gutters) for test coverage analysis

## HowTo
- [ ] Clone Repo
- [ ] Add source files to the [/src](src/) directory
- [ ] Add test files into [src/tests](src/tests/)

### Modify [CMakeLists.txt](/CMakeLists.txt)
- [ ] Change project name
- [ ] Choose your cmake_minimum_required. You will have more modern features if you choose a more modern version, but you will loose compatibility with older versions.
- [ ] Add the source files to `MODULE_FILES` section
- [ ] Add required libraries using `find_package(my_library)` 
- [ ] Add `my_library` to 
    ```
    target_link_libraries(${PROJECT_NAME} PUBLIC
        ...
        my_library
    )
    ```
- [ ] Add `my_library` to 
    ```
    target_link_libraries(Testing PUBLIC
        ...
        my_library
    )
    ```

- [ ] Change `TEST_FILES` variable to include all your test files
- [ ] If required, modify config.cppm section:
    ```
        // use result of CMake variable:
        export constexpr const bool TESTING = $<IF:$<STREQUAL:${TESTING},ON>,true,false>;

        // define a setting
        export constexpr std::string_view SETTING {"My Setting"};
    ```

    Config settings can be used like this: 
    ```
    import config;
    ...
    if constexpr(TESTING == true)
    {
        do_stuff();
    }

    ```

## CMakePresets

Add new build options like a Release build in the [CMakePresets.json](CMakePresets.json). If you need another compiler, create a new toolchain file like in [cmake/clang-toolchain.cmake](cmake/clang-toolchain.cmake) and add a new section in [CMakePresets.json](CMakePresets.json).

## Debugging

This templates defaults to the ldap debugger. To use it, you need the [LLDB CAP Extension](https://marketplace.visualstudio.com/items?itemName=llvm-vs-code-extensions.lldb-dap). Modify [launch.json](.vscode/launch.json) if you want to use another debugger.

## Troubleshooting

### No config.cppm

Execute `touch CMakeLists.txt`in the projects main directory and run cmake build process again.

### Where is the code coverage data?

- [ ] Make sure the coverage_target has been run by setting the Build Target to `all` and hit the `coverage_target` Build symbol in the CMake Tool Extension panel in the `Project Outline` Section.
- [ ] The coverage data is only generated if you have actually run the tests after the coverage_target has been build. Make sure this has been done.
- [ ] Right click on the vscode status bar and check if the Coverage Gutters Extension is visible. Click on `Watch` on the status bar and open a source file in the editor. That should display the coverage in the status bar together with colored borders in the editor to indicate the covered code lines.

### Error: Experimental \`import std\` support not enabled

If you run into this error, your CMake version likely has changed. CMake hides the ability to use `import std;` behind an experimental gate. Every couple of versions the uuid of the `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` variable has to be changed to the currently required value. 

To get a list of uuid's for the current CMake versions, run `python extract_uuid.py`and change [cmake/stdlib-modules.cmake](cmake/stdlib-modules.cmake) for your current cmake version.