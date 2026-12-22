# Build identity: the version from project() plus the short git commit and a dirty flag, written to headers in the
# build directory: the numbers in one, the label with the commit in another. configure_file rewrites them only when the
# content changes, so an unchanged configure rebuilds nothing. The commit is read at configure time; a change of HEAD
# re-runs configure, a plain edit of the tree does not.
#
# kr_stamp_version(<target>) gives a shipped executable kr::core::versionLabel() with this label. It is a source of the
# executable rather than of kr_core, which every program links: a new commit would relink all of them.
set(KR_GIT_COMMIT "unknown")
set(KR_GIT_DIRTY "false")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE git_commit OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE git_result ERROR_QUIET)
    if(git_result EQUAL 0 AND git_commit MATCHES "^[0-9a-f]+$")
        set(KR_GIT_COMMIT "${git_commit}")
        execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
                WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
                OUTPUT_VARIABLE git_status OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE git_status_result ERROR_QUIET)
        if(git_status_result EQUAL 0 AND NOT git_status STREQUAL "")
            set(KR_GIT_DIRTY "true")
        endif()
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --git-path HEAD
                WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
                OUTPUT_VARIABLE git_head_file OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(git_head_file)
            cmake_path(ABSOLUTE_PATH git_head_file BASE_DIRECTORY "${PROJECT_SOURCE_DIR}")
            set_property(DIRECTORY "${PROJECT_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${git_head_file}")
        endif()
    endif()
endif()
set(KR_VERSION_LABEL "v${PROJECT_VERSION} (${KR_GIT_COMMIT}")
if(KR_GIT_DIRTY)
    string(APPEND KR_VERSION_LABEL "-dirty")
endif()
string(APPEND KR_VERSION_LABEL ")")
configure_file("${PROJECT_SOURCE_DIR}/src/core/build_info.hpp.in"
        "${CMAKE_BINARY_DIR}/generated/core/kr/core/build_info.hpp" @ONLY)
configure_file("${PROJECT_SOURCE_DIR}/src/core/build_label.hpp.in"
        "${CMAKE_BINARY_DIR}/generated/label/kr/core/build_label.hpp" @ONLY)

function(kr_stamp_version target)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/src/core/stamp/version_label.cpp")
    target_include_directories(${target} PRIVATE "${CMAKE_BINARY_DIR}/generated/label")
endfunction()
