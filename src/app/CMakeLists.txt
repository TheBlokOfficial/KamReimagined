add_executable(kam_reimagined src/main.cpp)
target_link_libraries(kam_reimagined PRIVATE kr::game)
kr_set_warnings(kam_reimagined)

# Ship the MinGW thread runtime next to the executable so the game runs outside CLion.
if (MINGW)
    get_filename_component(KR_MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(KR_WINPTHREAD_DLL "${KR_MINGW_BIN}/libwinpthread-1.dll")
    if (EXISTS "${KR_WINPTHREAD_DLL}")
        add_custom_command(TARGET kam_reimagined POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KR_WINPTHREAD_DLL}" "$<TARGET_FILE_DIR:kam_reimagined>")
    endif ()
endif ()
