#include "json_fields.hpp"

#include <kr/data/movement_rules.hpp>

#include <algorithm>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace kr::data {

    using namespace json_fields;

    namespace {

        constexpr std::uint16_t kMaxTicks = 10000;
        constexpr std::uint16_t kMaxStallTicks = 60000;
        constexpr std::uint16_t kMaxWait = 1000;
        constexpr std::uint16_t kMaxPathCost = 10000;
        constexpr std::int32_t kMaxWeight = 1000000;

        bool readSection(const JsonValue& root, std::string_view key,
                         std::initializer_list<std::string_view> keys, JsonValue& out, JsonError& error) {
            return requireMember(root, key, out, error) && expectObject(out, inQuotes(key), error) &&
                   checkKeys(out, keys, error);
        }

        bool readSpeed(const JsonValue& root, SpeedRules& rules, JsonError& error) {
            JsonValue s;
            return readSection(root, "speed", {"divisor", "diagonalPercent", "stormPercent"}, s, error) &&
                   readIntegerMember(s, "divisor", rules.divisor, error, std::uint16_t{1},
                                     std::uint16_t{1000}) &&
                   readIntegerMember(s, "diagonalPercent", rules.diagonalPercent, error, std::uint16_t{100},
                                     std::uint16_t{200}) &&
                   readIntegerMember(s, "stormPercent", rules.stormPercent, error, std::uint16_t{100},
                                     std::uint16_t{400});
        }

        bool readPathCost(const JsonValue& root, PathCostRules& rules, JsonError& error) {
            JsonValue s;
            if (!readSection(root, "pathCost", {"straight", "diagonal", "unit", "locked", "offRoad"}, s,
                             error) ||
                !readIntegerMember(s, "straight", rules.straight, error, std::uint16_t{1},
                                   std::uint16_t{1000}) ||
                !readIntegerMember(s, "diagonal", rules.diagonal, error, rules.straight,
                                   static_cast<std::uint16_t>(2 * rules.straight)) ||
                !readIntegerMember(s, "unit", rules.unit, error, std::uint16_t{0}, kMaxPathCost) ||
                !readIntegerMember(s, "locked", rules.locked, error, std::uint16_t{0}, kMaxPathCost)) {
                return false;
            }
            return readIntegerMember(s, "offRoad", rules.offRoad, error, std::uint16_t{0}, kMaxPathCost);
        }

        bool readThreshold(const JsonValue& section, std::string_view key, RepeatingThreshold& out,
                           JsonError& error) {
            JsonValue value;
            return readSection(section, key, {"after", "every"}, value, error) &&
                   readIntegerMember(value, "after", out.after, error, std::uint16_t{0}, kMaxWait) &&
                   readIntegerMember(value, "every", out.every, error, std::uint16_t{1}, kMaxWait);
        }

        bool readInteraction(const JsonValue& root, InteractionRules& rules, JsonError& error) {
            JsonValue s;
            constexpr auto kZero = std::uint16_t{0};
            return readSection(root, "interaction",
                               {"exchange", "push", "pushed", "dodge", "avoid", "sideStep", "waiting"}, s,
                               error) &&
                   readIntegerMember(s, "exchange", rules.exchange, error, kZero, kMaxWait) &&
                   readIntegerMember(s, "push", rules.push, error, kZero, kMaxWait) &&
                   readIntegerMember(s, "pushed", rules.pushed, error, kZero, kMaxWait) &&
                   readThreshold(s, "dodge", rules.dodge, error) &&
                   readThreshold(s, "avoid", rules.avoid, error) &&
                   readThreshold(s, "sideStep", rules.sideStep, error) &&
                   readIntegerMember(s, "waiting", rules.waiting, error, kZero, kMaxWait);
        }

        bool readOutOfTheWay(const JsonValue& root, OutOfTheWayRules& rules, JsonError& error) {
            JsonValue s;
            constexpr auto kZero = std::int32_t{0};
            return readSection(root, "outOfTheWay", {"free", "pushable", "jam", "random", "badExchangeJam"},
                               s, error) &&
                   readIntegerMember(s, "free", rules.free, error, kZero, kMaxWeight) &&
                   readIntegerMember(s, "pushable", rules.pushable, error, kZero, kMaxWeight) &&
                   readIntegerMember(s, "jam", rules.jam, error, kZero, kMaxWeight) &&
                   readIntegerMember(s, "random", rules.random, error, kZero, kMaxWeight) &&
                   readIntegerMember(s, "badExchangeJam", rules.badExchangeJam, error);
        }

        bool readJam(const JsonValue& root, JamRules& rules, JsonError& error) {
            JsonValue s;
            return readSection(root, "jam", {"perPush", "decay", "period", "max"}, s, error) &&
                   readIntegerMember(s, "perPush", rules.perPush, error) &&
                   readIntegerMember(s, "decay", rules.decay, error) &&
                   readIntegerMember(s, "period", rules.period, error, std::uint16_t{1}, kMaxTicks) &&
                   readIntegerMember(s, "max", rules.max, error, std::uint8_t{1});
        }

        bool readWalk(const JsonValue& root, WalkRules& rules, JsonError& error) {
            JsonValue s;
            return readSection(root, "walk", {"followNodesDivisor", "attackHouseRetry", "closestTileDepth"},
                               s, error) &&
                   readIntegerMember(s, "followNodesDivisor", rules.followNodesDivisor, error,
                                     std::uint8_t{1}) &&
                   readIntegerMember(s, "attackHouseRetry", rules.attackHouseRetry, error, std::uint16_t{1},
                                     kMaxTicks) &&
                   readIntegerMember(s, "closestTileDepth", rules.closestTileDepth, error, std::uint16_t{1},
                                     std::uint16_t{4096});
        }

        bool readGroup(const JsonValue& root, GroupRules& rules, JsonError& error) {
            JsonValue s;
            return readSection(root, "group",
                               {"orderDoneEvery", "fightCheckEvery", "pushbackPerMember100",
                                "pushbackExponent100", "turnStay", "exactAssignmentMax", "greedySwapPasses"},
                               s, error) &&
                   readIntegerMember(s, "orderDoneEvery", rules.orderDoneEvery, error, std::uint8_t{1}) &&
                   readIntegerMember(s, "fightCheckEvery", rules.fightCheckEvery, error, std::uint8_t{1}) &&
                   readIntegerMember(s, "pushbackPerMember100", rules.pushbackPerMember100, error,
                                     std::uint16_t{0}, kMaxTicks) &&
                   readIntegerMember(s, "pushbackExponent100", rules.pushbackExponent100, error,
                                     std::uint16_t{100}, std::uint16_t{200}) &&
                   readIntegerMember(s, "turnStay", rules.turnStay, error, std::uint16_t{1}, kMaxTicks) &&
                   readIntegerMember(s, "exactAssignmentMax", rules.exactAssignmentMax, error,
                                     std::uint8_t{0}, std::uint8_t{64}) &&
                   readIntegerMember(s, "greedySwapPasses", rules.greedySwapPasses, error);
        }

        bool readAnimal(const JsonValue& root, AnimalRules& rules, JsonError& error) {
            JsonValue s;
            if (!readSection(root, "animal",
                             {"initialStay", "turnRange", "sideWeight", "otherWeight", "stuckTicks"}, s,
                             error) ||
                !readIntegerMember(s, "initialStay", rules.initialStay, error, std::uint16_t{1}, kMaxTicks) ||
                !readIntegerMember(s, "turnRange", rules.turnRange, error, std::uint8_t{1}) ||
                !readIntegerMember(s, "sideWeight", rules.sideWeight, error) ||
                !readIntegerMember(s, "otherWeight", rules.otherWeight, error) ||
                !readIntegerMember(s, "stuckTicks", rules.stuckTicks, error, std::uint16_t{1},
                                   std::uint16_t{60000})) {
                return false;
            }
            // Steer draws a direction from these weights, so they cannot all be zero.
            if (rules.sideWeight == 0 && rules.otherWeight == 0) {
                error = s.find("otherWeight").error("'sideWeight' and 'otherWeight' cannot both be 0");
                return false;
            }
            return true;
        }

        bool readFlagMember(const JsonValue& object, std::string_view key, bool& out, JsonError& error) {
            JsonValue value;
            return requireMember(object, key, value, error) && readBool(value, inQuotes(key), out, error);
        }

        bool readAlternative(const JsonValue& root, AlternativeRules& rules, JsonError& error) {
            JsonValue s;
            return readSection(root, "alternative",
                               {"orderDoneEvery", "laneOffPenalty", "laneWidth", "leaderSwapAfter",
                                "rowDepartGap", "leaderExtraCorrections", "swapStanding", "shieldLeader",
                                "rowDepart", "lanes", "inexactTargets", "leaderFinish"},
                               s, error) &&
                   readIntegerMember(s, "orderDoneEvery", rules.orderDoneEvery, error, std::uint8_t{1}) &&
                   readIntegerMember(s, "laneOffPenalty", rules.laneOffPenalty, error, std::uint16_t{0},
                                     kMaxPathCost) &&
                   readIntegerMember(s, "laneWidth", rules.laneWidth, error) &&
                   readIntegerMember(s, "leaderSwapAfter", rules.leaderSwapAfter, error, std::uint16_t{0},
                                     kMaxWait) &&
                   readIntegerMember(s, "rowDepartGap", rules.rowDepartGap, error, std::uint8_t{1}) &&
                   readIntegerMember(s, "leaderExtraCorrections", rules.leaderExtraCorrections, error) &&
                   readFlagMember(s, "swapStanding", rules.swapStanding, error) &&
                   readFlagMember(s, "shieldLeader", rules.shieldLeader, error) &&
                   readFlagMember(s, "rowDepart", rules.rowDepart, error) &&
                   readFlagMember(s, "lanes", rules.lanes, error) &&
                   readFlagMember(s, "inexactTargets", rules.inexactTargets, error) &&
                   readFlagMember(s, "leaderFinish", rules.leaderFinish, error);
        }

        bool readFlow(const JsonValue& root, FlowRules& rules, JsonError& error) {
            JsonValue s;
            constexpr auto kOne = std::uint16_t{1};
            return readSection(root, "flow",
                               {"orderDoneEvery", "corridorHalfWidth", "formationMargin", "noReturnTicks",
                                "strangerWaitTicks", "detourCommitTicks", "detourNodeLimit", "stallTicks"},
                               s, error) &&
                   readIntegerMember(s, "orderDoneEvery", rules.orderDoneEvery, error, std::uint8_t{1}) &&
                   readIntegerMember(s, "corridorHalfWidth", rules.corridorHalfWidth, error) &&
                   readIntegerMember(s, "formationMargin", rules.formationMargin, error) &&
                   readIntegerMember(s, "noReturnTicks", rules.noReturnTicks, error, std::uint16_t{0},
                                     kMaxTicks) &&
                   readIntegerMember(s, "strangerWaitTicks", rules.strangerWaitTicks, error, kOne,
                                     kMaxTicks) &&
                   readIntegerMember(s, "detourCommitTicks", rules.detourCommitTicks, error, kOne,
                                     kMaxTicks) &&
                   readIntegerMember(s, "detourNodeLimit", rules.detourNodeLimit, error, kOne) &&
                   readIntegerMember(s, "stallTicks", rules.stallTicks, error, kOne, kMaxStallTicks);
        }

        MovementRulesResult failure(JsonError error) {
            MovementRulesResult result;
            result.error = std::move(error);
            return result;
        }

        // numerator / denominator rounded half to even (Delphi Round); both positive.
        std::uint32_t roundHalfEven(std::uint32_t numerator, std::uint32_t denominator) noexcept {
            const std::uint32_t quotient = numerator / denominator;
            const std::uint32_t twiceRemainder = 2 * (numerator % denominator);
            if (twiceRemainder > denominator || (twiceRemainder == denominator && quotient % 2 == 1)) {
                return quotient + 1;
            }
            return quotient;
        }

        // A step of 0 ticks would never let `step == stepTotal > 0` mark an arrival.
        std::uint16_t ticks(std::uint32_t numerator, std::uint32_t denominator) noexcept {
            const std::uint32_t rounded = roundHalfEven(numerator, denominator);
            return static_cast<std::uint16_t>(
                std::clamp<std::uint32_t>(rounded, 1, std::numeric_limits<std::uint16_t>::max()));
        }

    }

    MovementRulesResult parseMovementRules(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        MovementRulesResult result;
        MovementRules& rules = result.rules;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root,
                       {"speed", "pathCost", "interaction", "outOfTheWay", "jam", "walk", "group", "animal",
                        "alternative", "flow"},
                       error) ||
            !readSpeed(root, rules.speed, error) || !readPathCost(root, rules.pathCost, error) ||
            !readInteraction(root, rules.interaction, error) ||
            !readOutOfTheWay(root, rules.outOfTheWay, error) || !readJam(root, rules.jam, error) ||
            !readWalk(root, rules.walk, error) || !readGroup(root, rules.group, error) ||
            !readAnimal(root, rules.animal, error) || !readAlternative(root, rules.alternative, error) ||
            !readFlow(root, rules.flow, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    MovementRulesResult readMovementRules(const std::filesystem::path& path) {
        MovementRulesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMovementRules(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    StepTicks stepTicksOf(const SpeedRules& rules, std::int16_t speed) noexcept {
        if (speed <= 0 || rules.divisor == 0 || rules.stormPercent == 0) {
            return {};
        }
        const auto s = static_cast<std::uint32_t>(speed);
        const std::uint32_t diagonalDistance = std::uint32_t{rules.divisor} * rules.diagonalPercent;
        const std::uint32_t stormSpeed = std::uint32_t{rules.stormPercent} * s;
        return {.straight = ticks(rules.divisor, s),
                .diagonal = ticks(diagonalDistance, 100 * s),
                .stormStraight = ticks(std::uint32_t{rules.divisor} * 100, stormSpeed),
                .stormDiagonal = ticks(diagonalDistance, stormSpeed)};
    }

    std::vector<StepTicks> stepTicksTable(const SpeedRules& rules, std::span<const UnitStats> stats) {
        std::vector<StepTicks> table;
        table.reserve(stats.size());
        for (const UnitStats& entry : stats) {
            table.push_back(stepTicksOf(rules, entry.speed));
        }
        return table;
    }

}
