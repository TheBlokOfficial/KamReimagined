# Third-party dependencies (ADR-0001): fetched with FetchContent, pinned to release tags,
# built from source together with the game.
#
# Our warning flags are applied per target by kr_set_warnings() and never globally, so
# third-party code is built with its own flags. SYSTEM include directories keep warnings
# from third-party headers out of our translation units.

include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

# zlib: inflates KaM Remake .rxx/.rxa archives (module data, asset importer).
# Only the sources are fetched (SOURCE_SUBDIR points at a directory without CMakeLists.txt) and built
# as our own static target: zlib's CMakeLists always adds a shared library, examples and install rules,
# and moves zconf.h around in the source tree. The gz* file API is left out because nothing needs it.
# Pinned by the release tarball's hash (identical to the zlib.net copy), so a moved tag cannot change the code.
FetchContent_Declare(zlib
    URL      https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz
    URL_HASH SHA256=BB329A0A2CD0274D05519D61C667C062E06990D72E125EE2DFA8DE64F0119D16
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(zlib)

add_library(kr_zlib STATIC
    ${zlib_SOURCE_DIR}/adler32.c
    ${zlib_SOURCE_DIR}/compress.c
    ${zlib_SOURCE_DIR}/crc32.c
    ${zlib_SOURCE_DIR}/deflate.c
    ${zlib_SOURCE_DIR}/infback.c
    ${zlib_SOURCE_DIR}/inffast.c
    ${zlib_SOURCE_DIR}/inflate.c
    ${zlib_SOURCE_DIR}/inftrees.c
    ${zlib_SOURCE_DIR}/trees.c
    ${zlib_SOURCE_DIR}/uncompr.c
    ${zlib_SOURCE_DIR}/zutil.c)
add_library(thirdparty::zlib ALIAS kr_zlib)
target_include_directories(kr_zlib SYSTEM PUBLIC ${zlib_SOURCE_DIR})

# yyjson: JSON reader (module data only, behind kr/data/json.hpp; ADR-0005). Plain C, one source file,
# built as our own static target like zlib, so its CMake options and install rules stay out of the tree.
# The release has no asset, so the tag archive is pinned by its hash.
FetchContent_Declare(yyjson
    URL      https://github.com/ibireme/yyjson/archive/refs/tags/0.13.0.tar.gz
    URL_HASH SHA256=34E0F62A2BC11AB20D601E8CA1CC2B2079503AA45119A19133D89D19B94A0FAE
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(yyjson)

add_library(kr_yyjson STATIC ${yyjson_SOURCE_DIR}/src/yyjson.c)
add_library(thirdparty::yyjson ALIAS kr_yyjson)
target_include_directories(kr_yyjson SYSTEM PUBLIC ${yyjson_SOURCE_DIR}/src)

# miniaudio: audio device, mixing and music decoding (module audio only, ADR-0028). One header, so the
# implementation is compiled once in our own static target, like stb_image. The tag archive is pinned by its hash.
# Encoding and generation are left out; nothing in the game needs them.
FetchContent_Declare(miniaudio
    URL      https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz
    URL_HASH SHA256=838BA55A21C9142ADF7B76BDC4351E5CD8B7AE128F46B25EC25F94AE9969C600
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(miniaudio)

set(kr_miniaudio_impl ${CMAKE_CURRENT_BINARY_DIR}/kr_miniaudio/miniaudio_impl.c)
file(CONFIGURE OUTPUT ${kr_miniaudio_impl}
    CONTENT "#define MINIAUDIO_IMPLEMENTATION\n#include <miniaudio.h>\n")
add_library(kr_miniaudio STATIC ${kr_miniaudio_impl})
add_library(thirdparty::miniaudio ALIAS kr_miniaudio)
target_include_directories(kr_miniaudio SYSTEM PUBLIC ${miniaudio_SOURCE_DIR})
target_compile_definitions(kr_miniaudio PUBLIC MA_NO_ENCODING MA_NO_GENERATION)

# ENet (zpl-c fork v2.7.3): reliable UDP transport for multiplayer (module net, ADR-0041). One header, so the
# implementation is compiled once in our own static target, like miniaudio. Pinned to the release's commit archive,
# so a moved tag cannot change the code. GCC ignores the header's #pragma comment(lib), so the Windows system
# libraries are linked here. enet_initialize() also calls timeBeginPeriod(1) (process-wide timer resolution).
FetchContent_Declare(enet
    URL      https://github.com/zpl-c/enet/archive/0f2cd89ece8d2c626d5aaef3a748ea888de388d8.tar.gz
    URL_HASH SHA256=0EF0E70C2EED367AFAB82CC92DB62DC81BAAD3A2CEEB185806460D8B358B2128
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(enet)

set(kr_enet_impl ${CMAKE_CURRENT_BINARY_DIR}/kr_enet/enet_impl.c)
file(CONFIGURE OUTPUT ${kr_enet_impl}
    CONTENT "#define ENET_IMPLEMENTATION\n#include <enet.h>\n")
add_library(kr_enet STATIC ${kr_enet_impl})
add_library(thirdparty::enet ALIAS kr_enet)
target_include_directories(kr_enet SYSTEM PUBLIC ${enet_SOURCE_DIR}/include)
if(WIN32)
    target_link_libraries(kr_enet PUBLIC ws2_32 winmm)
endif()

# GLFW: window, OpenGL context and input (module platform). Static, without docs/tests/examples/install.
# Pinned by the release archive's hash. BUILD_SHARED_LIBS is GLFW's own switch; it is only set in the
# cache when nobody chose it, so it does not override a user decision for the whole tree.
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries")
FetchContent_Declare(glfw
    URL      https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip
    URL_HASH SHA256=B5EC004B2712FD08E8861DC271428F048775200A2DF719CCF575143BA749A3E9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM)
FetchContent_MakeAvailable(glfw)
add_library(thirdparty::glfw ALIAS glfw)

# glad2: OpenGL 4.6 core loader (+ GL_KHR_debug). Generated once and vendored, because the generator
# needs Python + Jinja2 at build time; see third_party/glad/README.md.
set(kr_glad_dir ${PROJECT_SOURCE_DIR}/third_party/glad)
add_library(kr_glad STATIC ${kr_glad_dir}/src/gl.c)
add_library(thirdparty::glad ALIAS kr_glad)
target_include_directories(kr_glad SYSTEM PUBLIC ${kr_glad_dir}/include)

# stb (stb_image_write for the game's screenshots, stb_image for tests). stb has no release tags, so the
# archive is pinned to a commit and verified by hash. Each implementation is compiled once, in its own target
# without our warning flags.
FetchContent_Declare(stb
    URL      https://github.com/nothings/stb/archive/2c980bb59875b0d32144a71867fbdebb2f77cd20.tar.gz
    URL_HASH SHA256=9A955B1B49A4410088A2E0EE2A9C057C3C907D0C1D75454144CB980ACA0BA515
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(stb)

set(kr_stb_image_write_impl ${CMAKE_CURRENT_BINARY_DIR}/kr_stb_image_write/stb_image_write_impl.c)
file(CONFIGURE OUTPUT ${kr_stb_image_write_impl}
    CONTENT "#define STB_IMAGE_WRITE_IMPLEMENTATION\n#include <stb_image_write.h>\n")
add_library(kr_stb_image_write STATIC ${kr_stb_image_write_impl})
add_library(thirdparty::stb_image_write ALIAS kr_stb_image_write)
target_include_directories(kr_stb_image_write SYSTEM PUBLIC ${stb_SOURCE_DIR})

if(KR_BUILD_TESTS)
    set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
    set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
    set(CATCH_DEVELOPMENT_BUILD OFF CACHE BOOL "" FORCE)
    set(CATCH_BUILD_TESTING OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE
        SYSTEM)
    FetchContent_MakeAvailable(Catch2)

    # Provides catch_discover_tests().
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    include(Catch)

    # stb_image (tests only): decodes reference PNGs exported by KaM Remake.
    set(kr_stb_image_impl ${CMAKE_CURRENT_BINARY_DIR}/kr_stb_image/stb_image_impl.c)
    file(CONFIGURE OUTPUT ${kr_stb_image_impl}
        CONTENT "#define STB_IMAGE_IMPLEMENTATION\n#include <stb_image.h>\n")
    add_library(kr_stb_image STATIC ${kr_stb_image_impl})
    add_library(thirdparty::stb_image ALIAS kr_stb_image)
    target_include_directories(kr_stb_image SYSTEM PUBLIC ${stb_SOURCE_DIR})
endif()
