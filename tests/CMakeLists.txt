# Unit tests (Catch2 v3). Layout: tests/<module>/<feature>_test.cpp.
# One executable per module; adding a test file = add it to the module's SOURCES list.
# Add a new module with: kr_add_tests(<module> SOURCES <module>/<feature>_test.cpp ...)

kr_add_tests(core
    SOURCES
        core/version_test.cpp
        core/fixed_test.cpp
        core/random_test.cpp
        core/state_hasher_test.cpp
        core/binary_stream_test.cpp)
