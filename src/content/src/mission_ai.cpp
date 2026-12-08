#include <kr/content/mission_ai.hpp>
#include <kr/sim/direction.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace kr::content {

    namespace {

        [[nodiscard]] std::optional<std::uint16_t> toU16(std::optional<std::int32_t> value) {
            if (!value || *value < 0 || *value > std::numeric_limits<std::uint16_t>::max()) {
                return std::nullopt;
            }
            return static_cast<std::uint16_t>(*value);
        }

        [[nodiscard]] bool isGroupType(std::optional<std::int32_t> value) {
            return value && *value >= 0 && static_cast<std::size_t>(*value) < data::kUnitGroupTypeCount;
        }

        // One SET_AI_ATTACK field into the pending record. A missing or out-of-range value leaves the field
        // as it was; RANGE is dropped (Remake never reads it).
        void readAttackField(const data::MissionCommand& command, const sim::Terrain& terrain,
                             data::AiAttack& attack) {
            const std::string_view field = command.text;
            const std::optional<std::int32_t> value = command.param(1);
            if (field == "TYPE") {
                // 0 is TSK's repeating attack, 2 TPR's, 1 the once-attack of both.
                if (value && *value >= 0 && *value <= 2) {
                    attack.type = *value == 1 ? data::AiAttackType::Once : data::AiAttackType::Repeating;
                }
            } else if (field == "TOTAL_AMOUNT") {
                if (const auto total = toU16(value)) {
                    attack.total = *total;
                }
            } else if (field == "COUNTER") {
                if (value && *value >= 0) {
                    attack.counter = static_cast<std::uint32_t>(*value);
                }
            } else if (field == "TROUP_AMOUNT") {
                const auto amount = toU16(command.param(2));
                if (isGroupType(value) && amount) {
                    attack.groupAmounts[static_cast<std::size_t>(*value)] = *amount;
                }
            } else if (field == "TARGET") {
                if (value && *value >= 0 && static_cast<std::size_t>(*value) < data::kAiAttackTargetCount) {
                    attack.target = static_cast<data::AiAttackTarget>(*value);
                }
            } else if (field == "POSITION") {
                const std::optional<std::int32_t> y = command.param(2);
                if (value && y && terrain.containsTile(*value, *y)) {
                    attack.x = static_cast<std::uint16_t>(*value);
                    attack.y = static_cast<std::uint16_t>(*y);
                }
            } else if (field == "TAKEALL") {
                attack.takeAll = true;
            }
        }

        // One SET_AI_CHARACTER field the classic AI reads; the rest (RECRUTS, CONSTRUCTORS, ...) come
        // with the slices that use them. An equip rate outside 0..65535 is ignored where Remake would
        // truncate it to its Word; any MAX_SOLDIER is kept, as in Remake.
        void readCharacterField(const data::MissionCommand& command, data::AiSetup& setup) {
            const std::string_view field = command.text;
            const std::optional<std::int32_t> value = command.param(1);
            if (field == "TROUP_PARAM") {
                const auto size = toU16(command.param(2));
                const auto perRow = toU16(command.param(3));
                if (isGroupType(value) && size && perRow) {
                    setup.troops[static_cast<std::size_t>(*value)] = {.groupSize = *size,
                                                                      .unitsPerRow = *perRow};
                }
            } else if (field == "EQUIP_RATE") {
                if (const auto rate = toU16(value)) {
                    setup.equipRateIron = *rate;
                    setup.equipRateLeather = *rate;
                }
            } else if (field == "EQUIP_RATE_IRON") {
                if (const auto rate = toU16(value)) {
                    setup.equipRateIron = *rate;
                }
            } else if (field == "EQUIP_RATE_LEATHER") {
                if (const auto rate = toU16(value)) {
                    setup.equipRateLeather = *rate;
                }
            } else if (field == "MAX_SOLDIER") {
                if (value) {
                    setup.maxSoldiers = *value;
                }
            }
        }

    }

    MissionAiSetups readAiSetups(std::span<const data::MissionCommand> commands,
                                 const sim::Terrain& terrain) {
        // Settings land on every hand; only the SET_AI_PLAYER ones are kept at the end.
        std::array<data::AiSetup, kMaxPlayers> setups{};
        std::array<bool, kMaxPlayers> isAi{};
        std::optional<std::size_t> current; // SET_CURR_PLAYER; commands before it have no hand
        // One pending record for the whole script, as in Remake: COPY_AI_ATTACK does not reset it and
        // SET_CURR_PLAYER does not either, so fields carry over to the next attack, even another hand's.
        data::AiAttack pendingAttack;

        const auto inRange = [](std::optional<std::int32_t> hand) {
            return hand && *hand >= 0 && static_cast<std::size_t>(*hand) < kMaxPlayers;
        };
        const auto onMap = [&terrain](std::optional<std::int32_t> x, std::optional<std::int32_t> y) {
            return x && y && terrain.containsTile(*x, *y);
        };

        for (const data::MissionCommand& command : commands) {
            const std::string_view name = command.name;
            if (name == "SET_CURR_PLAYER") {
                // Out of range keeps the previous hand, as in the terrain import.
                if (inRange(command.param(0))) {
                    current = static_cast<std::size_t>(*command.param(0));
                }
                continue;
            }
            if (name == "SET_AI_PLAYER") {
                // Remake: a parameter outside the hands means the current hand.
                if (inRange(command.param(0))) {
                    isAi[static_cast<std::size_t>(*command.param(0))] = true;
                } else if (current) {
                    isAi[*current] = true;
                }
                continue;
            }
            if (!current) {
                continue;
            }
            data::AiSetup& setup = setups[*current];
            if (name == "SET_AI_START_POSITION") {
                if (onMap(command.param(0), command.param(1))) {
                    setup.startX = static_cast<std::uint16_t>(*command.param(0));
                    setup.startY = static_cast<std::uint16_t>(*command.param(1));
                }
            } else if (name == "SET_AI_CHARACTER") {
                readCharacterField(command, setup);
            } else if (name == "SET_AI_ARMY_TYPE") {
                const std::optional<std::int32_t> type = command.param(0);
                if (type && *type >= 0 && static_cast<std::size_t>(*type) < data::kAiArmyTypeCount) {
                    setup.armyType = static_cast<data::AiArmyType>(*type);
                }
            } else if (name == "SET_AI_NO_BUILD") {
                setup.noBuild = true;
            } else if (name == "SET_AI_DEFENSE") {
                // x y dir group radius type. The direction is the script's 0..7 (N clockwise to NW), the
                // same numbering SET_GROUP casts to sim::Direction.
                const auto direction = command.param(2);
                const auto radius = toU16(command.param(4).value_or(0));
                const std::int32_t line = command.param(5).value_or(0);
                if (onMap(command.param(0), command.param(1)) && direction && *direction >= 0 &&
                    *direction < sim::kDirectionCount && isGroupType(command.param(3)) && radius &&
                    (line == 0 || line == 1)) {
                    setup.defence.push_back({.x = static_cast<std::uint16_t>(*command.param(0)),
                                             .y = static_cast<std::uint16_t>(*command.param(1)),
                                             .direction = static_cast<std::uint8_t>(*direction),
                                             .groupType = static_cast<data::UnitGroupType>(*command.param(3)),
                                             .radius = *radius,
                                             .backLine = line == 1});
                }
            } else if (name == "SET_AI_ATTACK") {
                readAttackField(command, terrain, pendingAttack);
            } else if (name == "COPY_AI_ATTACK") {
                setup.attacks.push_back(pendingAttack);
            } else if (name == "CLEAR_AI_ATTACK") {
                pendingAttack = {};
            }
        }

        MissionAiSetups result{};
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (isAi[hand]) {
                result[hand] = std::move(setups[hand]);
            }
        }
        return result;
    }

}
