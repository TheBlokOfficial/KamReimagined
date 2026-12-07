#include <kr/platform/log_file.hpp>

#include <cstdio>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#endif

namespace kr::platform {

    void redirectStderrWithoutConsole(const std::filesystem::path& path) {
#ifdef _WIN32
        if (GetConsoleWindow() != nullptr) {
            return;
        }
        if (_wfreopen(path.c_str(), L"w", stderr) == nullptr) {
            return;
        }
        // Code that asks Windows for the standard handle (the crash handler) must see the file too.
        SetStdHandle(STD_ERROR_HANDLE, reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stderr))));
        std::setvbuf(stderr, nullptr, _IONBF, 0);
#else
        (void)path;
#endif
    }

}
