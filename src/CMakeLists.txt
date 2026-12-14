add_library(laren_util STATIC util/unicode.cpp util/mmap_file.cpp)
target_include_directories(laren_util PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_library(laren_dict STATIC dict/dictionary.cpp dict/trie.cpp)
target_link_libraries(laren_dict PUBLIC laren_util)
add_library(laren_core STATIC
    core/transliterator.cpp core/rule_engine.cpp core/search.cpp core/digits.cpp
    core/personal.cpp core/endings.cpp core/spelling.cpp core/ranker.cpp core/emoji_map.cpp)
target_link_libraries(laren_core PUBLIC laren_dict)
add_executable(arabizi-compile dict/compile.cpp)
target_link_libraries(arabizi-compile PRIVATE laren_dict)
add_executable(arabizi-counts ../training/mkrank.cpp)
add_executable(arabizi-training EXCLUDE_FROM_ALL ../training/export.cpp)
target_link_libraries(arabizi-training PRIVATE laren_core)

# Keep the upstream classes recognizable but register an independent input method.
add_library(arabizi MODULE
    engine/laren_engine.cpp engine/laren_state.cpp engine/teaching.cpp engine/predictor.cpp)
target_link_libraries(arabizi PRIVATE laren_core Fcitx5::Core Fcitx5::Module::Clipboard PkgConfig::GLIB)
set_target_properties(arabizi PROPERTIES PREFIX "" NO_SONAME ON INSTALL_RPATH "")
configure_file(../resources/arabizi-addon.conf.in arabizi-addon.conf @ONLY)
configure_file(../resources/arabizi-im.conf arabizi-im.conf COPYONLY)

# Relative paths keep DESTDIR and --prefix usable for packaging and staging.
install(TARGETS arabizi DESTINATION ${CMAKE_INSTALL_LIBDIR}/fcitx5)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/arabizi-addon.conf
        DESTINATION ${CMAKE_INSTALL_DATADIR}/fcitx5/addon RENAME arabizi.conf)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/arabizi-im.conf
        DESTINATION ${CMAKE_INSTALL_DATADIR}/fcitx5/inputmethod RENAME arabizi.conf)
install(FILES ../resources/fcitx-arabizi.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ../data/arabizi.tsv ../data/egyptian.tsv ../ui/editor.py
              "${ARABIZI_DATA}/dictionary.tsv" "${ARABIZI_DATA}/dictionary.tsv.idx"
              "${ARABIZI_DATA}/dictionary.tsv.idx.da" "${ARABIZI_DATA}/emoji.tsv"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/fcitx5/arabizi)
install(FILES ../LICENSE ../NOTICE.md ../licenses/OMARCHY-LICENSE
              ../licenses/DICTIONARY-LICENSE ../licenses/DIALECT-LICENSE
              ../licenses/EGYPTIAN-LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omarchy-arabizi)
