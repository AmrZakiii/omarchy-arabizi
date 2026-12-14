cmake_minimum_required(VERSION 3.21)
project(omarchy-arabizi VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Avoid exporting Laren's C++ symbols into a process that may also load Laren.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
include(GNUInstallDirs)
include(CTest)
find_package(Fcitx5Core 5.1.13 REQUIRED)
find_package(Fcitx5ModuleClipboard REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)

# Source builds never fetch data or dependencies. tools/data.py verifies the input.
set(ARABIZI_DATA "${CMAKE_SOURCE_DIR}/build/data" CACHE PATH "Verified dictionary directory")
add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
add_subdirectory(theme)
