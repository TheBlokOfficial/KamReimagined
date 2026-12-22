kr_add_module(core
        SOURCES
        src/binary_stream.cpp
        src/logger.cpp
        src/random.cpp
        src/state_hasher.cpp
        src/version.cpp)

# The generated build_info.hpp (cmake/KrBuildInfo.cmake) is private to version.cpp; other modules use version.hpp.
# The version label is not in this library: see kr_stamp_version.
target_include_directories(kr_core PRIVATE ${CMAKE_BINARY_DIR}/generated/core)
