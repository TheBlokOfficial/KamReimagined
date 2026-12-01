#include <kr/data/house_work_sounds.hpp>
#include <kr/data/json_fields.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::array<std::string_view, 5> kWorkNames{"work1", "work2", "work3", "work4", "work5"};
        constexpr std::uint8_t kMaxEffect = 73; // the last sounds.dat ordinal
        constexpr std::uint16_t kMaxGainPercent = 1000;

        bool readEntry(const JsonValue& value, HouseWorkSound& out, JsonError& error) {
            JsonValue steps;
            std::vector<JsonValue> items;
            if (!expectObject(value, "a house work sound", error) ||
                !checkKeys(value, {"work", "steps", "effect", "gainPercent"}, error) ||
                !readNameMember(value, "work", kWorkNames, out.work, error) ||
                !requireMember(value, "steps", steps, error) || !readArray(steps, "'steps'", items, error) ||
                !readIntegerMember(value, "effect", out.effect, error, std::uint8_t{1}, kMaxEffect) ||
                !readIntegerMember(value, "gainPercent", out.gainPercent, error, std::uint16_t{0},
                                   kMaxGainPercent)) {
                return false;
            }
            if (items.empty()) {
                error = steps.error("'steps' must not be empty");
                return false;
            }
            for (const JsonValue& item : items) {
                if (!readInteger(item, "a step", out.steps.emplace_back(), error)) {
                    return false;
                }
            }
            return true;
        }

        HouseWorkSoundsResult failure(JsonError error) {
            HouseWorkSoundsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    HouseWorkSoundsResult parseHouseWorkSounds(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue houses;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"comment", "houses", "beastNoises"}, error) ||
            !requireMember(root, "houses", houses, error) || !expectObject(houses, "'houses'", error)) {
            return failure(std::move(error));
        }
        HouseWorkSoundsResult result;
        for (const JsonMember& member : houses.members()) {
            std::vector<JsonValue> items;
            if (!readArray(member.value, "a house's sounds", items, error)) {
                return failure(std::move(error));
            }
            std::vector<HouseWorkSound> sounds;
            for (const JsonValue& item : items) {
                if (!readEntry(item, sounds.emplace_back(), error)) {
                    return failure(std::move(error));
                }
            }
            if (!result.table.houses.emplace(std::string(member.key), std::move(sounds)).second) {
                return failure(member.value.error("duplicate key " + inQuotes(member.key)));
            }
        }
        const JsonValue beastNoises = root.find("beastNoises");
        if (!beastNoises.valid()) {
            return result;
        }
        if (!expectObject(beastNoises, "'beastNoises'", error)) {
            return failure(std::move(error));
        }
        for (const JsonMember& member : beastNoises.members()) {
            std::vector<JsonValue> items;
            if (!readArray(member.value, "a house's beast noises", items, error)) {
                return failure(std::move(error));
            }
            if (items.empty()) {
                return failure(member.value.error("a house's beast noises must not be empty"));
            }
            std::vector<std::uint8_t> effects;
            for (const JsonValue& item : items) {
                if (!readInteger(item, "an effect", effects.emplace_back(), error, std::uint8_t{1},
                                 kMaxEffect)) {
                    return failure(std::move(error));
                }
            }
            if (!result.table.beastNoises.emplace(std::string(member.key), std::move(effects)).second) {
                return failure(member.value.error("duplicate key " + inQuotes(member.key)));
            }
        }
        return result;
    }

    HouseWorkSoundsResult readHouseWorkSounds(const std::filesystem::path& path) {
        HouseWorkSoundsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseHouseWorkSounds(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
