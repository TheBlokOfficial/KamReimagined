#include <kr/platform/recycle.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// clang-format off: shellapi.h needs windows.h before it
#include <windows.h>
#include <shellapi.h>
// clang-format on

#include <string>
#endif

namespace kr::platform {

    bool moveToRecycleBin(const std::filesystem::path& path) {
#ifdef _WIN32
        std::error_code error;
        std::filesystem::path absolute = std::filesystem::absolute(path, error);
        if (error || path.empty()) {
            return false; // a relative path would be deleted for good, without undo
        }
        // pFrom is a list of paths ended by an empty one: the string's own terminator plus one more.
        std::wstring from = absolute.make_preferred().wstring();
        from.push_back(L'\0');

        SHFILEOPSTRUCTW operation{};
        operation.wFunc = FO_DELETE;
        operation.pFrom = from.c_str();
        operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
        return SHFileOperationW(&operation) == 0 && operation.fAnyOperationsAborted == FALSE;
#else
        static_cast<void>(path);
        return false;
#endif
    }

    bool isLink(const std::filesystem::path& path) {
#ifdef _WIN32
        WIN32_FIND_DATAW found{};
        const HANDLE search = FindFirstFileW(path.c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) {
            return false;
        }
        FindClose(search);
        // Other reparse points, such as a cloud drive's placeholders, keep their contents where they are.
        return (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
               IsReparseTagNameSurrogate(found.dwReserved0);
#else
        std::error_code error;
        return std::filesystem::is_symlink(path, error);
#endif
    }

}
