// What every test executable needs before its tests run, in place of the shipped programs' own parts.
//
// The data directory macros of the tests are relative to the directory of the test executable, so that their compile
// commands are the same in every checkout and the compiler cache serves all of them. The process therefore moves to
// that directory before any static initialiser, one of which already reads such a path to register test cases.

#include <kr/core/version.hpp>

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>

    #include <filesystem>
    #include <string>
    #include <system_error>
#endif

namespace kr::core {

    // The commit is left out on purpose: a test that read it would have to be relinked after every commit.
    const char* versionLabel() noexcept {
        return "test build";
    }

}

#ifdef _WIN32
namespace {

    struct RunBesideExecutable {
        RunBesideExecutable() {
            std::wstring path(32768, L'\0');
            const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (length > 0 && length < path.size()) {
                path.resize(length);
                std::error_code ignored; // the tests that need data then fail on their own, naming the path
                std::filesystem::current_path(std::filesystem::path(path).parent_path(), ignored);
            }
        }
    };

    // The priority runs this before every initialiser that has none.
    __attribute__((init_priority(200))) RunBesideExecutable runBesideExecutable;

}
#endif
