kr_add_module(data
        DEPS core
        SOURCES
        src/map_file.cpp
        src/rxx_file.cpp
        src/terrain_base_tiles.cpp
        src/zlib_inflater.cpp)

# zlib is an implementation detail of the readers; it does not leak into the public headers.
target_link_libraries(kr_data PRIVATE thirdparty::zlib)
