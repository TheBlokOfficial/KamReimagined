add_executable(kam_reimagined src/main.cpp)
target_link_libraries(kam_reimagined PRIVATE kr::game)
kr_set_warnings(kam_reimagined)

# The game's own data files ship in data/ next to the executable (see ApplicationOptions::dataDir).
# A file-level rule rather than POST_BUILD, so editing a data file re-copies it without relinking the game.
set(KR_TERRAIN_KINDS_SOURCE "${PROJECT_SOURCE_DIR}/assets_src/terrain/terrain_kinds.json")
set(KR_TERRAIN_KINDS_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/data/terrain/terrain_kinds.json")
add_custom_command(OUTPUT "${KR_TERRAIN_KINDS_OUTPUT}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/data/terrain"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KR_TERRAIN_KINDS_SOURCE}" "${KR_TERRAIN_KINDS_OUTPUT}"
        DEPENDS "${KR_TERRAIN_KINDS_SOURCE}"
        COMMENT "Copying game data files")
add_custom_target(kam_reimagined_data ALL DEPENDS "${KR_TERRAIN_KINDS_OUTPUT}")
add_dependencies(kam_reimagined kam_reimagined_data)

# Ship the MinGW thread runtime next to the executable so the game runs outside CLion.
if (MINGW)
    get_filename_component(KR_MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(KR_WINPTHREAD_DLL "${KR_MINGW_BIN}/libwinpthread-1.dll")
    if (EXISTS "${KR_WINPTHREAD_DLL}")
        add_custom_command(TARGET kam_reimagined POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KR_WINPTHREAD_DLL}" "$<TARGET_FILE_DIR:kam_reimagined>")
    endif ()
endif ()
