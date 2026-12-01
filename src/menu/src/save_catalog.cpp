#include <kr/menu/save_catalog.hpp>

#include <algorithm>
#include <cstdio>
#include <system_error>

namespace kr::menu {

    namespace {

        // string() throws on a name the narrow code page cannot hold (MinGW); the name is UTF-8 anyway.
        std::string stemUtf8(const std::filesystem::path& path) {
            const auto stem = path.stem().u8string();
            return {stem.begin(), stem.end()};
        }

    }

    std::vector<SaveEntry> SaveCatalog::scan(const std::filesystem::path& dir,
                                             std::optional<std::uint64_t> fingerprint) {
        std::vector<SaveEntry> entries;
        std::error_code error;
        for (std::filesystem::directory_iterator it(dir, error), end; !error && it != end;
             it.increment(error)) {
            const std::filesystem::path& path = it->path();
            if (path.extension() != ".krsave" || !it->is_regular_file(error)) {
                continue;
            }
            const content::SaveHeaderResult read = content::readSaveHeader(path, fingerprint.value_or(0));
            entries.push_back({path, stemUtf8(path),
                               fingerprint ? read.status : content::SaveStatus::Incompatible, read.header});
        }
        // The directory order is the file system's; the name is unique, so the order is fixed.
        std::ranges::sort(entries, [](const SaveEntry& a, const SaveEntry& b) { return a.name < b.name; });
        return entries;
    }

    std::string SaveCatalog::gameTime(std::uint32_t ticks) {
        constexpr std::uint32_t kTicksPerSecond = 10;
        const std::uint32_t seconds = ticks / kTicksPerSecond;
        char buffer[24];
        std::snprintf(buffer, sizeof buffer, "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
        return buffer;
    }

    // Remake's $FF7070FF as a text colour tag (BBGGRR).
    std::string SaveCatalog::markInvalid(const std::string& text) {
        return "[$7070FF]" + text + "[]";
    }

}
