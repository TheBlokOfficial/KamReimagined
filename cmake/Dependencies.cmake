# Third-party dependencies (ADR-0001): fetched with FetchContent, pinned to release tags,
# built from source together with the game.
#
# Our warning flags are applied per target by kr_set_warnings() and never globally, so
# third-party code is built with its own flags. SYSTEM include directories keep warnings
# from third-party headers out of our translation units.

include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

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
endif()
