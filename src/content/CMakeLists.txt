kr_add_module(content
        DEPS core data sim
        SOURCES
        src/mission_terrain.cpp
        src/mission_units.cpp
        src/original_map.cpp
        src/scenario_build.cpp
        src/scenario_expect.cpp
        src/scenario_order_table.cpp
        src/scenario_orders.cpp
        src/scenario_parse.cpp
        src/scenario_parse_expect.cpp
        src/scenario_parse_orders.cpp
        src/scenario_parse_world.cpp
        src/scenario_resolve.cpp
        src/scenario_run.cpp
        src/scenario_setup.cpp
        src/world_assembly.cpp)
