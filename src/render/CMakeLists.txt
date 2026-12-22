kr_add_module(render
        DEPS core platform data sim
        SOURCES
        src/gl_program.cpp
        src/map_draw_renderer.cpp
        src/map_object_layer.cpp
        src/screenshot.cpp
        src/sprite_atlas_gl.cpp
        src/sprite_renderer.cpp
        src/terrain_appearance.cpp
        src/terrain_atlas.cpp
        src/terrain_picking.cpp
        src/terrain_renderer.cpp
        src/tile_overlays.cpp
        src/tile_outline.cpp
        src/ui_atlas.cpp
        src/ui_draw_list.cpp
        src/ui_renderer.cpp
        src/world_sprite_layer.cpp)

target_link_libraries(kr_render PRIVATE thirdparty::stb_image_write)
