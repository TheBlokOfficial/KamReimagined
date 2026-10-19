#include <kr/data/mission_script.hpp>

#include <charconv>
#include <fstream>
#include <system_error>
#include <utility>

namespace kr::data {

    namespace {

        constexpr std::uint8_t kXorKey = 0xEF;

        bool isCommonPlainByte(std::uint8_t byte) noexcept {
            return byte == '\t' || byte == '\n' || byte == '\r' || byte == ' ' || byte == '!' ||
                   (byte >= '0' && byte <= '9');
        }

        // KaM Remake: "num / size < 0.20" with plain text usually at 30-50% such bytes.
        bool looksEncoded(std::span<const std::byte> bytes) noexcept {
            std::size_t common = 0;
            for (const std::byte byte : bytes) {
                common += isCommonPlainByte(std::to_integer<std::uint8_t>(byte)) ? 1 : 0;
            }
            return common * 5 < bytes.size();
        }

        // Decimal int32 with an optional sign; anything else (KaM Remake's TryStrToInt also takes hex,
        // which no mission uses) is not a number.
        std::optional<std::int32_t> parseInteger(std::string_view token) noexcept {
            if (token.size() > 1 && token.front() == '+') {
                token.remove_prefix(1);
            }
            std::int32_t value = 0;
            const auto [end, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
            if (ec != std::errc{} || end != token.data() + token.size()) {
                return std::nullopt;
            }
            return value;
        }

        // Reads parameters starting at `pos`, KaM Remake style: a parameter ends at a space or a '!', and a
        // '!' (the next command) ends the list.
        void readParams(std::string_view text, std::size_t& pos, MissionCommand& command) {
            while (command.params.size() < kMissionMaxParams && pos < text.size() && text[pos] != '!') {
                const std::size_t start = pos;
                while (pos < text.size() && text[pos] != ' ' && text[pos] != '!') {
                    ++pos;
                }
                const std::string_view token = text.substr(start, pos - start);
                const std::optional<std::int32_t> value = parseInteger(token);
                if (!value && command.params.empty()) {
                    command.text = std::string(token);
                }
                command.params.push_back(value);
                if (pos < text.size() && text[pos] == ' ') {
                    ++pos;
                }
            }
        }

        MissionReadResult failure(MissionError error, std::string message) {
            MissionReadResult result;
            result.error = error;
            result.message = std::move(message);
            return result;
        }

    }

    std::string_view toString(MissionError error) noexcept {
        switch (error) {
        case MissionError::None:
            return "none";
        case MissionError::CannotReadFile:
            return "cannot read file";
        case MissionError::EmptyFile:
            return "empty file";
        }
        return "unknown";
    }

    std::string decodeMissionText(std::span<const std::byte> fileBytes, bool& encoded) {
        encoded = looksEncoded(fileBytes);
        std::string text;
        text.reserve(fileBytes.size());
        for (const std::byte raw : fileBytes) {
            auto byte = std::to_integer<std::uint8_t>(raw);
            if (encoded) {
                byte = static_cast<std::uint8_t>(byte ^ kXorKey);
            }
            const char c = (byte == '\t' || byte == '\n' || byte == '\r') ? ' ' : static_cast<char>(byte);
            if (!text.empty() && c == text.back() && (c == ' ' || c == '!')) {
                continue;
            }
            text.push_back(c);
        }
        return text;
    }

    std::vector<MissionCommand> tokenizeMission(std::string_view text) {
        std::vector<MissionCommand> commands;
        std::size_t pos = 0;
        while (pos < text.size()) {
            if (text[pos] != '!') {
                ++pos; // text outside commands (comments, stray tokens) is skipped
                continue;
            }
            const std::size_t nameStart = pos + 1;
            pos = text.find(' ', nameStart);
            if (pos == std::string_view::npos) {
                pos = text.size();
            }
            MissionCommand command;
            command.name = std::string(text.substr(nameStart, pos - nameStart));
            if (pos < text.size()) {
                ++pos;
            }
            readParams(text, pos, command);
            if (!command.name.empty()) {
                commands.push_back(std::move(command));
            }
        }
        return commands;
    }

    MissionReadResult parseMission(std::span<const std::byte> fileBytes) {
        if (fileBytes.empty()) {
            return failure(MissionError::EmptyFile, "mission file is empty");
        }
        MissionReadResult result;
        const std::string text = decodeMissionText(fileBytes, result.script.encoded);
        result.script.commands = tokenizeMission(text);
        return result;
    }

    MissionReadResult readMission(const std::filesystem::path& path) {
        const MissionReadResult cannotRead =
            failure(MissionError::CannotReadFile, "cannot read " + path.string());
        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size > kMissionMaxFileBytes) {
            return cannotRead;
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return cannotRead;
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return cannotRead;
        }
        return parseMission(bytes);
    }

}
