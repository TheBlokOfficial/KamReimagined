kr_add_module(server
        DEPS core data sim ai content net host
        SOURCES
        src/lobby_server.cpp
        src/serve_options.cpp
        src/server_match.cpp
        src/soak.cpp)

# The headless host: the module's runner behind a command line, no window and no platform layer.
add_executable(kam_reimagined_server src/main.cpp)
target_link_libraries(kam_reimagined_server PRIVATE kr::server)
kr_set_warnings(kam_reimagined_server)
kr_copy_mingw_runtime(kam_reimagined_server)
# It reads the data dir and the campaigns the game's build produces (src/app); the defaults point there.
add_dependencies(kam_reimagined_server kam_reimagined_data)
target_compile_definitions(kam_reimagined_server PRIVATE
        KR_SERVER_DATA_DIR="$<TARGET_FILE_DIR:kam_reimagined>/data"
        KR_SERVER_MAP="$<TARGET_FILE_DIR:kam_reimagined>/Campaigns/The Shattered Kingdom/TSK08/TSK08.map"
        KR_SERVER_MAPS_DIR="$<TARGET_FILE_DIR:kam_reimagined>/MapsMP")
