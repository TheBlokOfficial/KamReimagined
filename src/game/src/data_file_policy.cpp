#include <kr/game/data_file_policy.hpp>

#include <system_error>

namespace kr::game {

    DataFileState classifyDataFile(const std::filesystem::path& path, bool parsedOk) {
        if (parsedOk) {
            return DataFileState::Loaded;
        }
        // The readers report "absent" and "broken" alike, so ask the file system. An error while asking
        // (e.g. no access) is not proof of absence.
        std::error_code ec;
        const bool absent = !std::filesystem::exists(path, ec) && !ec;
        return absent ? DataFileState::Missing : DataFileState::Invalid;
    }

}
