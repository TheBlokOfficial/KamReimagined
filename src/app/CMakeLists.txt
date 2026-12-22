add_executable(kam_reimagined src/main.cpp)
if(WIN32)
    target_sources(kam_reimagined PRIVATE resources/app.rc)
    set_source_files_properties(resources/app.rc PROPERTIES OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/app_icon.ico")
endif()
target_link_libraries(kam_reimagined PRIVATE kr::game kr::platform)
kr_set_warnings(kam_reimagined)
kr_stamp_version(kam_reimagined)

# The game's own data files ship in data/ next to the executable (see RunPaths::dataDir).
# A file-level rule rather than POST_BUILD, so editing a data file re-copies it without relinking the game.
set(KR_GAME_DATA_OUTPUTS "")
foreach (data_file IN ITEMS terrain/terrain_kinds.json terrain/terrain_transitions.json terrain/deposits.json
        terrain/overlays.json objects/map_objects.json houses/houses.json houses/market.json houses/build_menu.json houses/work_plans.json houses/ware_distribution.json players/player_colors.json players/mp_player_colors.json
        units/units.json units/movement.json units/combat.json scenarios/palette.json wares/wares.json wares/market_ratios.json
        texts/ui_texts.json missions/goal_sets.json sound/voices.json sound/house_work.json sound/worker_steps.json ui/minimap.json
        ui/maturity.json ai/tactics.json
        ui/icons/terrain_24.png ui/icons/town_24.png ui/icons/players_24.png ui/icons/menu_24.png ui/icons/kind_20.png ui/icons/height_20.png
        ui/icons/deposit_20.png ui/icons/tree_20.png ui/icons/object_20.png ui/icons/undo_20.png ui/icons/redo_20.png ui/icons/layers_20.png
        ui/icons/problems_20.png ui/icons/try_20.png ui/icons/circle_16.png ui/icons/square_16.png ui/icons/plus_16.png ui/icons/NOTICE.txt)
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

# House locks of the campaign missions, read by asset_import from the Remake scripts (ADR-0026). Skipped without a
# Remake installation, as the maps are; a mission with no file there simply has no lock rules.
include(KrMaps)
# The imports depend on a copy of the importer that is rewritten only when its bytes change, so a relink of the same
# code does not run them again; its code is whatever the linker took into it. They name the executable by generator
# expression, because the bare target name would make them depend on the file itself.
set(importer_copy "${CMAKE_CURRENT_BINARY_DIR}/importer/asset_import.bin")
add_custom_command(OUTPUT "${importer_copy}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/importer"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:asset_import>" "${importer_copy}"
        DEPENDS asset_import
        COMMENT "Checking whether the asset importer changed")

if (KR_KAM_REMAKE_DIR AND IS_DIRECTORY "${KR_KAM_REMAKE_DIR}/Campaigns")
    # The 22 TSK and TPR missions whose script locks hand 0's houses; the others (TSK03, TPR01, ...) have none.
    set(KR_UNLOCK_MISSIONS TSK01 TSK02 TSK04 TSK05 TSK07 TSK08 TSK09 TSK11 TSK12 TSK14 TSK15 TSK16 TSK18 TSK20
            TPR03 TPR04 TPR06 TPR07 TPR09 TPR10 TPR12 TPR14)
    set(unlock_stamp "${CMAKE_CURRENT_BINARY_DIR}/data/unlocks/imported.stamp")
    set(unlock_scripts)
    foreach (mission IN LISTS KR_UNLOCK_MISSIONS)
        file(GLOB_RECURSE mission_scripts "${KR_KAM_REMAKE_DIR}/Campaigns/*/${mission}/${mission}.script")
        list(APPEND unlock_scripts ${mission_scripts})
    endforeach ()
    add_custom_command(OUTPUT "${unlock_stamp}"
            COMMAND "$<TARGET_FILE:asset_import>" "${KR_KAM_REMAKE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/data" ${KR_UNLOCK_MISSIONS}
            COMMAND ${CMAKE_COMMAND} -E touch "${unlock_stamp}"
            DEPENDS "${importer_copy}" ${unlock_scripts}
            COMMENT "Importing mission unlock files")
    list(APPEND KR_GAME_DATA_OUTPUTS "${unlock_stamp}")

    # Mission events (ADR-0031): the time-triggered messages of all 34 campaign scripts; a mission with none gets
    # no file.
    set(KR_EVENT_MISSIONS)
    foreach (n RANGE 1 20)
        list(APPEND KR_EVENT_MISSIONS "TSK${n}")
    endforeach ()
    foreach (n RANGE 1 14)
        list(APPEND KR_EVENT_MISSIONS "TPR${n}")
    endforeach ()
    list(TRANSFORM KR_EVENT_MISSIONS REPLACE "^(TSK|TPR)([0-9])$" "\\10\\2")
    set(events_stamp "${CMAKE_CURRENT_BINARY_DIR}/data/events/imported.stamp")
    set(event_scripts)
    foreach (mission IN LISTS KR_EVENT_MISSIONS)
        file(GLOB_RECURSE mission_scripts "${KR_KAM_REMAKE_DIR}/Campaigns/*/${mission}/${mission}.script")
        list(APPEND event_scripts ${mission_scripts})
    endforeach ()
    add_custom_command(OUTPUT "${events_stamp}"
            COMMAND "$<TARGET_FILE:asset_import>" --events "${KR_KAM_REMAKE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/data" ${KR_EVENT_MISSIONS}
            COMMAND ${CMAKE_COMMAND} -E touch "${events_stamp}"
            DEPENDS "${importer_copy}" ${event_scripts}
            COMMENT "Importing mission event files")
    list(APPEND KR_GAME_DATA_OUTPUTS "${events_stamp}")

    # Runtime packs and their provenance manifest (ADR-0035): the game reads these instead of the install.
    set(packs_dir "${CMAKE_CURRENT_BINARY_DIR}/data/packs")
    set(packs_stamp "${packs_dir}/imported.stamp")
    set(pack_sprites)
    foreach (sprite IN ITEMS Tileset Trees_a Units_a Houses_a GUI_a GUIMain)
        list(APPEND pack_sprites "${KR_KAM_REMAKE_DIR}/data/Sprites/${sprite}.rxx")
    endforeach ()
    set(pack_fonts)
    foreach (font IN ITEMS outline grey metal game mini antiqua arial)
        list(APPEND pack_fonts "${KR_KAM_REMAKE_DIR}/data/gfx/fonts/${font}.fntx")
    endforeach ()
    file(GLOB pack_texts "${KR_KAM_REMAKE_DIR}/data/text/text.*.libx")
    # Sound files copied by the importer; a configure-time glob, so a new file needs a reconfigure.
    file(GLOB_RECURSE pack_sounds "${KR_KAM_REMAKE_DIR}/data/sfx/speech.*/*" "${KR_KAM_REMAKE_DIR}/Music/*")
    foreach (wav IN ITEMS UI/ButtonClick Misc/Victory Misc/Defeat Buildings/MarketPlace/Trade
                          Chat/ChatOpen Chat/ChatClose Chat/ChatArrive Chat/ChatTeam Chat/ChatSystem)
        list(APPEND pack_sounds "${KR_KAM_REMAKE_DIR}/Sounds/${wav}.wav")
    endforeach ()
    add_custom_command(OUTPUT "${packs_stamp}"
            COMMAND "$<TARGET_FILE:asset_import>" --packs "${KR_KAM_REMAKE_DIR}" "${PROJECT_SOURCE_DIR}/assets_src" "${packs_dir}"
            COMMAND ${CMAKE_COMMAND} -E touch "${packs_stamp}"
            DEPENDS "${importer_copy}" "${PROJECT_SOURCE_DIR}/assets_src/import/provenance.json"
                    "${PROJECT_SOURCE_DIR}/assets_src/import/input_files.json"
                    "${PROJECT_SOURCE_DIR}/assets_src/terrain/terrain_kinds.json"
                    "${KR_KAM_REMAKE_DIR}/data/gfx/pal0.bbm" "${KR_KAM_REMAKE_DIR}/data/defines/tiles.json"
                    "${KR_KAM_REMAKE_DIR}/data/defines/mapelem.dat" "${KR_KAM_REMAKE_DIR}/data/defines/houses.dat"
                    "${KR_KAM_REMAKE_DIR}/data/defines/unit.dat" ${pack_sprites}
                    "${KR_KAM_REMAKE_DIR}/data/locales.txt" ${pack_texts} ${pack_fonts}
                    "${KR_KAM_REMAKE_DIR}/data/sfx/sounds.dat" ${pack_sounds}
            COMMENT "Importing runtime packs")
    list(APPEND KR_GAME_DATA_OUTPUTS "${packs_stamp}")
else ()
    message(WARNING "KR_KAM_REMAKE_DIR is not set to a KaM Remake installation: no runtime packs, the game cannot start")
endif ()
add_custom_target(kam_reimagined_data ALL DEPENDS ${KR_GAME_DATA_OUTPUTS})
add_dependencies(kam_reimagined kam_reimagined_data)

# The shipped maps, copied from the KaM Remake installation at configure time (see RunPaths::mapsDir).
include(KrMaps)
kr_copy_maps("${CMAKE_CURRENT_BINARY_DIR}")
kr_copy_mp_maps("${CMAKE_CURRENT_BINARY_DIR}")
kr_copy_campaigns("${CMAKE_CURRENT_BINARY_DIR}")

# The executable has no console in non-Debug builds (the package is double-clicked); the platform layer then sends
# stderr to log.txt. Debug keeps the console of the terminal or debugger that started it.
set_target_properties(kam_reimagined PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
target_compile_definitions(kam_reimagined PRIVATE $<$<NOT:$<CONFIG:Debug>>:KR_WINDOWED_BUILD>
                          $<$<BOOL:${KR_PLAYER_BUILD}>:KR_PLAYER_BUILD>)

include(KrPackage)
kr_install_game(kam_reimagined)
kr_install_server(kam_reimagined_server)
