# Module boundary guard: a UI module knows only data models and never includes sim headers (`ui`: ADR-0010 point 1, `menu`: ADR-0024).
# CMake links module dependencies as PUBLIC, so kr/sim/ is reachable through `render` and the compiler would not
# object. Run as: cmake -DMODULE_DIR=<src/ui or src/menu> -P no_sim_include.cmake

if(NOT MODULE_DIR OR NOT IS_DIRECTORY "${MODULE_DIR}")
    message(FATAL_ERROR "MODULE_DIR must point at a module directory (got '${MODULE_DIR}')")
endif()

file(GLOB_RECURSE sources "${MODULE_DIR}/*.hpp" "${MODULE_DIR}/*.cpp" "${MODULE_DIR}/*.h" "${MODULE_DIR}/*.inl")
list(LENGTH sources count)
if(count EQUAL 0)
    message(FATAL_ERROR "no sources found under ${MODULE_DIR}; the guard would pass vacuously")
endif()

set(violations "")
foreach(source IN LISTS sources)
    file(STRINGS "${source}" hits REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"][ \t]*kr/sim/")
    foreach(hit IN LISTS hits)
        string(APPEND violations "\n  ${source}: ${hit}")
    endforeach()
endforeach()

if(violations)
    message(FATAL_ERROR "${MODULE_DIR} must not include kr/sim/:${violations}")
endif()
message(STATUS "${MODULE_DIR} is free of kr/sim/ includes (${count} files checked)")
