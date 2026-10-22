# Module boundary guard (ADR-0010 point 1): `ui` knows only data models and never includes sim headers.
# CMake links module dependencies as PUBLIC, so kr/sim/ is reachable through `render` and the compiler would not
# object. Run as: cmake -DUI_DIR=<src/ui> -P no_sim_include.cmake

if(NOT UI_DIR OR NOT IS_DIRECTORY "${UI_DIR}")
    message(FATAL_ERROR "UI_DIR must point at src/ui (got '${UI_DIR}')")
endif()

file(GLOB_RECURSE sources "${UI_DIR}/*.hpp" "${UI_DIR}/*.cpp" "${UI_DIR}/*.h" "${UI_DIR}/*.inl")
list(LENGTH sources count)
if(count EQUAL 0)
    message(FATAL_ERROR "no sources found under ${UI_DIR}; the guard would pass vacuously")
endif()

set(violations "")
foreach(source IN LISTS sources)
    file(STRINGS "${source}" hits REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"][ \t]*kr/sim/")
    foreach(hit IN LISTS hits)
        string(APPEND violations "\n  ${source}: ${hit}")
    endforeach()
endforeach()

if(violations)
    message(FATAL_ERROR "src/ui must not include kr/sim/:${violations}")
endif()
message(STATUS "src/ui is free of kr/sim/ includes (${count} files checked)")
