add_library(kr_asset_import STATIC src/unlock_script.cpp src/campaign_script.cpp src/event_script.cpp
        src/pack_import.cpp src/input_files.cpp)
add_library(kr::asset_import ALIAS kr_asset_import)
target_include_directories(kr_asset_import PUBLIC include)
target_link_libraries(kr_asset_import PUBLIC kr::data)
kr_set_warnings(kr_asset_import)

add_executable(asset_import src/main.cpp)
target_link_libraries(asset_import PRIVATE kr::asset_import)
kr_set_warnings(asset_import)
# A relink of unchanged code gives the same bytes, so the imports do not run again for it (see src/app).
if(MINGW)
    target_link_options(asset_import PRIVATE -Wl,--no-insert-timestamp)
endif()
