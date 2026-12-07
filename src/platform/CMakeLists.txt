kr_add_module(platform
        DEPS core
        SOURCES
        src/crash_handler.cpp
        src/input.cpp
        src/install_dir.cpp
        src/log_file.cpp
        src/recycle.cpp
        src/window.cpp)

# glad is PUBLIC: kr/platform/gl.hpp exposes the GL API to the modules above (render).
# GLFW stays PRIVATE: the public headers never mention it.
target_link_libraries(kr_platform
        PUBLIC thirdparty::glad
        PRIVATE thirdparty::glfw)
# glad provides the GL declarations; GLFW must not pull in the system <GL/gl.h>.
target_compile_definitions(kr_platform PRIVATE GLFW_INCLUDE_NONE)
# SHFileOperationW (recycle bin) lives in shell32; window placement and DWM attributes in user32 and dwmapi.
if(WIN32)
    target_link_libraries(kr_platform PRIVATE shell32 user32 dwmapi)
endif()
