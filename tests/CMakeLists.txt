find_package(GTest CONFIG REQUIRED)
file(COPY test_data DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
add_executable(laren_tests
    unit/test_unicode.cpp unit/test_local.cpp unit/test_teaching.cpp unit/test_rule_engine.cpp
    unit/test_trie.cpp unit/test_dictionary.cpp unit/test_transliterator.cpp unit/test_ranker.cpp)
target_link_libraries(laren_tests PRIVATE laren_core GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(laren_tests NO_PRETTY_VALUES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

pkg_check_modules(GCLIENT REQUIRED IMPORTED_TARGET Fcitx5GClient)
add_executable(verify-client verify-client.c)
add_executable(probe probe.c)
target_link_libraries(verify-client PRIVATE PkgConfig::GCLIENT)
target_link_libraries(probe PRIVATE PkgConfig::GCLIENT)

find_package(Fcitx5ModuleTestFrontend QUIET)
find_package(Fcitx5ModuleTestIM QUIET)
if(Fcitx5ModuleTestFrontend_FOUND AND Fcitx5ModuleTestIM_FOUND)
    add_subdirectory(integration)
else()
    message(STATUS "Fcitx test modules absent, skipping frontend integration")
endif()
