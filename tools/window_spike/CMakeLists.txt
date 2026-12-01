# Throwaway spike: a bare GLFW window with the game's hints, to compare the maximise animation. Off by default.
option(KR_BUILD_WINDOW_SPIKE "Build tools/window_spike (bare GLFW window)" OFF)
if(KR_BUILD_WINDOW_SPIKE)
    add_executable(window_spike main.cpp)
    kr_set_warnings(window_spike)
    target_compile_definitions(window_spike PRIVATE GLFW_INCLUDE_NONE)
    target_link_libraries(window_spike PRIVATE thirdparty::glfw thirdparty::glad)
endif()
