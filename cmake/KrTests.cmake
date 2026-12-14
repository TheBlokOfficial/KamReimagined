# kr_add_tests(<module> SOURCES <file>... [DEPS <module>...])
#
# Creates the Catch2 test executable `kr_<module>_tests` that links kr::<module> (plus any
# extra DEPS, which must stay within the allowed graph in docs/architecture/overview.md)
# and registers every TEST_CASE with CTest individually, with its Catch2 tags as CTest labels
# (`ctest -LE "slow|gpu"` skips the cases tagged [slow]).
# Convention: tests/<module>/<feature>_test.cpp.

function(kr_add_tests module)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPS" ${ARGN})
    set(target kr_${module}_tests)

    # The listener gives each test process a private temp directory (see the file's header comment).
    add_executable(${target} ${ARG_SOURCES} ${PROJECT_SOURCE_DIR}/tests/support/unique_temp_dir.cpp)
    target_link_libraries(${target} PRIVATE kr::${module} Catch2::Catch2WithMain)
    foreach(dep IN LISTS ARG_DEPS)
        target_link_libraries(${target} PRIVATE kr::${dep})
    endforeach()

    kr_set_warnings(${target})
    kr_copy_mingw_runtime(${target})
    catch_discover_tests(${target} TEST_PREFIX "${module}." ADD_TAGS_AS_LABELS)
endfunction()
