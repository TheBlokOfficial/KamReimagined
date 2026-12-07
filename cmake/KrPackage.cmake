# kr_install_game(<target>)
#
# Install rules of the portable package (tools/package.ps1 builds Release and runs cpack): the executable, its own
# data/, Maps/ and Campaigns/ from the build directory, the MinGW thread runtime, and the files the game reads from
# the frozen KaM Remake installation, into a kam/ subtree that resolveKamDir() finds next to data/. The package is for
# private use only (ADR-0033), so the Remake files are shipped as they are.
#
# The kam/ list is exactly what the runtime reads (startup_assets, game_ui, shell, application); keep it in step
# when a loader gains a file. A missing file fails `cmake --install`, not the game's start.

function(kr_install_game target)
    install(TARGETS ${target} RUNTIME DESTINATION .)
    install(DIRECTORY "$<TARGET_FILE_DIR:${target}>/data" "$<TARGET_FILE_DIR:${target}>/Maps"
            "$<TARGET_FILE_DIR:${target}>/Campaigns" DESTINATION .)

    if (MINGW)
        get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        if (EXISTS "${mingw_bin}/libwinpthread-1.dll")
            install(FILES "${mingw_bin}/libwinpthread-1.dll" DESTINATION .)
        endif ()
    endif ()

    if (NOT KR_KAM_REMAKE_DIR OR NOT IS_DIRECTORY "${KR_KAM_REMAKE_DIR}/data")
        message(WARNING "KR_KAM_REMAKE_DIR is not set to a KaM Remake installation: the package gets no kam/ files")
        return()
    endif ()
    set(kam "${KR_KAM_REMAKE_DIR}")
    foreach (sprite IN ITEMS Tileset Trees_a Units_a GUI_a GUIMain Houses_a)
        install(FILES "${kam}/data/Sprites/${sprite}.rxx" DESTINATION kam/data/Sprites)
    endforeach ()
    install(FILES "${kam}/data/defines/mapelem.dat" "${kam}/data/defines/houses.dat" "${kam}/data/defines/unit.dat"
            "${kam}/data/defines/tiles.json" DESTINATION kam/data/defines)
    install(FILES "${kam}/data/gfx/pal0.bbm" DESTINATION kam/data/gfx)
    file(GLOB fonts "${kam}/data/gfx/fonts/*.fntx")
    install(FILES ${fonts} DESTINATION kam/data/gfx/fonts)
    file(GLOB texts "${kam}/data/text/text.*.libx")
    install(FILES "${kam}/data/locales.txt" DESTINATION kam/data)
    install(FILES ${texts} DESTINATION kam/data/text)
    install(FILES "${kam}/data/sfx/sounds.dat" DESTINATION kam/data/sfx)
    install(DIRECTORY "${kam}/data/sfx/speech.eng" DESTINATION kam/data/sfx)
    install(FILES "${kam}/Sounds/UI/ButtonClick.wav" DESTINATION kam/Sounds/UI)
    install(FILES "${kam}/Sounds/Misc/Victory.wav" "${kam}/Sounds/Misc/Defeat.wav" DESTINATION kam/Sounds/Misc)
    install(FILES "${kam}/Sounds/Buildings/MarketPlace/Trade.wav" DESTINATION kam/Sounds/Buildings/MarketPlace)
    install(DIRECTORY "${kam}/Music" DESTINATION kam)
endfunction()
