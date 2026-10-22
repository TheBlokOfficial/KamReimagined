# kr_copy_mingw_runtime(<target>)
#
# Puts the MinGW thread runtime (libwinpthread-1.dll) next to the executable <target>, so it starts
# without the compiler's bin directory in PATH (the game, and the test executables that CTest and
# catch_discover_tests launch). Does nothing outside MinGW.
#
# The copy is a target of its own that <target> depends on, not a POST_BUILD step of <target>:
# executables of one directory share the DLL, so a per-executable copy could rewrite it while a
# sibling is being launched (catch_discover_tests runs each test executable right after linking).
# The dependency also guarantees the DLL is in place before that discovery run.

function(kr_copy_mingw_runtime target)
    if (NOT MINGW)
        return()
    endif ()
    get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(dll "${mingw_bin}/libwinpthread-1.dll")
    if (NOT EXISTS "${dll}")
        return()
    endif ()

    file(RELATIVE_PATH dir_id "${PROJECT_BINARY_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
    string(MAKE_C_IDENTIFIER "kr_mingw_runtime_${dir_id}" copy_target)
    if (NOT TARGET ${copy_target})
        set(copy_output "${CMAKE_CURRENT_BINARY_DIR}/libwinpthread-1.dll")
        add_custom_command(OUTPUT "${copy_output}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dll}" "${copy_output}"
                DEPENDS "${dll}"
                COMMENT "Copying libwinpthread-1.dll")
        add_custom_target(${copy_target} DEPENDS "${copy_output}")
    endif ()
    add_dependencies(${target} ${copy_target})
endfunction()
