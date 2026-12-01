#include <kr/data/goal_sets.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace kr::data {

    namespace {

        namespace jf = json_fields;

        // The Remake conditions that have a set; 1, 2 and 5 are not about things that exist (ADR-0025).
        bool supportedCondition(std::int64_t condition) noexcept {
            return condition == 3 || condition == 4 || condition == 6 || condition == 7 || condition == 8;
        }

        bool readHouses(const JsonValue& entry, const HouseTypeTable& houses, GoalSet& set,
                        JsonError& error) {
            std::vector<std::string> keys;
            if (!jf::readKeyList(entry, "houses", keys, error)) {
                return false;
            }
            const JsonValue list = entry.find("houses");
            std::size_t index = 0;
            std::vector<JsonValue> elements;
            if (list.valid() && !jf::readArray(list, "'houses'", elements, error)) {
                return false;
            }
            for (const std::string& key : keys) {
                const auto found = std::ranges::find(houses.types, key, &HouseTypeDefinition::key);
                if (found == houses.types.end()) {
                    error = elements[index].error("unknown house type '" + key + "'");
                    return false;
                }
                set.houses.push_back(found->id);
                ++index;
            }
            std::ranges::sort(set.houses);
            return true;
        }

        bool readUnits(const JsonValue& entry, const UnitTypeTable& units, GoalSet& set, JsonError& error) {
            std::vector<std::string> names;
            if (!jf::readKeyList(entry, "units", names, error)) {
                return false;
            }
            const JsonValue list = entry.find("units");
            std::vector<JsonValue> elements;
            if (list.valid() && !jf::readArray(list, "'units'", elements, error)) {
                return false;
            }
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (names[i] == "any_warrior") {
                    for (const UnitTypeDefinition& type : units.types) {
                        if (type.kind == UnitKind::Warrior) {
                            set.unitTypes.push_back(type.id);
                        }
                    }
                } else if (names[i] == "any_serf") {
                    const auto serf = units.idOfKey("serf");
                    if (!serf) {
                        error = elements[i].error("units.json has no 'serf' type");
                        return false;
                    }
                    set.unitTypes.push_back(static_cast<std::uint8_t>(*serf));
                } else {
                    error = elements[i].error("unknown unit entry '" + names[i] +
                                              "', expected \"any_warrior\" or \"any_serf\"");
                    return false;
                }
            }
            std::ranges::sort(set.unitTypes);
            set.unitTypes.erase(std::ranges::unique(set.unitTypes).begin(), set.unitTypes.end());
            return true;
        }

        bool readSet(const JsonValue& entry, const HouseTypeTable& houses, const UnitTypeTable& units,
                     GoalSet& set, JsonError& error) {
            if (!jf::expectObject(entry, "a set", error) ||
                !jf::checkKeys(entry, {"condition", "houses", "units"}, error) ||
                !jf::readIntegerMember(entry, "condition", set.condition, error, std::uint8_t{0},
                                       std::uint8_t{255})) {
                return false;
            }
            if (!supportedCondition(set.condition)) {
                error = entry.find("condition").error("condition must be 3, 4, 6, 7 or 8");
                return false;
            }
            if (!readHouses(entry, houses, set, error) || !readUnits(entry, units, set, error)) {
                return false;
            }
            if (set.houses.empty() && set.unitTypes.empty()) {
                error = entry.error("a set names no house and no unit");
                return false;
            }
            return true;
        }

        GoalSetsResult build(const JsonParseResult& parsed, const HouseTypeTable& houses,
                             const UnitTypeTable& units) {
            GoalSetsResult result;
            if (!parsed.ok()) {
                result.error = parsed.error;
                return result;
            }
            const JsonValue root = parsed.document.root();
            JsonError error;
            int version = 0;
            JsonValue setList;
            std::vector<JsonValue> items;
            if (jf::expectObject(root, "the goal sets file", error) &&
                jf::checkKeys(root, {"version", "sets"}, error) &&
                jf::readIntegerMember(root, "version", version, error) &&
                jf::requireMember(root, "sets", setList, error) &&
                jf::readArray(setList, "'sets'", items, error)) {
                if (version != kGoalSetsVersion) {
                    error = root.find("version").error("unsupported goal sets version " +
                                                       std::to_string(version));
                } else {
                    for (const JsonValue& item : items) {
                        GoalSet set;
                        if (!readSet(item, houses, units, set, error)) {
                            break;
                        }
                        if (!result.table.sets.empty() &&
                            result.table.sets.back().condition >= set.condition) {
                            error = item.error("sets must be in ascending order of condition, each once");
                            break;
                        }
                        result.table.sets.push_back(std::move(set));
                    }
                }
            }
            if (!error.empty()) {
                error.file = parsed.error.file;
                result.table = {};
                result.error = std::move(error);
            }
            return result;
        }

    }

    const GoalSet* GoalSets::find(std::uint8_t condition) const noexcept {
        const auto found = std::ranges::find(sets, condition, &GoalSet::condition);
        return found == sets.end() ? nullptr : &*found;
    }

    GoalSetsResult parseGoalSets(std::string_view text, const HouseTypeTable& houses,
                                 const UnitTypeTable& units) {
        return build(parseJson(text), houses, units);
    }

    GoalSetsResult readGoalSets(const std::filesystem::path& path, const HouseTypeTable& houses,
                                const UnitTypeTable& units) {
        return build(readJsonFile(path), houses, units);
    }

}
