kr_add_module(sim
        DEPS core data
        SOURCES
        src/occupancy.cpp
        src/passability.cpp
        src/placement.cpp
        src/snapshot.cpp
        src/terrain.cpp
        src/terrain_generator.cpp
        src/unit.cpp
        src/walk_connect.cpp
        src/world.cpp)
