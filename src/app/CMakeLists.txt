add_executable(kam_reimagined src/main.cpp)
target_link_libraries(kam_reimagined PRIVATE kr::core)
kr_set_warnings(kam_reimagined)
