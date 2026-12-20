#include <kr/asset_import/input_files.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/json.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <system_error>

namespace kr::asset_import {

    namespace {

        namespace jf = data::json_fields;

        constexpr std::array<std::string_view, 29> kFixedInputs{
            "data/gfx/pal0.bbm",           "data/defines/mapelem.dat",
            "data/defines/houses.dat",     "data/defines/unit.dat",
            "data/defines/tiles.json",     "data/Sprites/Tileset.rxx",
            "data/Sprites/Trees_a.rxx",    "data/Sprites/Units_a.rxx",
            "data/Sprites/Houses_a.rxx",   "data/Sprites/GUI_a.rxx",
            "data/Sprites/GUIMain.rxx",    "data/locales.txt",
            "data/gfx/fonts/outline.fntx", "data/gfx/fonts/grey.fntx",
            "data/gfx/fonts/metal.fntx",   "data/gfx/fonts/game.fntx",
            "data/gfx/fonts/mini.fntx",    "data/gfx/fonts/antiqua.fntx",
            "data/gfx/fonts/arial.fntx",   "data/sfx/sounds.dat",
            "Sounds/UI/ButtonClick.wav",   "Sounds/Misc/Victory.wav",
            "Sounds/Misc/Defeat.wav",      "Sounds/Buildings/MarketPlace/Trade.wav",
            "Sounds/Chat/ChatOpen.wav",    "Sounds/Chat/ChatClose.wav",
            "Sounds/Chat/ChatArrive.wav",  "Sounds/Chat/ChatTeam.wav",
            "Sounds/Chat/ChatSystem.wav",
        };

        struct Measure {
            std::uint32_t size = 0;
            std::uint64_t hash = 0;
        };

        // False when the file cannot be read (or is over 4 GiB, far beyond any input).
        bool measure(const std::filesystem::path& file, Measure& out) {
            std::ifstream stream(file, std::ios::binary);
            if (!stream) {
                return false;
            }
            core::StateHasher hasher;
            std::uint64_t size = 0;
            std::array<char, 1U << 16U> buffer{};
            while (stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) ||
                   stream.gcount() > 0) {
                const auto count = static_cast<std::size_t>(stream.gcount());
                hasher.addBytes({reinterpret_cast<const std::byte*>(buffer.data()), count});
                size += count;
            }
            if (stream.bad() || size > UINT32_MAX) {
                return false;
            }
            out = {static_cast<std::uint32_t>(size), hasher.value()};
            return true;
        }

        std::string toHex(std::uint64_t value) {
            constexpr std::string_view kDigits = "0123456789abcdef";
            std::string text(16, '0');
            for (std::size_t i = 0; i < text.size(); ++i) {
                text[text.size() - 1 - i] = kDigits[(value >> (4U * i)) & 0xFU];
            }
            return text;
        }

        bool fromHex(std::string_view text, std::uint64_t& value) {
            const auto result = std::from_chars(text.data(), text.data() + text.size(), value, 16);
            return text.size() == 16 && result.ec == std::errc{} && result.ptr == text.data() + text.size();
        }

    }

    std::vector<std::string> listInputFiles(const std::filesystem::path& kamDir) {
        std::vector<std::string> paths(kFixedInputs.begin(), kFixedInputs.end());
        // Which languages exist is part of the install, so the texts are listed from it.
        std::vector<std::string> texts;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(kamDir / "data" / "text", error)) {
            if (entry.path().extension() == ".libx") {
                texts.push_back("data/text/" + entry.path().filename().generic_string());
            }
        }
        std::ranges::sort(texts);
        paths.insert(paths.end(), texts.begin(), texts.end());
        return paths;
    }

    std::string recordInputFiles(const std::filesystem::path& kamDir, std::string& text) {
        text.clear();
        data::JsonWriter writer;
        writer.beginObject();
        writer.addInt("format", 1);
        writer.beginArray("files");
        for (const std::string& path : listInputFiles(kamDir)) {
            Measure measured;
            if (!measure(kamDir / path, measured)) {
                return path + ": cannot read the file";
            }
            writer.beginObject();
            writer.addString("path", path);
            writer.addInt("size", measured.size);
            writer.addString("hash", toHex(measured.hash));
            writer.endObject();
        }
        writer.endArray();
        writer.endObject();
        text = writer.finish();
        return {};
    }

    std::string checkInputFiles(const std::filesystem::path& kamDir, std::string_view record) {
        const data::JsonParseResult parsed = data::parseJson(record);
        if (!parsed.ok()) {
            return "input_files.json: " + parsed.error.toString();
        }
        const data::JsonValue root = parsed.document.root();
        data::JsonError error;
        std::uint32_t format = 0;
        data::JsonValue files;
        std::vector<data::JsonValue> elements;
        if (!jf::expectObject(root, "the input record", error) ||
            !jf::checkKeys(root, {"format", "files"}, error) ||
            !jf::readIntegerMember(root, "format", format, error, 1U, 1U) ||
            !jf::requireMember(root, "files", files, error) ||
            !jf::readArray(files, "'files'", elements, error)) {
            return "input_files.json: " + error.toString();
        }
        for (const data::JsonValue& element : elements) {
            std::string_view path;
            std::string_view hashText;
            std::uint32_t size = 0;
            std::uint64_t hash = 0;
            if (!jf::expectObject(element, "a file", error) ||
                !jf::checkKeys(element, {"path", "size", "hash"}, error) ||
                !jf::readStringMember(element, "path", path, error) ||
                !jf::readIntegerMember(element, "size", size, error) ||
                !jf::readStringMember(element, "hash", hashText, error)) {
                return "input_files.json: " + error.toString();
            }
            if (!fromHex(hashText, hash)) {
                return "input_files.json: " + std::string(path) + ": 'hash' is not 16 hex digits";
            }
            Measure measured;
            if (!measure(kamDir / std::string(path), measured)) {
                return std::string(path) +
                       ": missing or unreadable in the Remake install (a different version "
                       "than the importer expects)";
            }
            if (measured.size != size || measured.hash != hash) {
                return std::string(path) + ": differs from the expected Remake r16397 file (" +
                       std::to_string(measured.size) + " bytes, expected " + std::to_string(size) +
                       "; the install is a different version)";
            }
        }
        return {};
    }

}
