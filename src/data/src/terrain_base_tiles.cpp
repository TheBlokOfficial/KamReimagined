#include <kr/data/terrain_base_tiles.hpp>

#include <charconv>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <utility>

namespace kr::data {

    namespace {

        // Kind numbers are stored in a byte on every vertex.
        constexpr std::int64_t kMaxKind = std::numeric_limits<std::uint8_t>::max();

        bool isSpace(char c) noexcept {
            return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
        }

        // Splits off the next whitespace-separated token; returns an empty view at the end of the line.
        std::string_view nextToken(std::string_view& rest) noexcept {
            std::size_t begin = 0;
            while (begin < rest.size() && isSpace(rest[begin])) {
                ++begin;
            }
            std::size_t end = begin;
            while (end < rest.size() && !isSpace(rest[end])) {
                ++end;
            }
            const std::string_view token = rest.substr(begin, end - begin);
            rest.remove_prefix(end);
            return token;
        }

        std::optional<std::int64_t> parseInteger(std::string_view token) noexcept {
            std::int64_t value = 0;
            const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
            if (error != std::errc{} || end != token.data() + token.size()) {
                return std::nullopt;
            }
            return value;
        }

        struct Entry {
            std::int64_t kind = 0;
            std::int64_t tileId = 0;
            std::int64_t order = 0;
        };

        // Parses one comment-stripped, non-empty line; returns an error message (without the line prefix) on
        // failure.
        std::string parseEntry(std::string_view line, Entry& entry) {
            static constexpr const char* kNames[] = {"kind number", "base tile id", "order"};
            std::int64_t* const fields[] = {&entry.kind, &entry.tileId, &entry.order};
            for (std::size_t i = 0; i < 3; ++i) {
                const std::string_view token = nextToken(line);
                if (token.empty()) {
                    return std::string("missing ") + kNames[i];
                }
                const auto value = parseInteger(token);
                if (!value) {
                    return std::string(kNames[i]) + " is not an integer: '" + std::string(token) + "'";
                }
                *fields[i] = *value;
            }
            if (const std::string_view extra = nextToken(line); !extra.empty()) {
                return "unexpected text '" + std::string(extra) + "' after the order";
            }
            if (entry.kind < 0 || entry.kind > kMaxKind) {
                return "kind number " + std::to_string(entry.kind) + " is outside 0.." +
                       std::to_string(kMaxKind);
            }
            if (entry.tileId < 0 || entry.tileId > std::numeric_limits<std::uint16_t>::max()) {
                return "base tile id " + std::to_string(entry.tileId) + " is outside 0..65535";
            }
            if (entry.order < std::numeric_limits<std::int16_t>::min() ||
                entry.order > std::numeric_limits<std::int16_t>::max()) {
                return "order " + std::to_string(entry.order) + " is outside the 16-bit signed range";
            }
            return {};
        }

        TerrainBaseTilesResult failure(std::size_t lineNumber, const std::string& message) {
            TerrainBaseTilesResult result;
            result.error = "line " + std::to_string(lineNumber) + ": " + message;
            return result;
        }

    }

    TerrainBaseTilesResult parseTerrainBaseTiles(std::string_view text) {
        std::vector<std::optional<TerrainBaseTile>> byKind;
        std::vector<std::size_t> definedOnLine;
        std::size_t lineNumber = 0;
        while (!text.empty()) {
            ++lineNumber;
            const std::size_t newline = text.find('\n');
            std::string_view line = text.substr(0, newline);
            text.remove_prefix(newline == std::string_view::npos ? text.size() : newline + 1);

            if (const std::size_t hash = line.find('#'); hash != std::string_view::npos) {
                line = line.substr(0, hash);
            }
            std::string_view probe = line;
            if (nextToken(probe).empty()) {
                continue;
            }

            Entry entry;
            if (std::string message = parseEntry(line, entry); !message.empty()) {
                return failure(lineNumber, message);
            }
            const auto kind = static_cast<std::size_t>(entry.kind);
            if (kind >= byKind.size()) {
                byKind.resize(kind + 1);
                definedOnLine.resize(kind + 1, 0);
            }
            if (byKind[kind]) {
                return failure(lineNumber, "kind " + std::to_string(kind) + " is already defined on line " +
                                               std::to_string(definedOnLine[kind]));
            }
            byKind[kind] = TerrainBaseTile{static_cast<std::uint16_t>(entry.tileId),
                                           static_cast<std::int16_t>(entry.order)};
            definedOnLine[kind] = lineNumber;
        }

        TerrainBaseTilesResult result;
        if (byKind.empty()) {
            result.error = "no terrain kinds defined";
            return result;
        }
        result.kinds.reserve(byKind.size());
        for (std::size_t kind = 0; kind < byKind.size(); ++kind) {
            if (!byKind[kind]) {
                result.kinds.clear();
                result.error = "kind " + std::to_string(kind) + " is missing (kinds must cover 0.." +
                               std::to_string(byKind.size() - 1) + " without gaps)";
                return result;
            }
            result.kinds.push_back(*byKind[kind]);
        }
        return result;
    }

    TerrainBaseTilesResult readTerrainBaseTiles(const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            TerrainBaseTilesResult result;
            result.error = "cannot read '" + path.string() + "'";
            return result;
        }
        const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        TerrainBaseTilesResult result = parseTerrainBaseTiles(text);
        if (!result.ok()) {
            result.error = path.string() + ": " + result.error;
        }
        return result;
    }

}
