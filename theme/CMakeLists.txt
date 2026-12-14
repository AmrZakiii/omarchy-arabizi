# These are optional Classic UI themes. Installation never selects one.
function(arabizi_theme name background foreground accent selection)
    string(TOLOWER "${name}" mode)
    set(target "arabizi-${mode}")
    set(destination "${CMAKE_INSTALL_DATADIR}/fcitx5/themes/${target}")
    foreach(file theme.conf arabizi-panel.svg arabizi-choice.svg)
        configure_file("${file}.in" "${target}/${file}" @ONLY)
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${target}/${file}" DESTINATION "${destination}")
    endforeach()
endfunction()

arabizi_theme(Light "#fffaf0" "#102655" "#1555da" "#c8d4e9")
arabizi_theme(Dark "#101c35" "#f5f7ff" "#97bdff" "#3a4b6a")
