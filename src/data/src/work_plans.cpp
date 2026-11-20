#include <kr/data/json_fields.hpp>
#include <kr/data/work_plans.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::array<std::string_view, 5> kHouseStepNames{"work1", "work2", "work3", "work4",
                                                                  "work5"};
        constexpr std::array<std::string_view, 7> kFieldKindNames{"chop",    "plant",   "stone", "fish",
                                                                  "cornCut", "cornSow", "wine"};
        // The hand layers, UnitAction WalkArm onwards.
        constexpr std::array<std::string_view, 5> kHandLayerNames{"walk_arm", "walk_tool", "walk_booty",
                                                                  "walk_tool2", "walk_booty2"};
        // The work animations a field kind may loop, by their unit.dat names.
        constexpr std::array<std::string_view, 3> kWorkAnimationNames{"work", "work1", "work2"};
        constexpr std::array<UnitAction, 3> kWorkAnimations{UnitAction::Work, UnitAction::Work1,
                                                            UnitAction::Work2};

        // The optional hand layer `key`; `out` keeps its value without one.
        bool readHandLayer(const JsonValue& entry, std::string_view key, UnitAction& out, JsonError& error) {
            std::uint8_t layer = 0;
            if (!entry.find(key).valid()) {
                return true;
            }
            if (!readNameMember(entry, key, kHandLayerNames, layer, error)) {
                return false;
            }
            out = static_cast<UnitAction>(static_cast<std::uint8_t>(UnitAction::WalkArm) + layer);
            return true;
        }

        // Reads the optional array member `key` and calls `readEntry(entryValue)` for each element.
        template <typename ReadEntry>
        bool readList(const JsonValue& plan, std::string_view key, JsonError& error, ReadEntry readEntry) {
            const JsonValue value = plan.find(key);
            if (!value.valid()) {
                return true;
            }
            std::vector<JsonValue> entries;
            if (!readArray(value, inQuotes(key), entries, error)) {
                return false;
            }
            return std::ranges::all_of(entries, readEntry);
        }

        // `workPhases`: 1..kMaxFieldWorkPhases of {"animation", "ticks" | "cycles"}.
        bool readWorkPhases(const JsonValue& value, std::vector<FieldWorkPhase>& phases, JsonError& error) {
            std::vector<JsonValue> entries;
            if (!readArray(value, "'workPhases'", entries, error)) {
                return false;
            }
            if (entries.empty() || entries.size() > kMaxFieldWorkPhases) {
                error = value.error("'workPhases' must hold 1 to " + std::to_string(kMaxFieldWorkPhases) +
                                    " phases");
                return false;
            }
            for (const JsonValue& entry : entries) {
                FieldWorkPhase phase;
                std::uint8_t animation = 0;
                if (!expectObject(entry, "a work phase", error) ||
                    !checkKeys(entry, {"animation", "ticks", "cycles"}, error) ||
                    !readNameMember(entry, "animation", kWorkAnimationNames, animation, error)) {
                    return false;
                }
                phase.animation = kWorkAnimations.at(animation);
                const bool hasTicks = entry.find("ticks").valid();
                if (hasTicks == entry.find("cycles").valid()) {
                    error = entry.error("a work phase needs exactly one of 'ticks' and 'cycles'");
                    return false;
                }
                constexpr std::uint16_t kOne = 1;
                if (!readIntegerMember(entry, hasTicks ? "ticks" : "cycles",
                                       hasTicks ? phase.ticks : phase.cycles, error, kOne)) {
                    return false;
                }
                phases.push_back(phase);
            }
            return true;
        }

        // A positive decimal up to 255 with at most 3 fraction digits, read from the number's text so that
        // 0.1 stays exactly 1/10.
        bool readRepeat(const JsonValue& value, std::string_view what, StepRepeat& out, JsonError& error) {
            constexpr std::uint32_t kMaxWhole = 255;
            constexpr std::uint32_t kMaxDenominator = 1000;
            const auto text = value.numberText();
            std::uint32_t numerator = 0;
            std::uint32_t denominator = 1;
            bool fraction = false;
            bool ok = text.has_value();
            for (const char c : text.value_or(std::string_view{})) {
                if (c == '.' && !fraction) {
                    fraction = true;
                } else if (c < '0' || c > '9' || numerator > kMaxWhole * denominator ||
                           (fraction && denominator == kMaxDenominator)) {
                    ok = false;
                    break;
                } else {
                    numerator = numerator * 10 + static_cast<std::uint32_t>(c - '0');
                    denominator *= fraction ? 10 : 1;
                }
            }
            if (!ok || numerator == 0 || numerator > kMaxWhole * denominator) {
                error = value.error(std::string(what) +
                                    " must be a number above 0, at most 255, with at most 3 fraction digits");
                return false;
            }
            const std::uint32_t divisor = std::gcd(numerator, denominator);
            out = {.numerator = numerator / divisor, .denominator = denominator / divisor};
            return true;
        }

        bool readHouseStep(const JsonValue& value, WorkHouseStep& step, JsonError& error) {
            JsonValue repeat;
            return expectObject(value, "a house step", error) &&
                   checkKeys(value, {"action", "repeat"}, error) &&
                   readNameMember(value, "action", kHouseStepNames, step.action, error) &&
                   requireMember(value, "repeat", repeat, error) &&
                   readRepeat(repeat, "'repeat'", step.repeat, error);
        }

        // A step, or a {"group": [step, ...], "times": n} unrolled in place (ADR-0019 §2).
        bool readHouseSteps(const JsonValue& value, std::vector<WorkHouseStep>& steps, JsonError& error) {
            std::vector<WorkHouseStep> group;
            std::uint8_t times = 1;
            if (const JsonValue groupValue = value.find("group"); groupValue.valid()) {
                std::vector<JsonValue> entries;
                if (!checkKeys(value, {"group", "times"}, error) ||
                    !readArray(groupValue, "'group'", entries, error) ||
                    !readIntegerMember(value, "times", times, error, std::uint8_t{1})) {
                    return false;
                }
                if (entries.empty()) {
                    error = groupValue.error("'group' must hold at least one step");
                    return false;
                }
                for (const JsonValue& entry : entries) {
                    if (!readHouseStep(entry, group.emplace_back(), error)) {
                        return false;
                    }
                }
            } else if (!readHouseStep(value, group.emplace_back(), error)) {
                return false;
            }
            if (steps.size() + group.size() * times > kMaxHouseSteps) {
                error =
                    value.error("a plan holds at most " + std::to_string(kMaxHouseSteps) + " house steps");
                return false;
            }
            for (std::uint8_t i = 0; i < times; ++i) {
                steps.insert(steps.end(), group.begin(), group.end());
            }
            return true;
        }

        bool readConsumes(const JsonValue& owner, std::vector<WorkConsume>& consumes, JsonError& error) {
            return readList(owner, "consumes", error, [&](const JsonValue& value) {
                WorkConsume consume;
                std::string_view ware;
                if (!expectObject(value, "a consumed ware", error) ||
                    !checkKeys(value, {"ware", "count"}, error) ||
                    !readKeyMember(value, "ware", ware, error)) {
                    return false;
                }
                consume.ware = ware;
                if (value.find("count").valid() &&
                    !readIntegerMember(value, "count", consume.count, error, std::uint8_t{1})) {
                    return false;
                }
                consumes.push_back(std::move(consume));
                return true;
            });
        }

        // The optional `oreArea` of a mine.
        bool readOreArea(const JsonValue& entry, HouseWorkPlan& plan, JsonError& error) {
            const JsonValue value = entry.find("oreArea");
            if (!value.valid()) {
                return true;
            }
            constexpr std::uint8_t kMaxSide = 31;
            // DepositResource without Stone, in order.
            constexpr std::array<std::string_view, 3> kOreNames{"coal", "iron", "gold"};
            std::uint8_t ore = 0;
            OreArea area;
            if (!plan.fieldWork.empty()) {
                error = value.error("'oreArea' cannot go with 'fieldWork'");
                return false;
            }
            if (!expectObject(value, "'oreArea'", error) ||
                !checkKeys(value, {"ore", "left", "top", "right", "bottom"}, error) ||
                !readNameMember(value, "ore", kOreNames, ore, error) ||
                !readIntegerMember(value, "left", area.left, error, std::uint8_t{0}, kMaxSide) ||
                !readIntegerMember(value, "top", area.top, error, std::uint8_t{0}, kMaxSide) ||
                !readIntegerMember(value, "right", area.right, error, std::uint8_t{0}, kMaxSide) ||
                !readIntegerMember(value, "bottom", area.bottom, error, std::uint8_t{0}, kMaxSide)) {
                return false;
            }
            area.ore = static_cast<DepositResource>(static_cast<std::uint8_t>(DepositResource::Coal) + ore);
            plan.oreArea = area;
            return true;
        }

        bool readPlan(const JsonValue& entry, HouseWorkPlan& plan, JsonError& error) {
            std::string_view house;
            if (!expectObject(entry, "a work plan", error) ||
                !checkKeys(entry,
                           {"house", "consumes", "produces", "recipes", "houseSteps", "fieldWork",
                            "fieldRange", "oreArea", "beasts"},
                           error) ||
                !readKeyMember(entry, "house", house, error)) {
                return false;
            }
            plan.house = house;
            const bool consumes = readConsumes(entry, plan.consumes, error);
            const bool produces = consumes && readList(entry, "produces", error, [&](const JsonValue& value) {
                                      std::string_view ware;
                                      if (!readString(value, "a produced ware", ware, error)) {
                                          return false;
                                      }
                                      plan.produces.emplace_back(ware);
                                      return true;
                                  });
            const bool recipes = produces && readList(entry, "recipes", error, [&](const JsonValue& value) {
                                     WorkRecipe recipe;
                                     std::string_view ware;
                                     if (!expectObject(value, "a recipe", error) ||
                                         !checkKeys(value, {"ware", "consumes"}, error) ||
                                         !readKeyMember(value, "ware", ware, error) ||
                                         !readConsumes(value, recipe.consumes, error)) {
                                         return false;
                                     }
                                     recipe.ware = ware;
                                     plan.recipes.push_back(std::move(recipe));
                                     return true;
                                 });
            const bool steps = recipes && readList(entry, "houseSteps", error, [&](const JsonValue& value) {
                                   return readHouseSteps(value, plan.houseSteps, error);
                               });
            const bool fieldWork =
                steps && readList(entry, "fieldWork", error, [&](const JsonValue& value) {
                    FieldWorkPlan work;
                    std::string_view product;
                    if (!expectObject(value, "a field work", error) ||
                        !checkKeys(value,
                                   {"kind", "workCycle", "beforeEffect", "afterWorkDelay", "product",
                                    "walkOut", "walkBack", "walkBackEmpty", "walkBackRetarget",
                                    "workAnimation", "workPhases"},
                                   error) ||
                        !readNameMember(value, "kind", kFieldKindNames, work.kind, error) ||
                        !readIntegerMember(value, "afterWorkDelay", work.afterWorkDelay, error)) {
                        return false;
                    }
                    if (const JsonValue phases = value.find("workPhases"); phases.valid()) {
                        if (value.find("workCycle").valid() || value.find("workAnimation").valid()) {
                            error = phases.error("'workPhases' excludes 'workCycle' and 'workAnimation'");
                            return false;
                        }
                        if (!readWorkPhases(phases, work.workPhases, error)) {
                            return false;
                        }
                    } else if (!readIntegerMember(value, "workCycle", work.workCycle, error,
                                                  std::uint8_t{1})) {
                        return false;
                    }
                    if (value.find("beforeEffect").valid() &&
                        !readIntegerMember(value, "beforeEffect", work.beforeEffect, error,
                                           std::uint8_t{1})) {
                        return false;
                    }
                    if (value.find("product").valid()) {
                        if (!readKeyMember(value, "product", product, error)) {
                            return false;
                        }
                        work.product = product;
                    }
                    if (!readHandLayer(value, "walkOut", work.walkOut, error)) {
                        return false;
                    }
                    work.walkBack = work.walkOut;
                    work.walkBackEmpty = work.walkOut;
                    work.walkBackRetarget = work.walkOut;
                    if (!readHandLayer(value, "walkBack", work.walkBack, error) ||
                        !readHandLayer(value, "walkBackEmpty", work.walkBackEmpty, error) ||
                        !readHandLayer(value, "walkBackRetarget", work.walkBackRetarget, error)) {
                        return false;
                    }
                    if (value.find("workAnimation").valid()) {
                        std::uint8_t animation = 0;
                        if (!readNameMember(value, "workAnimation", kWorkAnimationNames, animation, error)) {
                            return false;
                        }
                        work.workAnimation = kWorkAnimations.at(animation);
                    }
                    plan.fieldWork.push_back(std::move(work));
                    return true;
                });
            if (!(fieldWork &&
                  (plan.fieldWork.empty() ||
                   readIntegerMember(entry, "fieldRange", plan.fieldRange, error, std::uint8_t{1})) &&
                  readOreArea(entry, plan, error))) {
                return false;
            }
            const JsonValue beasts = entry.find("beasts");
            if (beasts.valid() && !readBool(beasts, "'beasts'", plan.beasts, error)) {
                return false;
            }
            if (plan.beasts &&
                (!plan.recipes.empty() || !plan.fieldWork.empty() || plan.oreArea || plan.produces.empty())) {
                error = beasts.error(
                    "'beasts' needs 'produces' and excludes 'recipes', 'fieldWork' and 'oreArea'");
                return false;
            }
            return true;
        }

        WorkPlansResult failure(JsonError error) {
            WorkPlansResult result;
            result.error = std::move(error);
            return result;
        }

        std::optional<std::uint8_t> wareId(const WareTable& wares, std::string_view key) {
            const auto id = wares.idOfKey(key);
            return id ? std::optional<std::uint8_t>(static_cast<std::uint8_t>(*id)) : std::nullopt;
        }

        // The ware keys a plan names, for the reference check.
        std::vector<std::string_view> planWareKeys(const HouseWorkPlan& plan) {
            std::vector<std::string_view> keys;
            for (const WorkConsume& consume : plan.consumes) {
                keys.push_back(consume.ware);
            }
            keys.insert(keys.end(), plan.produces.begin(), plan.produces.end());
            for (const WorkRecipe& recipe : plan.recipes) {
                keys.push_back(recipe.ware);
                for (const WorkConsume& consume : recipe.consumes) {
                    keys.push_back(consume.ware);
                }
            }
            for (const FieldWorkPlan& work : plan.fieldWork) {
                if (!work.product.empty()) {
                    keys.push_back(work.product);
                }
            }
            return keys;
        }

    }

    const HouseWorkPlan* WorkPlanTable::find(std::string_view house) const noexcept {
        const auto found = std::ranges::find(plans, house, &HouseWorkPlan::house);
        return found == plans.end() ? nullptr : &*found;
    }

    WorkPlansResult parseWorkPlans(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue plansValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"plans"}, error) ||
            !requireMember(root, "plans", plansValue, error) ||
            !readArray(plansValue, "'plans'", entries, error)) {
            return failure(std::move(error));
        }
        WorkPlansResult result;
        for (const JsonValue& entry : entries) {
            if (!readPlan(entry, result.table.plans.emplace_back(), error)) {
                return failure(std::move(error));
            }
            const std::string& house = result.table.plans.back().house;
            if (std::ranges::count(result.table.plans, house, &HouseWorkPlan::house) > 1) {
                return failure(entry.error("house '" + house + "' has two work plans"));
            }
        }
        return result;
    }

    WorkPlansResult readWorkPlans(const std::filesystem::path& path) {
        WorkPlansResult result;
        if (const auto text = readTextFile(path)) {
            result = parseWorkPlans(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    std::string checkWorkPlanReferences(const WorkPlanTable& plans, const HouseTypeTable& houses,
                                        const WareTable& wares) {
        for (const HouseWorkPlan& plan : plans.plans) {
            if (std::ranges::none_of(houses.types,
                                     [&](const auto& type) { return type.key == plan.house; })) {
                return "work plan for unknown house '" + plan.house + "'";
            }
            for (const std::string_view key : planWareKeys(plan)) {
                if (!wares.idOfKey(key)) {
                    return "work plan of '" + plan.house + "' uses unknown ware '" + std::string(key) + "'";
                }
            }
        }
        return {};
    }

    HouseEconomyResult houseEconomyTable(const HouseTypeTable& houses, const HouseDatFile& file,
                                         const WareTable& wares, const UnitTypeTable& units,
                                         const WorkPlanTable& plans) {
        HouseEconomyResult result;
        for (const HouseTypeDefinition& type : houses.types) {
            HouseEconomy economy;
            const HouseDatRecord* record = type.scriptId < file.records.size() && file.records[type.scriptId]
                                               ? &*file.records[type.scriptId]
                                               : nullptr;
            if (type.cost) {
                economy.cost = *type.cost;
            } else if (record != nullptr) {
                economy.cost = {record->woodCost, record->stoneCost};
            } else {
                result.error = "house '" + type.key + "' has no build cost in houses.json or houses.dat";
                return result;
            }
            if (record != nullptr) {
                economy.resProduction = type.overrides.resProduction.value_or(record->resProductionX);
                economy.workerRest = type.overrides.workerRest.value_or(record->workerRest);
                for (std::size_t i = 0; i < economy.workFrames.size(); ++i) {
                    economy.workFrames[i] = static_cast<std::uint8_t>(record->anims[i].count); // Work1..Work5
                }
            }
            const auto resolve = [&](const std::string& key, std::vector<std::uint8_t>& ids) {
                const auto id = wareId(wares, key);
                if (id) {
                    ids.push_back(*id);
                } else {
                    result.error = "house '" + type.key + "' uses unknown ware '" + key + "'";
                }
                return id.has_value();
            };
            if (!std::ranges::all_of(type.inputs,
                                     [&](const std::string& key) { return resolve(key, economy.inputs); }) ||
                !std::ranges::all_of(type.outputs,
                                     [&](const std::string& key) { return resolve(key, economy.outputs); })) {
                return result;
            }
            if (!type.worker.empty()) {
                const auto unit = std::ranges::find(units.types, type.worker, &UnitTypeDefinition::key);
                if (unit == units.types.end()) {
                    result.error = "house '" + type.key + "' has unknown worker '" + type.worker + "'";
                    return result;
                }
                if (type.workerPost) {
                    economy.worker = unit->id;
                } else {
                    economy.resident = unit->id;
                }
            }
            // A plan takes only from the house's inputs and makes only its outputs.
            const auto consume = [&](const WorkConsume& input, std::vector<WareAmount>& amounts) {
                std::vector<std::uint8_t> id;
                if (!resolve(input.ware, id)) {
                    return false;
                }
                if (std::ranges::find(economy.inputs, id.front()) == economy.inputs.end()) {
                    result.error =
                        "house '" + type.key + "' consumes '" + input.ware + "', not one of its inputs";
                    return false;
                }
                amounts.push_back({id.front(), input.count});
                return true;
            };
            const auto outputSlot = [&](const std::string& key) -> std::optional<std::size_t> {
                std::vector<std::uint8_t> id;
                if (!resolve(key, id)) {
                    return std::nullopt;
                }
                const auto found = std::ranges::find(economy.outputs, id.front());
                if (found == economy.outputs.end()) {
                    result.error = "house '" + type.key + "' makes '" + key + "', not one of its outputs";
                    return std::nullopt;
                }
                return static_cast<std::size_t>(found - economy.outputs.begin());
            };
            const HouseWorkPlan* plan = plans.find(type.key);
            if (type.orders && (plan == nullptr || !plan->consumes.empty() || !plan->produces.empty() ||
                                plan->recipes.size() != economy.outputs.size())) {
                result.error =
                    "order house '" + type.key + "' needs one recipe per output and no consumes or produces";
                return result;
            }
            if (!type.orders && plan != nullptr && !plan->recipes.empty()) {
                result.error = "house '" + type.key + "' has recipes but takes no orders";
                return result;
            }
            if (plan != nullptr) {
                // One recipe per output: as many recipes as outputs, none twice, so every slot gets one.
                economy.recipes.resize(plan->recipes.size());
                for (const WorkRecipe& recipe : plan->recipes) {
                    const auto slot = outputSlot(recipe.ware);
                    if (!slot) {
                        return result;
                    }
                    if (std::ranges::count(plan->recipes, recipe.ware, &WorkRecipe::ware) > 1) {
                        result.error = "house '" + type.key + "' has two recipes for '" + recipe.ware + "'";
                        return result;
                    }
                    for (const WorkConsume& input : recipe.consumes) {
                        if (!consume(input, economy.recipes[*slot])) {
                            return result;
                        }
                    }
                }
                for (const WorkConsume& input : plan->consumes) {
                    if (!consume(input, economy.consumes)) {
                        return result;
                    }
                }
                for (const std::string& key : plan->produces) {
                    const auto slot = outputSlot(key);
                    if (!slot) {
                        return result;
                    }
                    economy.produces.push_back(economy.outputs[*slot]);
                }
                economy.houseSteps = plan->houseSteps;
                economy.fieldRange = plan->fieldRange;
                economy.oreArea = plan->oreArea;
                economy.beasts = plan->beasts;
                for (const FieldWorkPlan& work : plan->fieldWork) {
                    FieldWork field{work.kind,          work.beforeEffect,     work.afterWorkDelay,
                                    std::nullopt,       work.walkOut,          work.walkBack,
                                    work.walkBackEmpty, work.walkBackRetarget, work.workPhases};
                    if (field.phases.empty()) {
                        field.phases.push_back({.animation = work.workAnimation, .cycles = work.workCycle});
                    }
                    if (!work.product.empty()) {
                        std::vector<std::uint8_t> id;
                        if (!resolve(work.product, id)) {
                            return result;
                        }
                        field.product = id.front();
                    }
                    economy.fieldWork.push_back(field);
                }
            }
            result.houses.push_back(std::move(economy));
        }
        return result;
    }

}
