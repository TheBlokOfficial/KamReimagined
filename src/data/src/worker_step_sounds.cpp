#include <kr/data/json_fields.hpp>
#include <kr/data/worker_step_sounds.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::array<std::string_view, 3> kAnimNames{"work", "work1", "work2"};
        constexpr std::array<UnitAction, 3> kAnims{UnitAction::Work, UnitAction::Work1, UnitAction::Work2};
        constexpr std::array<std::string_view, kUnitDirectionCount> kDirectionNames{"n", "ne", "e", "se",
                                                                                    "s", "sw", "w", "nw"};
        constexpr std::uint8_t kMaxEffect = 73; // the last sounds.dat ordinal
        constexpr std::uint16_t kMaxGainPercent = 1000;

        bool readDirections(const JsonValue& entry, std::uint8_t& out, JsonError& error) {
            const JsonValue value = entry.find("directions");
            if (!value.valid()) {
                return true;
            }
            std::vector<JsonValue> items;
            if (!readArray(value, "'directions'", items, error)) {
                return false;
            }
            if (items.empty()) {
                error = value.error("'directions' must not be empty");
                return false;
            }
            out = 0;
            for (const JsonValue& item : items) {
                UnitDirection direction = UnitDirection::N;
                if (!readName(item, "a direction", kDirectionNames, direction, error)) {
                    return false;
                }
                const auto bit = static_cast<std::uint8_t>(1U << static_cast<unsigned>(direction));
                if ((out & bit) != 0) {
                    error = item.error("a direction is listed twice in 'directions'");
                    return false;
                }
                out |= bit;
            }
            return true;
        }

        bool readEntry(const JsonValue& value, WorkerStepSound& out, JsonError& error) {
            JsonValue steps;
            std::vector<JsonValue> items;
            std::size_t anim = 0;
            if (!expectObject(value, "a worker step sound", error) ||
                !checkKeys(value, {"anim", "steps", "directions", "effect", "gainPercent"}, error) ||
                !readNameMember(value, "anim", kAnimNames, anim, error) ||
                !requireMember(value, "steps", steps, error) || !readArray(steps, "'steps'", items, error) ||
                !readDirections(value, out.directions, error) ||
                !readIntegerMember(value, "effect", out.effect, error, std::uint8_t{1}, kMaxEffect) ||
                !readIntegerMember(value, "gainPercent", out.gainPercent, error, std::uint16_t{0},
                                   kMaxGainPercent)) {
                return false;
            }
            out.anim = kAnims[anim];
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

        WorkerStepSoundsResult failure(JsonError error) {
            WorkerStepSoundsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    WorkerStepSoundsResult parseWorkerStepSounds(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue units;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"comment", "units"}, error) ||
            !requireMember(root, "units", units, error) || !expectObject(units, "'units'", error)) {
            return failure(std::move(error));
        }
        WorkerStepSoundsResult result;
        for (const JsonMember& member : units.members()) {
            std::vector<JsonValue> items;
            if (!readArray(member.value, "a unit's sounds", items, error)) {
                return failure(std::move(error));
            }
            std::vector<WorkerStepSound> sounds;
            for (const JsonValue& item : items) {
                if (!readEntry(item, sounds.emplace_back(), error)) {
                    return failure(std::move(error));
                }
            }
            if (!result.table.units.emplace(std::string(member.key), std::move(sounds)).second) {
                return failure(member.value.error("duplicate key " + inQuotes(member.key)));
            }
        }
        return result;
    }

    WorkerStepSoundsResult readWorkerStepSounds(const std::filesystem::path& path) {
        WorkerStepSoundsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseWorkerStepSounds(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
