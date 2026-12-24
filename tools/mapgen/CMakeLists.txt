add_executable(mapgen main.cpp layout_picture.cpp)
target_link_libraries(mapgen PRIVATE kr::mapgen kr::content thirdparty::stb_image_write)
kr_set_warnings(mapgen)
# The data files and runtime packs of the built game are the tool's default --data.
target_compile_definitions(mapgen PRIVATE KR_GAME_DATA_DIR="$<TARGET_FILE_DIR:kam_reimagined>/data")
add_dependencies(mapgen kam_reimagined_data)
