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
kr_stamp_version(kam_reimagined_server)

add_dependencies(kam_reimagined_server kam_reimagined_data)
set_target_properties(kam_reimagined_server PROPERTIES
        OUTPUT_NAME KamReimagined-Server
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/src/app")
