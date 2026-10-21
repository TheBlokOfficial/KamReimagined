add_executable(kam_reimagined src/main.cpp)
target_link_libraries(kam_reimagined PRIVATE kr::game)
kr_set_warnings(kam_reimagined)

# The game's own data files ship in data/ next to the executable (see ApplicationOptions::dataDir).
# A file-level rule rather than POST_BUILD, so editing a data file re-copies it without relinking the game.
set(KR_GAME_DATA_OUTPUTS "")
foreach (data_file IN ITEMS terrain/terrain_kinds.json terrain/terrain_transitions.json
        terrain/overlays.json objects/map_objects.json houses/houses.json players/player_colors.json
        units/units.json units/movement.json)
    set(data_source "${PROJECT_SOURCE_DIR}/assets_src/${data_file}")
    set(data_output "${CMAKE_CURRENT_BINARY_DIR}/data/${data_file}")
    get_filename_component(data_output_dir "${data_output}" DIRECTORY)
    add_custom_command(OUTPUT "${data_output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${data_output_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${data_source}" "${data_output}"
            DEPENDS "${data_source}"
            COMMENT "Copying game data file ${data_file}")
    list(APPEND KR_GAME_DATA_OUTPUTS "${data_output}")
endforeach ()
add_custom_target(kam_reimagined_data ALL DEPENDS ${KR_GAME_DATA_OUTPUTS})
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
