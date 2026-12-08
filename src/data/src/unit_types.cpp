#include <kr/data/json_fields.hpp>
#include <kr/data/unit_types.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        // Name tables indexed by the enum value.
        constexpr std::array<std::string_view, 3> kKindNames{"citizen", "warrior", "animal"};
        constexpr std::array<std::string_view, 4> kPassabilityNames{"walk", "wolf", "fish", "crab"};
        constexpr std::array<std::string_view, 6> kStatNames{"hitPoints", "attack", "attackHorse",
                                                             "defence",   "speed",  "sight"};
        constexpr std::array<std::string_view, kUnitActionCount> kActionNames{
            "walk", "work",     "special",   "die",        "work1",      "work2",       "work_end",
            "eat",  "walk_arm", "walk_tool", "walk_booty", "walk_tool2", "walk_booty2", "unknown"};
        constexpr std::array<std::string_view, kUnitThoughtCount> kThoughtNames{
            "quest", "home", "build", "stone", "wood", "eat", "death"};

        bool readOptionalId(const JsonValue& entry, std::string_view key, std::uint8_t count,
                            std::optional<std::uint8_t>& out, JsonError& error) {
            const JsonValue value = entry.find(key);
            if (!value.valid()) {
                return true;
            }
            std::uint8_t id = 0;
            if (!readInteger(value, inQuotes(key), id, error, std::uint8_t{0},
                             static_cast<std::uint8_t>(count - 1))) {
                return false;
            }
            out = id;
            return true;
        }

        // unit.dat slots that hold no unit type KaM Remake loads (siege engines, placeholders).
        bool readNonUnitDatRecords(const JsonValue& root, std::vector<std::uint8_t>& slots,
                                   JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(root, "nonUnitDatRecords", value, error) ||
                !readArray(value, "'nonUnitDatRecords'", items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                std::uint8_t& slot = slots.emplace_back();
                if (!readInteger(item, "'nonUnitDatRecords'", slot, error, std::uint8_t{0},
                                 static_cast<std::uint8_t>(kUnitDatRecordCount - 1))) {
                    return false;
                }
                if (std::ranges::count(slots, slot) > 1) {
                    error = item.error("unit.dat slot " + std::to_string(slot) + " is listed twice");
                    return false;
                }
            }
            return true;
        }

        bool readStatPatches(const JsonValue& entry, std::vector<UnitStatPatch>& patches, JsonError& error) {
            const JsonValue value = entry.find("statPatches");
            std::vector<JsonValue> items;
            if (!value.valid()) {
                return true;
            }
            if (!readArray(value, "'statPatches'", items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                UnitStatPatch& patch = patches.emplace_back();
                if (!expectObject(item, "a stat patch", error) ||
                    !checkKeys(item, {"field", "from", "to"}, error) ||
                    !readNameMember(item, "field", kStatNames, patch.field, error) ||
                    !readIntegerMember(item, "from", patch.from, error) ||
                    !readIntegerMember(item, "to", patch.to, error)) {
                    return false;
                }
                for (std::size_t i = 0; i + 1 < patches.size(); ++i) {
                    if (patches[i].field == patch.field) {
                        error = item.error("stat field is patched twice");
                        return false;
                    }
                }
            }
            return true;
        }

        bool readType(const JsonValue& entry, const std::vector<std::uint8_t>& nonUnitSlots,
                      UnitTypeDefinition& type, JsonError& error) {
            std::string_view key;
            if (!expectObject(entry, "a unit type", error) ||
                !checkKeys(entry,
                           {"id", "key", "kind", "datRecord", "scriptUnitId", "scriptGroupId", "passability",
                            "groupType", "statPatches", "equip", "statsSlot", "walkArm"},
                           error) ||
                !readIntegerMember(entry, "id", type.id, error) || !readKeyMember(entry, "key", key, error) ||
                !readNameMember(entry, "kind", kKindNames, type.kind, error) ||
                !readIntegerMember(entry, "datRecord", type.datRecord, error, std::uint8_t{0},
                                   static_cast<std::uint8_t>(kUnitDatRecordCount - 1)) ||
                !readOptionalId(entry, "scriptUnitId", kUnitScriptUnitIdCount, type.scriptUnitId, error) ||
                !readOptionalId(entry, "scriptGroupId", kUnitScriptGroupIdCount, type.scriptGroupId, error) ||
                !readNameMember(entry, "passability", kPassabilityNames, type.passability, error) ||
                !readStatPatches(entry, type.statPatches, error) ||
                !readKeyList(entry, "equip", type.equip, error) ||
                !readStatsSlot(entry, type.statsSlot, error)) {
                return false;
            }
            if (!type.equip.empty() && type.kind != UnitKind::Warrior) {
                error = entry.find("equip").error("'equip' is allowed only for warriors");
                return false;
            }
            if (const JsonValue walkArm = entry.find("walkArm"); walkArm.valid()) {
                if (type.kind != UnitKind::Citizen) {
                    error = walkArm.error("'walkArm' is allowed only for citizens");
                    return false;
                }
                if (!readBool(walkArm, "'walkArm'", type.walkArm, error)) {
                    return false;
                }
            }
            if (std::ranges::find(nonUnitSlots, type.datRecord) != nonUnitSlots.end()) {
                error = entry.find("datRecord")
                            .error("unit.dat slot " + std::to_string(type.datRecord) + " is not a unit type");
                return false;
            }
            const JsonValue group = entry.find("groupType");
            if (group.valid() != (type.kind == UnitKind::Warrior)) {
                error = entry.error("'groupType' is required for warriors and allowed only for them");
                return false;
            }
            if (group.valid()) {
                UnitGroupType groupType{};
                if (!readName(group, "'groupType'", kGroupNames, groupType, error)) {
                    return false;
                }
                type.groupType = groupType;
            }
            type.key = key;
            return true;
        }

        // Returns the error for the first entry whose key, unit.dat slot or a script id repeats an earlier
        // one.
        bool checkUnique(const std::vector<JsonValue>& entries, const std::vector<UnitTypeDefinition>& types,
                         JsonError& error) {
            for (std::size_t i = 0; i < types.size(); ++i) {
                const UnitTypeDefinition& a = types[i];
                for (std::size_t j = 0; j < i; ++j) {
                    const UnitTypeDefinition& b = types[j];
                    const char* clash = a.key == b.key                                       ? "key"
                                        : a.datRecord == b.datRecord                         ? "datRecord"
                                        : a.scriptUnitId && a.scriptUnitId == b.scriptUnitId ? "scriptUnitId"
                                        : a.scriptGroupId && a.scriptGroupId == b.scriptGroupId
                                            ? "scriptGroupId"
                                            : nullptr;
                    if (clash != nullptr) {
                        error = entries[i].error(std::string("'") + clash + "' of '" + a.key +
                                                 "' is already used by '" + b.key + "'");
                        return false;
                    }
                }
            }
            return true;
        }

        // Ids are saved in game state, so they are explicit and must cover 0..N-1 exactly once; the file
        // order does not matter. Returns the types ordered by id.
        bool orderById(const std::vector<JsonValue>& entries, std::vector<UnitTypeDefinition>& types,
                       JsonError& error) {
            std::vector<std::optional<UnitTypeDefinition>> slots(types.size());
            for (std::size_t i = 0; i < types.size(); ++i) {
                const std::size_t id = types[i].id;
                if (id >= slots.size() || slots[id]) {
                    error = entries[i].error("unit id " + std::to_string(id) + " is repeated or outside 0.." +
                                             std::to_string(slots.size() - 1));
                    return false;
                }
                slots[id] = std::move(types[i]);
            }
            for (std::size_t id = 0; id < slots.size(); ++id) {
                types[id] = std::move(*slots[id]);
            }
            return true;
        }

        template <typename T>
        bool readDirections(const JsonValue& object, std::string_view key,
                            std::array<T, kUnitDirectionCount>& out, T minimum, T maximum, JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(object, key, value, error) || !readArray(value, inQuotes(key), items, error)) {
                return false;
            }
            if (items.size() != kUnitDirectionCount) {
                error = value.error(inQuotes(key) + " must have 8 entries, N..NW");
                return false;
            }
            for (std::size_t d = 0; d < kUnitDirectionCount; ++d) {
                if (!readInteger(items[d], inQuotes(key), out[d], error, minimum, maximum)) {
                    return false;
                }
            }
            return true;
        }

        bool readFlagOffsets(const JsonValue& render, UnitRenderData& data, JsonError& error) {
            JsonValue offsets;
            if (!requireMember(render, "flagOffsets", offsets, error) ||
                !expectObject(offsets, "'flagOffsets'", error) ||
                !checkKeys(offsets, {"melee", "antiHorse", "ranged", "mounted"}, error)) {
                return false;
            }
            constexpr std::int16_t kMin = std::numeric_limits<std::int16_t>::min();
            constexpr std::int16_t kMax = std::numeric_limits<std::int16_t>::max();
            for (std::size_t g = 0; g < kUnitGroupTypeCount; ++g) {
                JsonValue group;
                std::array<std::int16_t, kUnitDirectionCount> x{};
                std::array<std::int16_t, kUnitDirectionCount> y{};
                if (!requireMember(offsets, kGroupNames[g], group, error) ||
                    !expectObject(group, inQuotes(kGroupNames[g]), error) ||
                    !checkKeys(group, {"x", "y"}, error) ||
                    !readDirections(group, "x", x, kMin, kMax, error) ||
                    !readDirections(group, "y", y, kMin, kMax, error)) {
                    return false;
                }
                for (std::size_t d = 0; d < kUnitDirectionCount; ++d) {
                    data.flagOffsets[g][d] = {x[d], y[d]};
                }
            }
            return true;
        }

        bool readFishStages(const JsonValue& render, std::vector<FishStage>& stages, JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(render, "fishStages", value, error) ||
                !readArray(value, "'fishStages'", items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                FishStage& stage = stages.emplace_back();
                if (!expectObject(item, "a fish stage", error) ||
                    !checkKeys(item, {"minFishCount", "action"}, error) ||
                    !readIntegerMember(item, "minFishCount", stage.minFishCount, error, std::uint8_t{1}) ||
                    !readNameMember(item, "action", kActionNames, stage.action, error)) {
                    return false;
                }
                if (stages.size() > 1 && stage.minFishCount >= stages[stages.size() - 2].minFishCount) {
                    error = item.error("'minFishCount' must be strictly descending");
                    return false;
                }
            }
            if (stages.empty() || stages.back().minFishCount != 1) {
                error = value.error("'fishStages' must end with 'minFishCount' 1");
                return false;
            }
            return true;
        }

        bool readSlideRow(const JsonValue& slide, std::string_view key, std::vector<std::uint8_t>& row,
                          JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(slide, key, value, error) || !readArray(value, inQuotes(key), items, error)) {
                return false;
            }
            if (items.empty()) {
                error = value.error(inQuotes(key) + " must not be empty");
                return false;
            }
            for (const JsonValue& item : items) {
                // A unit never slides further than one tile (40 pixels).
                if (!readInteger(item, inQuotes(key), row.emplace_back(), error, std::uint8_t{0},
                                 std::uint8_t{40})) {
                    return false;
                }
            }
            return true;
        }

        bool readSlide(const JsonValue& render, SlideTable& table, JsonError& error) {
            JsonValue slide;
            return requireMember(render, "slide", slide, error) && expectObject(slide, "'slide'", error) &&
                   checkKeys(slide, {"straight", "diagonal"}, error) &&
                   readSlideRow(slide, "straight", table.straight, error) &&
                   readSlideRow(slide, "diagonal", table.diagonal, error);
        }

        bool readThoughts(const JsonValue& render, ThoughtSprites& sprites, JsonError& error) {
            JsonValue thoughts;
            JsonValue first;
            if (!requireMember(render, "thoughts", thoughts, error) ||
                !expectObject(thoughts, "'thoughts'", error) ||
                !checkKeys(thoughts, {"frames", "first"}, error) ||
                !readIntegerMember(thoughts, "frames", sprites.frames, error, std::uint8_t{2}) ||
                !requireMember(thoughts, "first", first, error) || !expectObject(first, "'first'", error) ||
                !checkKeySpan(first, kThoughtNames, error)) {
                return false;
            }
            const auto lastFirst =
                static_cast<std::int16_t>(std::numeric_limits<std::int16_t>::max() - (sprites.frames - 1));
            for (std::size_t t = 0; t < kUnitThoughtCount; ++t) {
                if (!readIntegerMember(first, kThoughtNames[t], sprites.first[t], error, std::int16_t{0},
                                       lastFirst)) {
                    return false;
                }
                for (std::size_t other = 0; other < t; ++other) {
                    if (std::abs(sprites.first[t] - sprites.first[other]) < sprites.frames) {
                        error = first.find(kThoughtNames[t])
                                    .error("the '" + std::string(kThoughtNames[t]) + "' range overlaps '" +
                                           std::string(kThoughtNames[other]) + "'");
                        return false;
                    }
                }
            }
            return true;
        }

        bool readRender(const JsonValue& root, UnitRenderData& data, JsonError& error) {
            JsonValue render;
            return requireMember(root, "render", render, error) && expectObject(render, "'render'", error) &&
                   checkKeys(render, {"stillFrames", "flagOffsets", "fishStages", "slide", "thoughts"},
                             error) &&
                   readDirections(render, "stillFrames", data.stillFrames, std::uint8_t{0},
                                  static_cast<std::uint8_t>(kAnimLoopMaxSteps - 1), error) &&
                   readFlagOffsets(render, data, error) && readFishStages(render, data.fishStages, error) &&
                   readSlide(render, data.slide, error) && readThoughts(render, data.thoughts, error);
        }

        bool readRules(const JsonValue& root, const std::vector<UnitTypeDefinition>& types, UnitRules& rules,
                       JsonError& error) {
            JsonValue value;
            if (!requireMember(root, "rules", value, error) || !expectObject(value, "'rules'", error) ||
                !checkKeys(value,
                           {"maxCondition", "defaultFishCount", "fishType", "hungryBelow",
                            "deathThoughtAtMost", "innServesBelow", "feedBelow", "trainedCondition",
                            "decayTicks", "startPermille", "startSpreadPermille"},
                           error) ||
                !readIntegerMember(value, "maxCondition", rules.maxCondition, error, std::int32_t{1}) ||
                !readIntegerMember(value, "defaultFishCount", rules.defaultFishCount, error,
                                   std::uint8_t{1})) {
                return false;
            }
            const std::int32_t top = rules.maxCondition;
            if (!readIntegerMember(value, "hungryBelow", rules.hungryBelow, error, std::int32_t{0}, top) ||
                !readIntegerMember(value, "deathThoughtAtMost", rules.deathThoughtAtMost, error,
                                   std::int32_t{0}, top) ||
                !readIntegerMember(value, "innServesBelow", rules.innServesBelow, error, std::int32_t{0},
                                   top) ||
                !readIntegerMember(value, "feedBelow", rules.feedBelow, error, std::int32_t{0}, top) ||
                !readIntegerMember(value, "trainedCondition", rules.trainedCondition, error, std::int32_t{0},
                                   top) ||
                !readIntegerMember(value, "decayTicks", rules.decayPeriod, error, std::uint8_t{1}) ||
                !readIntegerMember(value, "startPermille", rules.startPermille, error, std::int32_t{0},
                                   std::int32_t{1000}) ||
                !readIntegerMember(value, "startSpreadPermille", rules.startSpreadPermille, error,
                                   std::int32_t{0}, std::int32_t{1000})) {
                return false;
            }
            if (rules.startSpreadPermille > rules.startPermille ||
                rules.startPermille + rules.startSpreadPermille > 1000) {
                error = value.find("startSpreadPermille")
                            .error("'startPermille' +- 'startSpreadPermille' must stay within 0..1000");
                return false;
            }
            const JsonValue fish = value.find("fishType");
            if (!fish.valid()) {
                return true;
            }
            std::string_view key;
            if (!readString(fish, "'fishType'", key, error)) {
                return false;
            }
            const auto found = std::ranges::find(types, key, &UnitTypeDefinition::key);
            if (found == types.end() || found->kind != UnitKind::Animal) {
                error = fish.error("'fishType': no animal type '" + std::string(key) + "'");
                return false;
            }
            rules.fishType = found->id;
            return true;
        }

        UnitTypesResult failure(JsonError error) {
            UnitTypesResult result;
            result.error = std::move(error);
            return result;
        }

        std::int16_t& statOf(UnitStats& stats, UnitStatField field) {
            switch (field) {
            case UnitStatField::HitPoints:
                return stats.hitPoints;
            case UnitStatField::Attack:
                return stats.attack;
            case UnitStatField::AttackHorse:
                return stats.attackHorse;
            case UnitStatField::Defence:
                return stats.defence;
            case UnitStatField::Speed:
                return stats.speed;
            case UnitStatField::Sight:
                break;
            }
            return stats.sight;
        }

        template <typename Field>
        std::optional<std::size_t> findType(const std::vector<UnitTypeDefinition>& types, Field field,
                                            std::uint8_t scriptId) {
            for (std::size_t i = 0; i < types.size(); ++i) {
                if (types[i].*field == scriptId) {
                    return i;
                }
            }
            return std::nullopt;
        }

    }

    std::int32_t SlideTable::pixels(bool isDiagonal, std::int32_t index) const noexcept {
        const std::vector<std::uint8_t>& row = isDiagonal ? diagonal : straight;
        return index >= 0 && static_cast<std::size_t>(index) < row.size()
                   ? row[static_cast<std::size_t>(index)]
                   : 0;
    }

    UnitAction UnitRenderData::fishAction(int fishCount) const noexcept {
        for (const FishStage& stage : fishStages) {
            if (fishCount >= stage.minFishCount) {
                return stage.action;
            }
        }
        return fishStages.empty() ? UnitAction::Walk : fishStages.back().action;
    }

    std::optional<std::size_t> UnitTypeTable::typeOfScriptUnitId(std::uint8_t scriptId) const noexcept {
        return findType(types, &UnitTypeDefinition::scriptUnitId, scriptId);
    }

    std::optional<std::size_t> UnitTypeTable::typeOfScriptGroupId(std::uint8_t scriptId) const noexcept {
        return findType(types, &UnitTypeDefinition::scriptGroupId, scriptId);
    }

    std::optional<std::size_t> UnitTypeTable::idOfKey(std::string_view key) const noexcept {
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (types[i].key == key) {
                return i;
            }
        }
        return std::nullopt;
    }

    UnitTypesResult parseUnitTypes(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue unitsValue;
        std::vector<JsonValue> entries;
        std::vector<std::uint8_t> nonUnitSlots;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"units", "nonUnitDatRecords", "render", "rules"}, error) ||
            !requireMember(root, "units", unitsValue, error) ||
            !readArray(unitsValue, "'units'", entries, error) ||
            !readNonUnitDatRecords(root, nonUnitSlots, error)) {
            return failure(std::move(error));
        }
        if (entries.empty()) {
            error = unitsValue.error("'units' must list at least one unit type");
            return failure(std::move(error));
        }

        UnitTypesResult result;
        for (const JsonValue& entry : entries) {
            if (!readType(entry, nonUnitSlots, result.table.types.emplace_back(), error)) {
                return failure(std::move(error));
            }
        }
        if (!checkUnique(entries, result.table.types, error) ||
            !orderById(entries, result.table.types, error) || !readRender(root, result.table.render, error) ||
            !readRules(root, result.table.types, result.table.rules, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    UnitTypesResult readUnitTypes(const std::filesystem::path& path) {
        UnitTypesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseUnitTypes(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    std::string checkUnitReferences(const UnitTypeTable& table, const WareTable& wares) {
        for (const UnitTypeDefinition& type : table.types) {
            for (const std::string& ware : type.equip) {
                if (!wares.idOfKey(ware)) {
                    return "unit '" + type.key + "' equips with unknown ware '" + ware + "'";
                }
            }
        }
        return {};
    }

    std::vector<std::string> applyStatPatches(const UnitTypeTable& table, UnitDatFile& file) {
        std::vector<std::string> warnings;
        for (const UnitTypeDefinition& type : table.types) {
            if (type.statPatches.empty()) {
                continue;
            }
            if (type.datRecord >= file.records.size()) {
                warnings.push_back("unit '" + type.key + "': unit.dat has no record " +
                                   std::to_string(type.datRecord) + ", stat patches not applied");
                continue;
            }
            UnitStats& stats = file.records[type.datRecord].stats;
            for (const UnitStatPatch& patch : type.statPatches) {
                std::int16_t& value = statOf(stats, patch.field);
                if (value == patch.from) {
                    value = patch.to;
                    continue;
                }
                warnings.push_back("unit '" + type.key + "': " +
                                   std::string(kStatNames[static_cast<std::size_t>(patch.field)]) + " is " +
                                   std::to_string(value) + " in unit.dat, not " + std::to_string(patch.from) +
                                   "; kept instead of " + std::to_string(patch.to));
            }
        }
        return warnings;
    }

    UnitCombatTraits unitCombatTraits(const UnitTypeDefinition& type, const UnitDatFile& file) {
        UnitCombatTraits traits;
        if (type.datRecord < file.records.size()) {
            const UnitDatRecord& record = file.records[type.datRecord];
            for (std::size_t d = 0; d < kUnitDirectionCount; ++d) {
                const auto direction = static_cast<UnitDirection>(d);
                traits.workCount[d] =
                    static_cast<std::uint8_t>(record.anim(UnitAction::Work, direction).count);
                traits.dieCount[d] = static_cast<std::uint8_t>(record.anim(UnitAction::Die, direction).count);
                traits.work1Count[d] =
                    static_cast<std::uint8_t>(record.anim(UnitAction::Work1, direction).count);
                traits.work2Count[d] =
                    static_cast<std::uint8_t>(record.anim(UnitAction::Work2, direction).count);
            }
        }
        return traits;
    }

    std::vector<UnitCombatTraits> unitCombatTraitsTable(const UnitTypeTable& table, const UnitDatFile& file) {
        std::vector<UnitCombatTraits> traits;
        traits.reserve(table.types.size());
        for (const UnitTypeDefinition& type : table.types) {
            traits.push_back(unitCombatTraits(type, file));
        }
        return traits;
    }

    std::int16_t stillStep(const AnimLoop& loop, std::uint8_t stillFrame) noexcept {
        if (loop.count == 0) {
            return -1;
        }
        return loop.steps[stillFrame % std::min<std::size_t>(loop.count, kAnimLoopMaxSteps)];
    }

}
