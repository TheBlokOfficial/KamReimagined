#include <kr/platform/install_dir.hpp>

#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace kr::platform {

    std::filesystem::path installDir() {
#ifdef _WIN32
        // The buffer grows until the path fits: a long path is truncated, not reported as an error.
        std::wstring buffer(MAX_PATH, L'\0');
        for (;;) {
            const DWORD length =
                GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (length == 0) {
                return {};
            }
            if (length < buffer.size()) {
                buffer.resize(length);
                return std::filesystem::path(buffer).parent_path();
            }
            buffer.resize(buffer.size() * 2);
        }
#else
        std::error_code error;
        const auto exe = std::filesystem::read_symlink("/proc/self/exe", error);
        return error ? std::filesystem::path() : exe.parent_path();
#endif
    }

}
