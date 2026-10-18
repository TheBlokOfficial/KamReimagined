cmake_minimum_required(VERSION 3.28)

project(KamReimagined
    VERSION 0.0.1
    DESCRIPTION "Knights and Merchants remake with a modular C++ architecture"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(KR_BUILD_TESTS "Build unit tests" ON)
option(KR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

# The game ships self-contained: link the MinGW runtime (libstdc++, libgcc, winpthread) statically.
if(MINGW)
    add_link_options(-static)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(KrModule)

add_subdirectory(src)

if(KR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
