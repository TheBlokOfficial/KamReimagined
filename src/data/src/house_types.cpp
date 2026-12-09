#include <kr/data/house_types.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        // Each row is a string of kHousePlanSize digits 0..2; the single 2 sits in the bottom row.
        bool readPlan(const JsonValue& entry, HousePlan& plan, JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> rows;
            if (!requireMember(entry, "plan", value, error) || !readArray(value, "'plan'", rows, error)) {
                return false;
            }
            if (rows.size() != kHousePlanSize) {
                error = value.error("'plan' must have 4 rows");
                return false;
            }
            std::size_t entrances = 0;
            for (std::size_t row = 0; row < kHousePlanSize; ++row) {
                std::string_view text;
                if (!readString(rows[row], "a plan row", text, error)) {
                    return false;
                }
                if (text.size() != kHousePlanSize ||
                    text.find_first_not_of("012") != std::string_view::npos) {
                    error = rows[row].error("a plan row must be 4 digits 0..2");
                    return false;
                }
                for (std::size_t column = 0; column < kHousePlanSize; ++column) {
                    plan[row][column] = static_cast<HousePlanTile>(text[column] - '0');
                    if (plan[row][column] == HousePlanTile::Entrance) {
                        ++entrances;
                        if (row != kHousePlanPositionRow) {
                            error = rows[row].error("the entrance (2) must be in the bottom row");
                            return false;
                        }
                    }
                }
            }
            if (entrances != 1) {
                error = value.error("'plan' must have exactly one entrance (2)");
                return false;
            }
            return true;
        }

        bool readMine(const JsonValue& entry, MineKind& mine, JsonError& error) {
            const JsonValue value = entry.find("mine");
            if (!value.valid()) {
                return true; // optional, default None
            }
            std::string_view name;
            if (!readString(value, "'mine'", name, error)) {
                return false;
            }
            if (name == "iron") {
                mine = MineKind::Iron;
            } else if (name == "gold") {
                mine = MineKind::Gold;
            } else {
                error = value.error("'mine' must be \"iron\" or \"gold\"");
                return false;
            }
            return true;
        }

        // HouseAction names in snake_case, indexed by HouseAction.
        constexpr std::array<std::string_view, kHouseActionCount> kActionNames{
            "work1", "work2", "work3", "work4", "work5", "smoke", "flagpole", "idle",  "flag1", "flag2",
            "flag3", "fire1", "fire2", "fire3", "fire4", "fire5", "fire6",    "fire7", "fire8"};

        bool readHiddenActions(const JsonValue& entry, std::uint32_t& hidden, JsonError& error) {
            const JsonValue value = entry.find("hiddenActions");
            if (!value.valid()) {
                return true; // optional, default none
            }
            std::vector<JsonValue> names;
            if (!readArray(value, "'hiddenActions'", names, error)) {
                return false;
            }
            for (const JsonValue& nameValue : names) {
                std::string_view name;
                if (!readString(nameValue, "a hidden action", name, error)) {
                    return false;
                }
                const auto found = std::ranges::find(kActionNames, name);
                if (found == kActionNames.end()) {
                    error = nameValue.error("unknown house action '" + std::string(name) + "'");
                    return false;
                }
                const std::uint32_t bit = 1U << static_cast<std::uint32_t>(found - kActionNames.begin());
                if ((hidden & bit) != 0) {
                    error = nameValue.error("house action '" + std::string(name) + "' is listed twice");
                    return false;
                }
                hidden |= bit;
            }
            return true;
        }

        bool readCost(const JsonValue& entry, std::optional<HouseBuildCost>& cost, JsonError& error) {
            const JsonValue wood = entry.find("woodCost");
            if (wood.valid() != entry.find("stoneCost").valid()) {
                error = entry.error("'woodCost' and 'stoneCost' must be given together");
                return false;
            }
            if (!wood.valid()) {
                return true; // optional, default none
            }
            HouseBuildCost value;
            if (!readIntegerMember(entry, "woodCost", value.wood, error) ||
                !readIntegerMember(entry, "stoneCost", value.stone, error)) {
                return false;
            }
            cost = value;
            return true;
        }

        // Ware keys of a house slot list; whether they name wares is checked against wares.json later.
        bool readWareKeys(const JsonValue& entry, std::string_view member, std::vector<std::string>& keys,
                          JsonError& error) {
            const JsonValue value = entry.find(member);
            if (!value.valid()) {
                return true; // optional, default none
            }
            std::vector<JsonValue> elements;
            if (!readArray(value, inQuotes(member), elements, error)) {
                return false;
            }
            if (elements.size() > kHouseWareSlots) {
                error = value.error(inQuotes(member) + " has more than " + std::to_string(kHouseWareSlots) +
                                    " wares");
                return false;
            }
            for (const JsonValue& element : elements) {
                std::string_view name;
                if (!readString(element, "a ware key", name, error)) {
                    return false;
                }
                if (std::ranges::find(keys, name) != keys.end()) {
                    error = element.error("ware '" + std::string(name) + "' is listed twice in " +
                                          inQuotes(member));
                    return false;
                }
                keys.emplace_back(name);
            }
            return true;
        }

        bool readWorker(const JsonValue& entry, std::string& worker, JsonError& error) {
            const JsonValue value = entry.find("worker");
            if (!value.valid()) {
                return true; // optional, default none
            }
            std::string_view name;
            if (!readString(value, "'worker'", name, error)) {
                return false;
            }
            worker = name;
            return true;
        }

        bool readWorkerPost(const JsonValue& entry, bool& post, JsonError& error) {
            const JsonValue value = entry.find("workerPost");
            return !value.valid() || readBool(value, "'workerPost'", post, error); // optional, default true
        }

        bool readOrders(const JsonValue& entry, bool& orders, JsonError& error) {
            const JsonValue value = entry.find("orders");
            return !value.valid() || readBool(value, "'orders'", orders, error); // optional, default false
        }

        bool readOutputSumLimit(const JsonValue& entry, bool& limit, JsonError& error) {
            const JsonValue value = entry.find("outputSumLimit");
            return !value.valid() ||
                   readBool(value, "'outputSumLimit'", limit, error); // optional, default false
        }

        bool readMarket(const JsonValue& entry, bool& market, JsonError& error) {
            const JsonValue value = entry.find("market");
            return !value.valid() || readBool(value, "'market'", market, error); // optional, default false
        }

        bool readScarceOffer(const JsonValue& entry, bool& scarce, JsonError& error) {
            const JsonValue value = entry.find("scarceOffer");
            return !value.valid() ||
                   readBool(value, "'scarceOffer'", scarce, error); // optional, default false
        }

        bool readBeastAnimSet(const JsonValue& entry, std::optional<std::uint8_t>& set, JsonError& error) {
            const JsonValue value = entry.find("beastAnimSet");
            std::uint8_t id = 0;
            if (!value.valid()) {
                return true; // optional, default none
            }
            if (!readInteger(value, "'beastAnimSet'", id, error, std::uint8_t{0}, std::uint8_t{1})) {
                return false;
            }
            set = id;
            return true;
        }

        bool readInputToggle(const JsonValue& entry, bool& toggle, JsonError& error) {
            const JsonValue value = entry.find("inputToggle");
            return !value.valid() ||
                   readBool(value, "'inputToggle'", toggle, error); // optional, default false
        }

        bool readMaxGold(const JsonValue& entry, std::size_t inputs, std::optional<std::uint16_t>& maxGold,
                         JsonError& error) {
            const JsonValue value = entry.find("maxGold");
            if (!value.valid()) {
                return true; // optional, absent: not a town hall
            }
            std::uint16_t count = 0;
            if (!readIntegerMember(entry, "maxGold", count, error)) {
                return false;
            }
            if (inputs != 1) {
                error = value.error("'maxGold' needs exactly one input");
                return false;
            }
            maxGold = count;
            return true;
        }

        bool readAccepts(const JsonValue& entry, HouseAccepts& accepts, JsonError& error) {
            const JsonValue value = entry.find("accepts");
            if (!value.valid()) {
                return true; // optional, default None
            }
            std::string_view name;
            if (!readString(value, "'accepts'", name, error)) {
                return false;
            }
            if (name == "any") {
                accepts = HouseAccepts::Any;
            } else if (name == "arms") {
                accepts = HouseAccepts::Arms;
            } else {
                error = value.error("'accepts' must be \"any\" or \"arms\"");
                return false;
            }
            return true;
        }

        bool readOverrides(const JsonValue& entry, HouseDatOverrides& overrides, JsonError& error) {
            const JsonValue value = entry.find("overrides");
            if (!value.valid()) {
                return true; // optional, default none
            }
            if (!expectObject(value, "'overrides'", error) ||
                !checkKeys(value, {"resProduction", "workerRest"}, error)) {
                return false;
            }
            if (const JsonValue production = value.find("resProduction"); production.valid()) {
                std::int8_t amount = 0;
                if (!readInteger(production, "'resProduction'", amount, error, std::int8_t{1})) {
                    return false;
                }
                overrides.resProduction = amount;
            }
            if (const JsonValue rest = value.find("workerRest"); rest.valid()) {
                std::int16_t ticks = 0;
                if (!readInteger(rest, "'workerRest'", ticks, error, std::int16_t{0})) {
                    return false;
                }
                overrides.workerRest = ticks;
            }
            return true;
        }

        // The key of the releasing house; resolved to an id once every type is read.
        bool readReleasedBy(const JsonValue& entry, std::string& releasedKey, JsonError& error) {
            const JsonValue value = entry.find("releasedBy");
            if (!value.valid()) {
                return true; // optional, default none
            }
            std::string_view name;
            if (!readString(value, "'releasedBy'", name, error)) {
                return false;
            }
            releasedKey = name;
            return true;
        }

        bool readTraining(const JsonValue& entry, HouseTypeDefinition& type, JsonError& error) {
            if (!readKeyList(entry, "trains", type.trains, error)) {
                return false;
            }
            const JsonValue phases = entry.find("trainPhases");
            if (phases.valid() != !type.trains.empty()) {
                error = entry.error("'trains' and 'trainPhases' must be given together");
                return false;
            }
            if (!phases.valid()) {
                return true;
            }
            std::vector<JsonValue> items;
            if (!readArray(phases, "'trainPhases'", items, error) || items.empty()) {
                if (items.empty() && error.empty()) {
                    error = phases.error("'trainPhases' must not be empty");
                }
                return false;
            }
            for (const JsonValue& item : items) {
                if (!readInteger(item, "'trainPhases'", type.trainPhases.emplace_back(), error,
                                 std::uint16_t{1})) {
                    return false;
                }
            }
            return true;
        }

        // One compass name per input, in `inputs` order.
        bool readEaterFacing(const JsonValue& entry, std::size_t inputCount,
                             std::vector<UnitDirection>& facing, JsonError& error) {
            constexpr std::array<std::string_view, 8> names{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
            const JsonValue value = entry.find("eaterFacing");
            std::vector<JsonValue> elements;
            if (!readArray(value, "'eaterFacing'", elements, error)) {
                return false;
            }
            if (elements.size() != inputCount) {
                error = value.error("'eaterFacing' must name one direction per input");
                return false;
            }
            for (const JsonValue& element : elements) {
                std::string_view name;
                if (!readString(element, "a direction", name, error)) {
                    return false;
                }
                const auto found = std::ranges::find(names, name);
                if (found == names.end()) {
                    error = element.error("unknown direction '" + std::string(name) + "'");
                    return false;
                }
                facing.push_back(static_cast<UnitDirection>(found - names.begin()));
            }
            return true;
        }

        bool readInn(const JsonValue& entry, const std::vector<std::string>& inputs,
                     std::optional<HouseInnRules>& inn, JsonError& error) {
            const std::array<std::string_view, 4> members{"eaterSlots", "mealTicks", "mealsPerVisit",
                                                          "eaterFacing"};
            const auto given = std::ranges::count_if(
                members, [&](std::string_view member) { return entry.find(member).valid(); });
            if (given == 0) {
                return true; // optional, default none
            }
            if (given != 4) {
                error = entry.error(
                    "'eaterSlots', 'mealTicks', 'mealsPerVisit' and 'eaterFacing' must be given together");
                return false;
            }
            HouseInnRules rules;
            if (!readEaterFacing(entry, inputs.size(), rules.eaterFacing, error)) {
                return false;
            }
            if (!readIntegerMember(entry, "eaterSlots", rules.eaterSlots, error, std::uint8_t{1},
                                   kMaxInnEaterSlots) ||
                !readIntegerMember(entry, "mealTicks", rules.mealTicks, error, std::uint16_t{1}) ||
                !readIntegerMember(entry, "mealsPerVisit", rules.mealsPerVisit, error, std::uint8_t{1})) {
                return false;
            }
            inn = rules;
            return true;
        }

        bool readType(const JsonValue& entry, HouseTypeDefinition& type, std::string& releasedKey,
                      JsonError& error) {
            std::string_view key;
            if (!expectObject(entry, "a house type", error) ||
                !checkKeys(
                    entry,
                    {"id",           "key",           "scriptId",       "guiIcon",       "plan",
                     "mine",         "hiddenActions", "woodCost",       "stoneCost",     "inputs",
                     "outputs",      "orders",        "outputSumLimit", "worker",        "workerPost",
                     "accepts",      "overrides",     "maxBuilders",    "releasedBy",    "trains",
                     "trainPhases",  "equips",        "eaterSlots",     "mealTicks",     "mealsPerVisit",
                     "eaterFacing",  "market",        "maxGold",        "inputToggle",   "scarceOffer",
                     "beastAnimSet", "statsSlot",     "viewRowsAbove",  "unoccupiedText"},
                    error) ||
                (entry.find("viewRowsAbove").valid() &&
                 !readIntegerMember(entry, "viewRowsAbove", type.viewRowsAbove, error, std::uint8_t{0},
                                    std::uint8_t{8})) ||
                !readIntegerMember(entry, "maxBuilders", type.maxBuilders, error, std::uint8_t{1}) ||
                !readReleasedBy(entry, releasedKey, error) ||
                !readIntegerMember(entry, "id", type.id, error) || !readKeyMember(entry, "key", key, error) ||
                !readIntegerMember(entry, "scriptId", type.scriptId, error, std::uint8_t{0},
                                   static_cast<std::uint8_t>(kHouseScriptIdCount - 1)) ||
                (entry.find("guiIcon").valid() &&
                 !readIntegerMember(entry, "guiIcon", type.guiIcon, error, std::uint16_t{1})) ||
                (entry.find("unoccupiedText").valid() &&
                 !readIntegerMember(entry, "unoccupiedText", type.unoccupiedText, error, std::uint16_t{1})) ||
                !readPlan(entry, type.plan, error) || !readMine(entry, type.mine, error) ||
                !readHiddenActions(entry, type.hiddenActions, error) || !readCost(entry, type.cost, error) ||
                !readWareKeys(entry, "inputs", type.inputs, error) ||
                !readWareKeys(entry, "outputs", type.outputs, error) ||
                !readOrders(entry, type.orders, error) ||
                !readOutputSumLimit(entry, type.outputSumLimit, error) ||
                !readMarket(entry, type.market, error) || !readInputToggle(entry, type.inputToggle, error) ||
                !readScarceOffer(entry, type.scarceOffer, error) ||
                !readBeastAnimSet(entry, type.beastAnimSet, error) ||
                !readStatsSlot(entry, type.statsSlot, error) || !readWorker(entry, type.worker, error) ||
                !readWorkerPost(entry, type.workerPost, error) || !readAccepts(entry, type.accepts, error) ||
                !readOverrides(entry, type.overrides, error) || !readTraining(entry, type, error) ||
                !readKeyList(entry, "equips", type.equips, error) ||
                !readInn(entry, type.inputs, type.inn, error) ||
                !readMaxGold(entry, type.inputs.size(), type.maxGold, error)) {
                return false;
            }
            if (type.market && type.accepts != HouseAccepts::None) {
                error = entry.find("market").error("a market house cannot also set 'accepts'");
                return false;
            }
            if (type.scriptId == kHouseScriptIdUnused) {
                error = entry.find("scriptId").error("script id 26 is not a house");
                return false;
            }
            type.key = key;
            return true;
        }

        // Returns the error for the first entry whose key or script id repeats an earlier one.
        bool checkUnique(const std::vector<JsonValue>& entries, const std::vector<HouseTypeDefinition>& types,
                         JsonError& error) {
            for (std::size_t i = 0; i < types.size(); ++i) {
                for (std::size_t j = 0; j < i; ++j) {
                    if (types[j].key == types[i].key) {
                        error = entries[i].error("house key '" + types[i].key + "' is already used");
                        return false;
                    }
                    if (types[j].scriptId == types[i].scriptId) {
                        error = entries[i].error("script id " + std::to_string(types[i].scriptId) +
                                                 " is already used by '" + types[j].key + "'");
                        return false;
                    }
                }
            }
            return true;
        }

        // Ids are saved in game state, so they are explicit and must cover 0..N-1 exactly once; the file
        // order does not matter. Returns the types ordered by id.
        bool orderById(const std::vector<JsonValue>& entries, std::vector<HouseTypeDefinition>& types,
                       JsonError& error) {
            // House type ids are stored as bytes (distribution slots, orders).
            if (types.size() > 256) {
                error = entries[256].error("at most 256 house types are supported");
                return false;
            }
            std::vector<std::optional<HouseTypeDefinition>> slots(types.size());
            for (std::size_t i = 0; i < types.size(); ++i) {
                const std::size_t id = types[i].id;
                if (id >= slots.size()) {
                    error = entries[i].error("house id " + std::to_string(id) + " outside 0.." +
                                             std::to_string(slots.size() - 1) + " (ids must be dense)");
                    return false;
                }
                if (slots[id]) {
                    error = entries[i].error("house id " + std::to_string(id) + " is already used by '" +
                                             slots[id]->key + "'");
                    return false;
                }
                slots[id] = std::move(types[i]);
            }
            for (std::size_t id = 0; id < slots.size(); ++id) {
                types[id] = std::move(*slots[id]);
            }
            return true;
        }

        // Turns the `releasedBy` keys into ids (before orderById, so by position) and rejects a type that
        // releases itself.
        bool resolveReleasedBy(const std::vector<JsonValue>& entries, std::vector<HouseTypeDefinition>& types,
                               const std::vector<std::string>& releasedKeys, JsonError& error) {
            for (std::size_t i = 0; i < types.size(); ++i) {
                if (releasedKeys[i].empty()) {
                    continue;
                }
                if (releasedKeys[i] == types[i].key) {
                    error = entries[i]
                                .find("releasedBy")
                                .error("house '" + types[i].key + "' is released by itself");
                    return false;
                }
                const auto found = std::ranges::find(types, releasedKeys[i], &HouseTypeDefinition::key);
                if (found == types.end()) {
                    error = entries[i]
                                .find("releasedBy")
                                .error("'releasedBy' names unknown house '" + releasedKeys[i] + "'");
                    return false;
                }
                types[i].releasedBy = found->id;
            }
            return true;
        }

        // Every chain of `releasedBy` must end in a start type; a chain longer than the table is a cycle.
        // Runs after orderById, so ids index `types`.
        bool checkReleaseTree(const std::vector<JsonValue>& entries,
                              const std::vector<HouseTypeDefinition>& types,
                              const std::vector<std::size_t>& entryOfId, JsonError& error) {
            if (!types.empty() && std::ranges::none_of(types, [](const auto& t) { return !t.releasedBy; })) {
                error = entries[0].error("no start house type (every type has 'releasedBy')");
                return false;
            }
            for (const HouseTypeDefinition& type : types) {
                const HouseTypeDefinition* current = &type;
                for (std::size_t steps = 0; current->releasedBy; ++steps) {
                    if (steps > types.size()) {
                        error = entries[entryOfId[type.id]].error("'releasedBy' of '" + type.key +
                                                                  "' leads into a cycle");
                        return false;
                    }
                    current = &types[*current->releasedBy];
                }
            }
            return true;
        }

        HouseTypesResult failure(JsonError error) {
            HouseTypesResult result;
            result.error = std::move(error);
            return result;
        }

    }

    std::size_t HouseTypeDefinition::entranceColumn() const noexcept {
        const auto& bottom = plan[kHousePlanPositionRow];
        for (std::size_t column = 0; column < kHousePlanSize; ++column) {
            if (bottom[column] == HousePlanTile::Entrance) {
                return column;
            }
        }
        return kHousePlanPositionColumn; // unreachable for a validated plan
    }

    std::optional<std::size_t> HouseTypeTable::typeOfScriptId(std::uint8_t scriptId) const noexcept {
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (types[i].scriptId == scriptId) {
                return i;
            }
        }
        return std::nullopt;
    }

    HouseTypesResult parseHouseTypes(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue housesValue;
        std::vector<JsonValue> entries;
        std::int16_t sight = 0;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"houses", "sight"}, error) ||
            !requireMember(root, "houses", housesValue, error) ||
            !readArray(housesValue, "'houses'", entries, error) ||
            (root.find("sight").valid() &&
             !readIntegerMember(root, "sight", sight, error, std::int16_t{0}, std::int16_t{255}))) {
            return failure(std::move(error));
        }

        HouseTypesResult result;
        if (root.find("sight").valid()) {
            result.table.sight = sight;
        }
        std::vector<std::string> releasedKeys(entries.size());
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (!readType(entries[i], result.table.types.emplace_back(), releasedKeys[i], error)) {
                return failure(std::move(error));
            }
        }
        if (!checkUnique(entries, result.table.types, error) ||
            !resolveReleasedBy(entries, result.table.types, releasedKeys, error)) {
            return failure(std::move(error));
        }
        std::vector<std::size_t> entryOfId(entries.size(), 0); // orderById validates the ids below
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (result.table.types[i].id < entryOfId.size()) {
                entryOfId[result.table.types[i].id] = i;
            }
        }
        if (!orderById(entries, result.table.types, error)) {
            return failure(std::move(error));
        }
        if (!checkReleaseTree(entries, result.table.types, entryOfId, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    std::string checkHouseReferences(const HouseTypeTable& table, const WareTable& wares,
                                     const UnitTypeTable& units) {
        for (const HouseTypeDefinition& type : table.types) {
            for (const auto* list : {&type.inputs, &type.outputs}) {
                for (const std::string& ware : *list) {
                    if (!wares.idOfKey(ware)) {
                        return "house '" + type.key + "' uses unknown ware '" + ware + "'";
                    }
                }
            }
            const auto kindOf = [&](const std::string& key) {
                const auto unit = std::ranges::find(units.types, key, &UnitTypeDefinition::key);
                return unit == units.types.end() ? std::nullopt : std::optional(unit->kind);
            };
            if (!type.worker.empty() && kindOf(type.worker) != UnitKind::Citizen) {
                return "house '" + type.key + "' has worker '" + type.worker +
                       "', which is not a citizen type";
            }
            for (const std::string& unit : type.trains) {
                if (kindOf(unit) != UnitKind::Citizen) {
                    return "house '" + type.key + "' trains '" + unit + "', which is not a citizen type";
                }
            }
            for (const std::string& unit : type.equips) {
                if (kindOf(unit) != UnitKind::Warrior) {
                    return "house '" + type.key + "' equips '" + unit + "', which is not a warrior type";
                }
            }
        }
        return {};
    }

    HouseBuildCost houseBuildCost(const HouseTypeDefinition& type, const HouseDatFile& file) {
        if (type.cost) {
            return *type.cost;
        }
        if (type.scriptId < file.records.size() && file.records[type.scriptId]) {
            return {file.records[type.scriptId]->woodCost, file.records[type.scriptId]->stoneCost};
        }
        return {};
    }

    HouseMaxHealthResult houseMaxHealthTable(const HouseTypeTable& table, const HouseDatFile& file,
                                             std::uint16_t healthPerResource) {
        HouseMaxHealthResult result;
        for (const HouseTypeDefinition& type : table.types) {
            std::optional<HouseBuildCost> cost = type.cost;
            if (!cost && type.scriptId < file.records.size() && file.records[type.scriptId]) {
                const HouseDatRecord& record = *file.records[type.scriptId];
                cost = HouseBuildCost{record.woodCost, record.stoneCost};
            }
            if (!cost) {
                result.error = "house '" + type.key + "' has no build cost in houses.json or houses.dat";
                return result;
            }
            const std::int32_t health = (cost->wood + cost->stone) * std::int32_t{healthPerResource};
            if (health <= 0) {
                result.error = "house '" + type.key + "' would have a maxHealth of 0";
                return result;
            }
            result.maxHealth.push_back(health);
        }
        return result;
    }

    HouseTypesResult readHouseTypes(const std::filesystem::path& path) {
        HouseTypesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseHouseTypes(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
