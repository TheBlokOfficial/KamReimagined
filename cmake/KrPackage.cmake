# kr_install_game(<target>)
#
# Install rules of the portable package (tools/package.ps1 builds Release and runs cpack): the executable, its own
# data/ (with the runtime packs), Maps/, MapsMP/ and Campaigns/ from the build directory, and the MinGW thread runtime.
# The game reads nothing from the KaM Remake installation at run time (ADR-0035); only asset_import does, at build time.

function(kr_install_game target)
    install(TARGETS ${target} RUNTIME DESTINATION .)
    install(DIRECTORY "$<TARGET_FILE_DIR:${target}>/data" "$<TARGET_FILE_DIR:${target}>/Maps"
            "$<TARGET_FILE_DIR:${target}>/MapsMP" "$<TARGET_FILE_DIR:${target}>/Campaigns" DESTINATION .)

    if (MINGW)
        get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        if (EXISTS "${mingw_bin}/libwinpthread-1.dll")
            install(FILES "${mingw_bin}/libwinpthread-1.dll" DESTINATION .)
        endif ()
    endif ()

endfunction()

function(kr_install_server target)
    set(root "${CMAKE_CURRENT_BINARY_DIR}")
    install(TARGETS ${target} RUNTIME DESTINATION . COMPONENT Server)
    if (MINGW)
        install(FILES "${root}/libwinpthread-1.dll" DESTINATION . COMPONENT Server OPTIONAL)
    endif ()
    install(DIRECTORY "${root}/MapsMP" DESTINATION . COMPONENT Server)
    # The rules fingerprint includes sound timing tables. Only defines supplies pack entries to the loader.
    foreach (dir IN ITEMS ai houses missions objects players sound terrain units wares)
        install(DIRECTORY "${root}/data/${dir}" DESTINATION data COMPONENT Server
                FILES_MATCHING PATTERN "*.json" PATTERN "voices.json" EXCLUDE PATTERN "overlays.json" EXCLUDE)
    endforeach ()
    install(FILES "${root}/data/packs/defines.krpk" DESTINATION data/packs COMPONENT Server)
endfunction()
