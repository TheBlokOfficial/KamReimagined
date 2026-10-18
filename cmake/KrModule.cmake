# kr_add_module(<name> DEPS <module>... [SOURCES <file>...])
#
# Every engine module is a static library `kr_<name>` with public headers under
# src/<name>/include/kr/<name>/. A module may link ONLY the modules listed in DEPS;
# the allowed dependency graph is documented in docs/architecture/overview.md.

function(kr_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        if(KR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
        if(KR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

function(kr_add_module name)
    cmake_parse_arguments(ARG "" "" "DEPS;SOURCES" ${ARGN})
    set(target kr_${name})

    add_library(${target} STATIC ${ARG_SOURCES})
    add_library(kr::${name} ALIAS ${target})
    target_include_directories(${target}
        PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    foreach(dep IN LISTS ARG_DEPS)
        target_link_libraries(${target} PUBLIC kr::${dep})
    endforeach()

    kr_set_warnings(${target})
endfunction()
