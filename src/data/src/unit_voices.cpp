#include <kr/data/json_fields.hpp>
#include <kr/data/unit_voices.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readNameMap(const JsonValue& value, std::string_view what,
                         std::map<std::string, std::string, std::less<>>& out, JsonError& error) {
            if (!expectObject(value, what, error)) {
                return false;
            }
            for (const JsonMember& member : value.members()) {
                std::string_view folder;
                if (!readString(member.value, "a speech folder", folder, error)) {
                    return false;
                }
                if (!out.emplace(std::string(member.key), std::string(folder)).second) {
                    error = member.value.error("duplicate key " + inQuotes(member.key));
                    return false;
                }
            }
            return true;
        }

        bool readCitizens(const JsonValue& value, UnitVoiceTable& table, JsonError& error) {
            if (!expectObject(value, "'citizens'", error)) {
                return false;
            }
            for (const JsonMember& member : value.members()) {
                CitizenVoice voice;
                JsonValue voiceValue;
                std::string_view name;
                if (!expectObject(member.value, "a citizen voice", error) ||
                    !checkKeys(member.value, {"voice", "select", "death"}, error) ||
                    !requireMember(member.value, "voice", voiceValue, error) ||
                    !readString(voiceValue, "'voice'", name, error) ||
                    !readIntegerMember(member.value, "select", voice.select, error) ||
                    !readIntegerMember(member.value, "death", voice.death, error)) {
                    return false;
                }
                if (!table.folders.contains(name)) {
                    error =
                        voiceValue.error("'voice' names '" + std::string(name) + "', which has no folder");
                    return false;
                }
                voice.voice = std::string(name);
                if (!table.citizens.emplace(std::string(member.key), std::move(voice)).second) {
                    error = member.value.error("duplicate key " + inQuotes(member.key));
                    return false;
                }
            }
            return true;
        }

        UnitVoicesResult failure(JsonError error) {
            UnitVoicesResult result;
            result.error = std::move(error);
            return result;
        }

    }

    UnitVoicesResult parseUnitVoices(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue folders;
        JsonValue backups;
        JsonValue citizens;
        UnitVoicesResult result;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"comment", "folders", "backups", "citizens"}, error) ||
            !requireMember(root, "folders", folders, error) ||
            !requireMember(root, "backups", backups, error) ||
            !requireMember(root, "citizens", citizens, error) ||
            !readNameMap(folders, "'folders'", result.table.folders, error) ||
            !readNameMap(backups, "'backups'", result.table.backups, error) ||
            !readCitizens(citizens, result.table, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    UnitVoicesResult readUnitVoices(const std::filesystem::path& path) {
        UnitVoicesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseUnitVoices(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
