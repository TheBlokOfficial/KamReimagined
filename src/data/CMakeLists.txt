kr_add_module(data
        DEPS core
        SOURCES
        src/build_menu.cpp
        src/combat_rules.cpp
        src/deposit_table.cpp
        src/fntx_file.cpp
        src/goal_sets.cpp
        src/house_dat.cpp
        src/house_types.cpp
        src/house_work_sounds.cpp
        src/json.cpp
        src/kam_tiles.cpp
        src/libx_file.cpp
        src/localized_texts.cpp
        src/map_elements.cpp
        src/map_file.cpp
        src/map_info_file.cpp
        src/settings.cpp
        src/sound_bank.cpp
        src/map_object_rules.cpp
        src/market_look.cpp
        src/market_ratios.cpp
        src/minimap_settings.cpp
        src/mission_script.cpp
        src/mission_unlocks.cpp
        src/movement_rules.cpp
        src/own_texts.cpp
        src/palette.cpp
        src/player_colors.cpp
        src/rxx_file.cpp
        src/scenario_palette.cpp
        src/terrain_kinds.cpp
        src/terrain_transitions.cpp
        src/tile_overlays.cpp
        src/tile_look_conversion.cpp
        src/unit_dat.cpp
        src/unit_types.cpp
        src/unit_voices.cpp
        src/ware_distribution.cpp
        src/ware_types.cpp
        src/work_plans.cpp
        src/worker_step_sounds.cpp
        src/zlib_inflater.cpp)

# zlib and yyjson are implementation details of the readers; they do not leak into the public headers.
target_link_libraries(kr_data PRIVATE thirdparty::zlib thirdparty::yyjson)
