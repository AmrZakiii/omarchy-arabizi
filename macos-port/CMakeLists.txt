cmake_minimum_required(VERSION 3.21)

# On macOS CLT setups where xcrun resolves a newer SDK than the CLT linker
# supports, prefer the CLT's default MacOSX.sdk symlink unless overridden.
if(APPLE AND NOT DEFINED CMAKE_OSX_SYSROOT AND EXISTS "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk")
    set(CMAKE_OSX_SYSROOT "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk" CACHE PATH "macOS SDK")
endif()

project(arabizi-mac VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(laren_util STATIC
    src/util/unicode.cpp
    src/util/mmap_file.cpp
)
target_include_directories(laren_util PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(laren_dict STATIC
    src/dict/dictionary.cpp
    src/dict/trie.cpp
)
target_link_libraries(laren_dict PUBLIC laren_util)

add_library(laren_core STATIC
    src/core/transliterator.cpp
    src/core/rule_engine.cpp
    src/core/search.cpp
    src/core/digits.cpp
    src/core/personal.cpp
    src/core/endings.cpp
    src/core/ranker.cpp
)
target_link_libraries(laren_core PUBLIC laren_dict)

add_executable(arabizi
    src/cli_engine.cpp
    src/main.cpp
)
target_link_libraries(arabizi PRIVATE laren_core)
set_target_properties(arabizi PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

add_executable(arabizi-compile src/dict/compile.cpp)
target_link_libraries(arabizi-compile PRIVATE laren_dict)

add_executable(arabizi-counts tools/mkrank.cpp)
