cmake_minimum_required(VERSION 3.28)

project(KamReimagined
    VERSION 0.1.0
    DESCRIPTION "Knights and Merchants remake with a modular C++ architecture"
    LANGUAGES CXX C) # C only for third-party sources (zlib, stb_image, glad, GLFW)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(KR_BUILD_TESTS "Build unit tests" ON)
option(KR_PLAYER_BUILD "Default to player mode (ADR-0033 maturity switch); the release package sets it" OFF)
option(KR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

# The game ships self-contained: link the MinGW C++ runtime statically. A blanket `-static`
# breaks the link with CLion's bundled MinGW (unresolved __ms_vsnprintf / __intrinsic_setjmpex).
if(MINGW)
    add_link_options(-static-libgcc -static-libstdc++)
    # Static winpthread does not link with this toolchain either, so libwinpthread-1.dll is
    # copied next to the executable instead (see cmake/KrRuntime.cmake) and ships with the game.
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(KrModule)
include(KrRuntime)
include(KrBuildInfo)
include(Dependencies)

add_subdirectory(src)
add_subdirectory(tools/market_ratios)
add_subdirectory(tools/asset_import)
add_subdirectory(tools/window_spike)

if(KR_BUILD_TESTS)
    enable_testing()
    include(KrTests)
    add_subdirectory(tests)
endif()

# Portable zip: tools/package.ps1. After every install() rule.
set(CPACK_PACKAGE_NAME "KamReimagined")
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_FILE_NAME "KamReimagined-${PROJECT_VERSION}-win64")
include(CPack)
