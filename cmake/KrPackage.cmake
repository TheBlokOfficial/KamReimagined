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
