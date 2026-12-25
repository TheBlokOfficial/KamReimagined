# Unit tests (Catch2 v3). Layout: tests/<module>/<feature>_test.cpp.
# One executable per module; adding a test file = add it to the module's SOURCES list.
# Add a new module with: kr_add_tests(<module> SOURCES <module>/<feature>_test.cpp ...)

# The data directories the tests are given are relative to the directory of the test executables, which each of them
# makes its working directory (support/test_program.cpp): an absolute path in a compile command differs between
# checkouts, so the compiler cache of one would not serve another.
file(RELATIVE_PATH kr_source "${CMAKE_CURRENT_BINARY_DIR}" "${PROJECT_SOURCE_DIR}")
string(REGEX REPLACE "/$" "" kr_source "${kr_source}")
file(RELATIVE_PATH kr_game_data "${CMAKE_CURRENT_BINARY_DIR}" "${PROJECT_BINARY_DIR}/src/app/data")

kr_add_tests(core
    SOURCES
        core/version_test.cpp
        core/fixed_test.cpp
        core/random_test.cpp
        core/state_hasher_test.cpp
        core/binary_stream_test.cpp
        core/archive_test.cpp
        core/isqrt_test.cpp
        core/logger_test.cpp)

kr_add_tests(audio
    SOURCES
        audio/music_test.cpp
        audio/playlist_test.cpp
        audio/spatial_test.cpp)

kr_add_tests(data
    SOURCES
        data/combat_rules_test.cpp
        data/combat_kam_remake_test.cpp
        data/map_reader_test.cpp
        data/map_kam_remake_test.cpp
        data/map_elements_test.cpp
        data/mission_script_test.cpp
        data/movement_rules_test.cpp
        data/rxx_reader_test.cpp
        data/rxx_kam_remake_test.cpp
        data/json_test.cpp
        data/settings_test.cpp
        data/sound_bank_test.cpp
        data/terrain_kinds_test.cpp
        data/kam_tiles_test.cpp
        data/deposit_table_test.cpp
        data/terrain_transitions_test.cpp
        data/tile_look_conversion_test.cpp
        data/tile_look_kam_remake_test.cpp
        data/tile_overlays_test.cpp
        data/house_dat_test.cpp
        data/build_menu_test.cpp
        data/house_types_test.cpp
        data/house_footprint_test.cpp
        data/houses_kam_remake_test.cpp
        data/house_body_mask_kam_remake_test.cpp
        data/house_view_rows_kam_remake_test.cpp
        data/ai_setup_test.cpp
        data/ai_tactics_test.cpp
        data/unit_dat_test.cpp
        data/units_kam_remake_test.cpp
        data/unit_types_test.cpp
        data/unit_types_kam_remake_test.cpp
        data/market_look_test.cpp
        data/market_ratios_test.cpp
        data/unit_voices_test.cpp
        data/house_work_sounds_test.cpp
        data/worker_step_sounds_test.cpp
        data/ware_distribution_test.cpp
        data/ware_types_test.cpp
        data/work_plans_test.cpp
        data/work_plans_kam_remake_test.cpp
        data/palette_colors_test.cpp
        data/fntx_reader_test.cpp
        data/fntx_kam_remake_test.cpp
        data/campaign_test.cpp
        data/libx_reader_test.cpp
        data/map_info_file_test.cpp
        data/libx_kam_remake_test.cpp
        data/fntx_metrics_kam_remake_test.cpp
        data/localized_texts_test.cpp
        data/own_texts_test.cpp
        data/pack_file_test.cpp
        data/scenario_palette_test.cpp
        data/mission_unlocks_test.cpp
        data/mission_events_test.cpp
        data/goal_sets_test.cpp
        data/object_groups_test.cpp
        data/deflate_test.cpp)
target_compile_definitions(kr_data_tests PRIVATE
    KR_TEXTS_ASSETS_DIR="${kr_source}/assets_src/texts"
    KR_SCENARIOS_ASSETS_DIR="${kr_source}/assets_src/scenarios"
    KR_TERRAIN_ASSETS_DIR="${kr_source}/assets_src/terrain"
    KR_HOUSES_ASSETS_DIR="${kr_source}/assets_src/houses"
    KR_PLAYERS_ASSETS_DIR="${kr_source}/assets_src/players"
    KR_OBJECTS_ASSETS_DIR="${kr_source}/assets_src/objects"
    KR_UNITS_ASSETS_DIR="${kr_source}/assets_src/units"
    KR_WARES_ASSETS_DIR="${kr_source}/assets_src/wares"
    KR_SOUND_ASSETS_DIR="${kr_source}/assets_src/sound"
    KR_MISSIONS_ASSETS_DIR="${kr_source}/assets_src/missions"
    KR_AI_ASSETS_DIR="${kr_source}/assets_src/ai")
# zlib builds synthetic archives; stb_image decodes the reference PNGs of the KaM Remake comparison test.
target_link_libraries(kr_data_tests PRIVATE thirdparty::zlib thirdparty::stb_image)

kr_add_tests(asset_import
    SOURCES
        asset_import/unlock_script_test.cpp
        asset_import/campaign_script_test.cpp
        asset_import/pack_import_test.cpp
        asset_import/input_files_test.cpp)
target_compile_definitions(kr_asset_import_tests PRIVATE KR_ASSETS_DIR="${kr_source}/assets_src")

kr_add_tests(sim
    SOURCES
        sim/terrain_generator_test.cpp
        sim/terrain_test.cpp
        sim/terrain_state_test.cpp
        sim/world_test.cpp
        sim/pool_test.cpp
        sim/state_archive_test.cpp
        sim/house_test.cpp
        sim/tree_planting_test.cpp
        sim/placement_test.cpp
        sim/site_dig_test.cpp
        sim/site_supply_test.cpp
        sim/passability_test.cpp
        sim/build_query_test.cpp
        sim/plan_test.cpp
        sim/road_task_test.cpp
        sim/field_task_test.cpp
        sim/builder_delivery_test.cpp
        sim/terrain_flatten_test.cpp
        sim/stone_dig_test.cpp
        sim/ground_derive_test.cpp
        sim/ore_dig_test.cpp
        sim/walk_connect_test.cpp
        sim/walk_area_test.cpp
        sim/unit_test.cpp
        sim/unit_walk_test.cpp
        sim/interaction_test.cpp
        sim/jam_meter_test.cpp
        sim/push_test.cpp
        sim/animal_test.cpp
        sim/formation_assignment_test.cpp
        sim/pathfinder_test.cpp
        sim/group_order_test.cpp
        sim/command_codec_test.cpp
        sim/combat_policy_test.cpp
        sim/world_save_test.cpp
        sim/world_save_dying_test.cpp
        sim/fog_test.cpp
        sim/road_route_test.cpp
        sim/storm_state_test.cpp
        sim/combat_hp_test.cpp
        sim/projectile_test.cpp
        sim/citizen_home_test.cpp
        sim/unit_thought_test.cpp
        sim/house_work_test.cpp
        sim/delivery_test.cpp
        sim/woodcutter_plan_test.cpp
        sim/school_test.cpp
        sim/inn_test.cpp)
target_include_directories(kr_sim_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_compile_definitions(kr_sim_tests PRIVATE
    KR_TEST_SAVES_DIR="${kr_source}/tests/data/saves"
    KR_TERRAIN_ASSETS_DIR="${kr_source}/assets_src/terrain"
    KR_UNITS_ASSETS_DIR="${kr_source}/assets_src/units")

# Window-free parts only: tests must not need a display or a GL driver.
kr_add_tests(platform
    SOURCES
        platform/input_test.cpp
        platform/clock_test.cpp
        platform/recycle_test.cpp)

kr_add_tests(render
    SOURCES
        render/terrain_appearance_test.cpp
        render/terrain_atlas_test.cpp
        render/terrain_view_math_test.cpp
        render/terrain_picking_test.cpp
        render/map_object_layer_test.cpp
        render/tile_overlays_test.cpp
        render/tile_outline_test.cpp
        render/world_sprite_layer_test.cpp
        render/house_build_steps_test.cpp
        render/ui_draw_list_test.cpp
        render/ui_background_kam_remake_test.cpp)
target_compile_definitions(kr_render_tests PRIVATE
    KR_TERRAIN_ASSETS_DIR="${kr_source}/assets_src/terrain")

# GPU tests open a window and need a GL 4.6 driver, so they live in their own executable with the CTest label
# `gpu` (exclude with `ctest -LE gpu`). Without a usable context they report SKIP (Catch2 exit code 4).
# The shared RESOURCE_LOCK keeps them from opening windows at the same time under `ctest -j`.
add_executable(kr_render_gpu_tests render/terrain_gpu_test.cpp render/terrain_layers_gpu_test.cpp
    render/sprite_gpu_test.cpp render/ui_gpu_test.cpp support/test_program.cpp)
target_link_libraries(kr_render_gpu_tests PRIVATE kr::render Catch2::Catch2WithMain)
target_compile_definitions(kr_render_gpu_tests PRIVATE
    KR_TERRAIN_KINDS_PATH="${kr_source}/assets_src/terrain/terrain_kinds.json"
    KR_TERRAIN_TRANSITIONS_PATH="${kr_source}/assets_src/terrain/terrain_transitions.json")
kr_set_warnings(kr_render_gpu_tests)
catch_discover_tests(kr_render_gpu_tests
    TEST_PREFIX "render.gpu."
    PROPERTIES LABELS gpu RESOURCE_LOCK gpu SKIP_RETURN_CODE 4)

kr_add_tests(gizmo
    SOURCES
        gizmo/registry_test.cpp
        gizmo/passability_layer_test.cpp
        gizmo/terrain_layers_test.cpp)
target_compile_definitions(kr_gizmo_tests PRIVATE
    KR_TERRAIN_ASSETS_DIR="${kr_source}/assets_src/terrain"
    KR_TEXTS_ASSETS_DIR="${kr_source}/assets_src/texts")

kr_add_tests(ui
    SOURCES
        ui/text_layout_test.cpp
        ui/text_layout_spec_test.cpp
        ui/column_list_test.cpp
        ui/edit_box_test.cpp
        ui/radio_test.cpp
        ui/drop_columns_test.cpp
        ui/dropdown_test.cpp
        ui/edit_field_test.cpp
        ui/popup_menu_test.cpp
        ui/modal_test.cpp
        ui/widgets_test.cpp
        ui/chart_test.cpp
        ui/widgets_spec_test.cpp
        ui/army_panel_test.cpp
        ui/army_panel_spec_test.cpp
        ui/house_panel_test.cpp
        ui/stats_panel_test.cpp
        ui/ui_scale_test.cpp)

kr_add_tests(menu
    SOURCES
        menu/lobby_chat_test.cpp
        menu/lobby_page_test.cpp
        menu/lobby_players_test.cpp
        menu/lobby_setup_test.cpp
        menu/map_editor_list_test.cpp
        menu/map_selection_test.cpp
        menu/navigation_test.cpp
        menu/options_layout_kam_remake_test.cpp
        menu/save_catalog_test.cpp
        menu/save_name_test.cpp
        menu/server_list_test.cpp
        menu/server_windows_test.cpp
        menu/player_name_test.cpp)

add_test(NAME ui.boundary.no_sim_include
    COMMAND ${CMAKE_COMMAND} -DMODULE_DIR=${PROJECT_SOURCE_DIR}/src/ui -P ${CMAKE_CURRENT_SOURCE_DIR}/ui/no_sim_include.cmake)
add_test(NAME menu.boundary.no_sim_include
    COMMAND ${CMAKE_COMMAND} -DMODULE_DIR=${PROJECT_SOURCE_DIR}/src/menu -P ${CMAKE_CURRENT_SOURCE_DIR}/ui/no_sim_include.cmake)

kr_add_tests(map_stats
    SOURCES
        map_stats/measure_test.cpp)

kr_add_tests(ai
    SOURCES
        ai/classic_controller_test.cpp
        ai/command_sink_test.cpp)

add_test(NAME ai.boundary.no_world_include
    COMMAND ${CMAKE_COMMAND} -DMODULE_DIR=${PROJECT_SOURCE_DIR}/src/ai -P ${PROJECT_SOURCE_DIR}/tools/ai_boundary/no_world_include.cmake)

kr_add_tests(net
    SOURCES
        net/beacon_discovery_test.cpp
        net/beacon_test.cpp
        net/lan_details_test.cpp
        net/decoder_mutation_test.cpp
        net/message_test.cpp
        net/loopback_test.cpp
        net/enet_smoke_test.cpp
        net/enet_transport_test.cpp
        net/enet_ipv4_join_test.cpp)
target_link_libraries(kr_net_tests PRIVATE thirdparty::enet)

kr_add_tests(host
    SOURCES
        host/scheduler_test.cpp
        host/host_clock_test.cpp
        host/host_pacing_test.cpp
        host/host_rejoin_test.cpp
        host/host_hash_test.cpp
        host/input_delay_test.cpp
        host/join_check_test.cpp
        host/lobby_room_test.cpp
        host/map_receiver_test.cpp
         host/match_start_test.cpp
        host/peer_router_test.cpp
        host/return_vote_test.cpp
        host/turn_inbox_test.cpp)

kr_add_tests(content
    SOURCES
        content/original_map_test.cpp
        content/kr_map_test.cpp
        content/scenario_broken_tile_test.cpp
        content/mission_houses_test.cpp
        content/mission_units_test.cpp
        content/world_assembly_test.cpp
        content/match_assembly_test.cpp
        content/campaign_kam_remake_test.cpp
        content/campaign_catalog_test.cpp
        content/map_bundle_test.cpp
        content/map_catalog_test.cpp
        content/mp_colors_test.cpp
        content/map_locations_test.cpp
        content/map_preview_test.cpp
        content/mission_ai_test.cpp
        content/scenario_file_test.cpp
        content/scenario_load_test.cpp
        content/scenario_run_test.cpp
        content/scenario_files_test.cpp
        content/feed_hold_save_test.cpp
        content/hungry_walk_save_test.cpp
        content/fog_hunger_save_test.cpp
        content/hungry_idle_serf_save_test.cpp
        content/mission_determinism_test.cpp
        content/mission_fog_alliance_test.cpp
        content/player_view_test.cpp
        content/controller_save_test.cpp
        content/controller_host_test.cpp
        content/host_delay_test.cpp
        content/host_pacing_run_test.cpp
        content/host_rejoin_run_test.cpp
        content/state_hash_dump_test.cpp
        content/scenario_metrics_test.cpp
        content/save_file_test.cpp
        content/save_file_bounds_test.cpp
        content/save_mutation_test.cpp
        content/start_snapshot_test.cpp
    DEPS render ai host)
target_compile_definitions(kr_content_tests PRIVATE
    KR_ASSETS_DIR="${kr_source}/assets_src"
    KR_UNITS_ASSETS_DIR="${kr_source}/assets_src/units"
    KR_TERRAIN_KINDS_PATH="${kr_source}/assets_src/terrain/terrain_kinds.json"
    KR_TERRAIN_TRANSITIONS_PATH="${kr_source}/assets_src/terrain/terrain_transitions.json"
    KR_OBJECTS_ASSETS_DIR="${kr_source}/assets_src/objects"
    KR_HOUSES_ASSETS_DIR="${kr_source}/assets_src/houses"
    KR_PLAYERS_ASSETS_DIR="${kr_source}/assets_src/players"
    KR_SCENARIOS_ASSETS_DIR="${kr_source}/assets_src/scenarios"
    KR_TEST_SCENARIOS_DIR="${kr_source}/tests/data/scenarios"
    # The game's data dir with the mission events and unlocks generated at build time (src/app).
    KR_GAME_DATA_DIR="${kr_game_data}")
target_include_directories(kr_content_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/support)
add_dependencies(kr_content_tests kam_reimagined_data)
# scenario_files_test.cpp registers one case per scenario file at start-up; a new, removed or edited file
# reconfigures or rebuilds the executable so test discovery runs again.
file(GLOB kr_scenario_jsons CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/data/scenarios/*.json)
set_source_files_properties(content/scenario_files_test.cpp PROPERTIES OBJECT_DEPENDS "${kr_scenario_jsons}")

kr_add_tests(mapdoc
    SOURCES
        mapdoc/brush_test.cpp
        mapdoc/compose_test.cpp
        mapdoc/deposit_veins_test.cpp
        mapdoc/display_world_test.cpp
        mapdoc/height_brush_test.cpp
        mapdoc/history_test.cpp
        mapdoc/kind_brush_test.cpp
        mapdoc/layered_editing_test.cpp
        mapdoc/map_file_test.cpp
        mapdoc/new_map_test.cpp
        mapdoc/place_test.cpp
        mapdoc/players_test.cpp
        mapdoc/rebuild_measure_test.cpp
        mapdoc/remake_copy_test.cpp
    mapdoc/resize_test.cpp
    mapdoc/units_test.cpp
    mapdoc/validate_test.cpp)
target_compile_definitions(kr_mapdoc_tests PRIVATE
    KR_GAME_DATA_DIR="${kr_game_data}")
target_include_directories(kr_mapdoc_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/content)
add_dependencies(kr_mapdoc_tests kam_reimagined_data)

kr_add_tests(server
    SOURCES
        server/lobby_server_test.cpp
        server/serve_options_path_test.cpp
        server/soak_test.cpp)
target_compile_definitions(kr_server_tests PRIVATE KR_GAME_DATA_DIR="${kr_game_data}")
add_dependencies(kr_server_tests kam_reimagined_data)

kr_add_tests(game
    SOURCES
        game/fixed_step_loop_test.cpp
        game/game_speed_test.cpp
        game/command_line_test.cpp
        game/maturity_test.cpp
        game/camera_test.cpp
        game/data_file_policy_test.cpp
        game/group_march_test.cpp
        game/group_march_spec_test.cpp
        game/group_attack_test.cpp
        game/panel_layout_test.cpp
        game/panel_ui_test.cpp
        game/transition_test.cpp
        game/close_request_test.cpp
        game/screen_stack_test.cpp
        game/screen_flow_test.cpp
        game/map_path_test.cpp
        game/notice_log_test.cpp
        game/group_panel_test.cpp
        game/group_panel_spec_test.cpp
        game/hand_name_test.cpp
        game/viewpoint_test.cpp
        game/lan_room_test.cpp
        game/lobby_session_test.cpp
        game/map_download_test.cpp
        game/dev_guest_test.cpp
        game/join_flow_test.cpp
        game/guest_start_test.cpp
        game/own_map_lobby_test.cpp
        game/lobby_text_limit_test.cpp
        game/match_pacer_test.cpp
        game/mp_long_run_test.cpp
        game/join_text_test.cpp
        game/fog_texture_test.cpp
        game/fog_animation_test.cpp
        game/house_panel_test.cpp
        game/pending_view_test.cpp
        game/game_input_test.cpp
        game/goal_text_test.cpp
        game/unit_pick_test.cpp
        game/projectile_sprites_test.cpp
        game/unit_sprites_test.cpp
        game/autosave_test.cpp
        game/match_saver_test.cpp
        game/match_launcher_test.cpp
        game/alert_tracker_test.cpp
        game/seen_view_test.cpp
        game/minimap_test.cpp
        game/match_outcome_test.cpp
        game/editor_input_test.cpp
        game/editor_layout_kam_remake_test.cpp
        game/editor_menu_page_test.cpp
        game/editor_selection_test.cpp
        game/height_tool_test.cpp
        game/speech_locale_test.cpp)
# game_input_test.cpp drives GameInput, which has no public header.
target_include_directories(kr_game_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/game/src ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_compile_definitions(kr_game_tests PRIVATE
    KR_ASSETS_DIR="${kr_source}/assets_src"
    KR_UNITS_ASSETS_DIR="${kr_source}/assets_src/units"
    KR_TERRAIN_KINDS_PATH="${kr_source}/assets_src/terrain/terrain_kinds.json"
    KR_TERRAIN_TRANSITIONS_PATH="${kr_source}/assets_src/terrain/terrain_transitions.json"
    KR_OBJECTS_ASSETS_DIR="${kr_source}/assets_src/objects"
    KR_HOUSES_ASSETS_DIR="${kr_source}/assets_src/houses"
    KR_PLAYERS_ASSETS_DIR="${kr_source}/assets_src/players"
    # guest_start_test.cpp loads a real map with the game data, through content/scenario_support.hpp.
    KR_SCENARIOS_ASSETS_DIR="${kr_source}/assets_src/scenarios"
    KR_TEST_SCENARIOS_DIR="${kr_source}/tests/data/scenarios"
    KR_GAME_DATA_DIR="${kr_game_data}")
add_dependencies(kr_game_tests kam_reimagined_data)

# A real campaign map through game and render; same GPU rules as kr_render_gpu_tests.
add_executable(kr_game_gpu_tests game/original_map_gpu_test.cpp support/test_program.cpp)
target_link_libraries(kr_game_gpu_tests PRIVATE kr::game Catch2::Catch2WithMain)
target_compile_definitions(kr_game_gpu_tests PRIVATE
    KR_TERRAIN_KINDS_PATH="${kr_source}/assets_src/terrain/terrain_kinds.json"
    KR_TERRAIN_TRANSITIONS_PATH="${kr_source}/assets_src/terrain/terrain_transitions.json"
    KR_TERRAIN_ASSETS_DIR="${kr_source}/assets_src/terrain"
    KR_OBJECTS_ASSETS_DIR="${kr_source}/assets_src/objects")
kr_set_warnings(kr_game_gpu_tests)
catch_discover_tests(kr_game_gpu_tests
    TEST_PREFIX "game.gpu."
    PROPERTIES LABELS gpu RESOURCE_LOCK gpu SKIP_RETURN_CODE 4)

target_sources(kr_sim_tests PRIVATE sim/combat_detect_test.cpp sim/combat_fight_test.cpp)
target_sources(kr_sim_tests PRIVATE sim/house_attack_ranged_test.cpp)
target_sources(kr_sim_tests PRIVATE
    sim/combat_melee_anchor_test.cpp
    sim/combat_life_anchor_test.cpp
    sim/projectile_anchor_test.cpp)

kr_add_tests(mapgen
    SOURCES
        mapgen/generate_test.cpp
        mapgen/pencil_plan_test.cpp
        mapgen/sketch_test.cpp
        mapgen/town_layout_test.cpp)
target_compile_definitions(kr_mapgen_tests PRIVATE KR_GAME_DATA_DIR="${kr_game_data}")
target_include_directories(kr_mapgen_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/content)
add_dependencies(kr_mapgen_tests kam_reimagined_data)
