# Module boundary guard (ADR-0030): a controller reads the world only through sim::PlayerView, so nothing under
# src/ai includes kr/sim/world.hpp. CMake links module dependencies as PUBLIC and `ai` depends on `sim`, so the
# compiler would not object. Other sim headers (player_view.hpp, command.hpp, unit.hpp) stay allowed.
# Run as: cmake -DMODULE_DIR=<src/ai> -P no_world_include.cmake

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
    file(STRINGS "${source}" hits REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"][ \t]*kr/sim/world\\.hpp[ \t]*[>\"]")
    foreach(hit IN LISTS hits)
        string(APPEND violations "\n  ${source}: ${hit}")
    endforeach()
endforeach()

if(violations)
    message(FATAL_ERROR "${MODULE_DIR} must not include kr/sim/world.hpp:${violations}")
endif()
message(STATUS "${MODULE_DIR} is free of kr/sim/world.hpp includes (${count} files checked)")
