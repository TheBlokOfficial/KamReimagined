kr_add_module(map_stats
    DEPS data sim
    SOURCES src/measure.cpp)

add_executable(map_stats src/main.cpp)
target_link_libraries(map_stats PRIVATE kr::map_stats kr::content)
kr_set_warnings(map_stats)
# The data files and runtime packs of the built game are the tool's default --data.
target_compile_definitions(map_stats PRIVATE KR_GAME_DATA_DIR="$<TARGET_FILE_DIR:kam_reimagined>/data")
add_dependencies(map_stats kam_reimagined_data)
