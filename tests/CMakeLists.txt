# Unit tests (Catch2 v3). Layout: tests/<module>/<feature>_test.cpp.
# One executable per module; adding a test file = add it to the module's SOURCES list.
# Add a new module with: kr_add_tests(<module> SOURCES <module>/<feature>_test.cpp ...)

kr_add_tests(core
    SOURCES
        core/version_test.cpp
        core/fixed_test.cpp
        core/random_test.cpp
        core/state_hasher_test.cpp
        core/binary_stream_test.cpp)

kr_add_tests(data
    SOURCES
        data/rxx_reader_test.cpp
        data/rxx_kam_remake_test.cpp
        data/terrain_base_tiles_test.cpp)
# zlib builds synthetic archives; stb_image decodes the reference PNGs of the KaM Remake comparison test.
target_link_libraries(kr_data_tests PRIVATE thirdparty::zlib thirdparty::stb_image)

kr_add_tests(sim
    SOURCES
        sim/terrain_generator_test.cpp
        sim/world_test.cpp)

# Window-free parts only: tests must not need a display or a GL driver.
kr_add_tests(platform
    SOURCES
        platform/input_test.cpp
        platform/clock_test.cpp)

kr_add_tests(game
    SOURCES
        game/fixed_step_loop_test.cpp
        game/command_line_test.cpp)
