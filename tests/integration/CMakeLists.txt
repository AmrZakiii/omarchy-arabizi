configure_file(testdir.h.in testdir.h @ONLY)
configure_file(../../resources/arabizi-addon.conf.in addon/arabizi.conf @ONLY)
configure_file(../../resources/arabizi-im.conf inputmethod/arabizi.conf COPYONLY)
add_executable(testlaren testlaren.cpp)
target_include_directories(testlaren PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(testlaren Fcitx5::Core Fcitx5::Module::TestFrontend)
add_dependencies(testlaren arabizi)
add_test(NAME integration-arabizi COMMAND testlaren)

# The test frontend intentionally ignores global XDG paths. Stage the same
# package data the real Fcitx instance will see, without using the host profile.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/arabizi")
foreach(name dictionary.tsv dictionary.tsv.idx dictionary.tsv.idx.da emoji.tsv)
    file(CREATE_LINK "${ARABIZI_DATA}/${name}"
         "${CMAKE_CURRENT_BINARY_DIR}/arabizi/${name}" SYMBOLIC)
endforeach()
foreach(name arabizi.tsv egyptian.tsv)
    configure_file("../../data/${name}" "arabizi/${name}" COPYONLY)
endforeach()
