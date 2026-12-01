kr_add_module(audio
        DEPS core
        SOURCES
        src/audio.cpp
        src/playlist.cpp)

target_link_libraries(kr_audio PRIVATE thirdparty::miniaudio)
