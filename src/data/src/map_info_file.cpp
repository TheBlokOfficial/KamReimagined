#include <kr/data/map_info_file.hpp>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <vector>

namespace kr::data {

    namespace {

        bool sameText(std::string_view a, std::string_view b) {
            return std::ranges::equal(a, b, [](char x, char y) {
                const auto lower = [](char c) {
                    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
                };
                return lower(x) == lower(y);
            });
        }

        int parseId(std::string_view text) {
            int id = -1;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
            return error == std::errc{} && id >= 0 ? id : -1;
        }

    }

    MapInfoFile parseMapInfo(std::string_view utf8) {
        if (utf8.starts_with("\xEF\xBB\xBF")) {
            utf8.remove_prefix(3);
        }
        std::vector<std::string_view> lines;
        while (!utf8.empty()) {
            const std::size_t end = utf8.find_first_of("\r\n");
            lines.push_back(utf8.substr(0, end));
            utf8.remove_prefix(end == std::string_view::npos ? utf8.size() : end);
            if (utf8.starts_with("\r\n")) {
                utf8.remove_prefix(2);
            } else if (!utf8.empty()) {
                utf8.remove_prefix(1);
            }
        }
        MapInfoFile info;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const std::string_view key = lines[i];
            const auto is = [&key](std::string_view name) { return sameText(key, name); };
            if (is("PlayableAsSP")) {
                info.playableAsSp = true;
            } else if (is("SetSpecial")) {
                info.special = true;
            } else if (is("SetCoop")) {
                info.coop = true;
                info.blockTeamSelection = true;
                info.blockFullMapPreview = true;
            } else if (is("BlockColorSelection")) {
                info.blockColorSelection = true;
            } else if (is("BlockTeamSelection")) {
                info.blockTeamSelection = true;
            } else if (is("BlockFullMapPreview")) {
                info.blockFullMapPreview = true;
            }
            // The keywords with a value line; the value is the very next line, however empty.
            const bool hasValue = is("SmallDesc") || is("BigDesc") || is("SmallDescLIBX") ||
                                  is("BigDescLIBX") || is("Author") || is("Version");
            if (!hasValue || i + 1 >= lines.size()) {
                continue;
            }
            const std::string value(lines[++i]);
            if (is("SmallDesc")) {
                info.smallDesc = value;
                info.smallDescLibx = -1;
            } else if (is("SmallDescLIBX")) {
                info.smallDescLibx = parseId(value);
                info.smallDesc.clear();
            } else if (is("BigDesc")) {
                info.bigDesc = value;
                info.bigDescLibx = -1;
            } else if (is("BigDescLIBX")) {
                info.bigDescLibx = parseId(value);
                info.bigDesc.clear();
            } else if (is("Author")) {
                info.author = value;
            } else {
                info.version = value;
            }
        }
        return info;
    }

    std::optional<MapInfoFile> readMapInfo(const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            return std::nullopt;
        }
        const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return parseMapInfo(bytes);
    }

}
