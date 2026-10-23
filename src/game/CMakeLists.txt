kr_add_module(game
        DEPS core platform data sim render ui
        SOURCES
        src/application.cpp
        src/camera.cpp
        src/data_file_policy.cpp
        src/fixed_step_loop.cpp
        src/game_input.cpp
        src/game_session.cpp
        src/game_ui.cpp
        src/mission_terrain.cpp
        src/mission_units.cpp
        src/original_map.cpp
        src/panel_layout.cpp
        src/panel_ui.cpp
        src/terrain_editor.cpp
        src/unit_pick.cpp
        src/unit_sprites.cpp)
