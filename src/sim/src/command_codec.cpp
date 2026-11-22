#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/data/ware_distribution.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/house.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

        template <class> constexpr bool kAlwaysFalse = false;

        // The smallest encoded command is OrderGroupHalt: u8 hand, u8 alternative index, and the group id as
        // two u32. A count above remaining / this cannot be satisfied by the input.
        constexpr std::size_t kMinEncodedCommandBytes = 10;

        // One description per alternative for both directions, like the state archives.
        template <class Ar, class C> void visitCommand(Ar& ar, C& command) {
            using T = std::remove_const_t<C>;
            if constexpr (std::is_same_v<T, SetVertexHeight>) {
                ar.value(command.x);
                ar.value(command.y);
                ar.value(command.height);
            } else if constexpr (std::is_same_v<T, AdjustVertexHeight>) {
                ar.value(command.x);
                ar.value(command.y);
                ar.value(command.delta);
            } else if constexpr (std::is_same_v<T, SetVertexKind>) {
                ar.value(command.x);
                ar.value(command.y);
                ar.value(command.kind);
            } else if constexpr (std::is_same_v<T, OrderGroupWalk>) {
                EntityId<Group>::visit(ar, command.group);
                ar.value(command.tile.x);
                ar.value(command.tile.y);
                bool hasDirection = command.direction.has_value();
                Direction direction = command.direction.value_or(Direction::N);
                ar.value(hasDirection);
                ar.value(direction);
                ar.check(hasDirection || direction == Direction::N);
                if constexpr (Ar::kLoading) {
                    command.direction = hasDirection ? std::optional{direction} : std::nullopt;
                }
            } else if constexpr (std::is_same_v<T, OrderGroupHalt>) {
                EntityId<Group>::visit(ar, command.group);
            } else if constexpr (std::is_same_v<T, OrderGroupFormation>) {
                EntityId<Group>::visit(ar, command.group);
                ar.value(command.turnSteps);
                ar.value(command.rowDelta);
            } else if constexpr (std::is_same_v<T, OrderGroupAttackUnit>) {
                EntityId<Group>::visit(ar, command.group);
                EntityId<Unit>::visit(ar, command.target);
            } else if constexpr (std::is_same_v<T, OrderGroupAttackHouse>) {
                EntityId<Group>::visit(ar, command.group);
                EntityId<House>::visit(ar, command.house);
            } else if constexpr (std::is_same_v<T, OrderGroupStorm>) {
                EntityId<Group>::visit(ar, command.group);
            } else if constexpr (std::is_same_v<T, PlaceHousePlan>) {
                ar.value(command.type);
                ar.value(command.x);
                ar.value(command.y);
            } else if constexpr (std::is_same_v<T, RemoveHousePlan> || std::is_same_v<T, RemoveFieldPlan>) {
                ar.value(command.tile.x);
                ar.value(command.tile.y);
            } else if constexpr (std::is_same_v<T, AddFieldPlan>) {
                ar.value(command.kind);
                ar.value(command.tile.x);
                ar.value(command.tile.y);
            } else if constexpr (std::is_same_v<T, SetRepair>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.on);
            } else if constexpr (std::is_same_v<T, DemolishHouse>) {
                EntityId<House>::visit(ar, command.house);
            } else if constexpr (std::is_same_v<T, SetWareOrder>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.slot);
                ar.value(command.delta);
            } else if constexpr (std::is_same_v<T, SchoolEnqueue>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.unitType);
                ar.value(command.count);
                ar.value(command.moveTo);
                ar.check(command.moveTo <= 2);
            } else if constexpr (std::is_same_v<T, SetUnitChoice>) {
                ar.value(command.building);
                ar.value(command.unitType);
                ar.check(command.building <= UnitChooser::Barracks);
            } else if constexpr (std::is_same_v<T, SchoolRemove>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.slot);
                ar.value(command.andFollowing);
                ar.check(command.slot < kSchoolQueueSlots);
            } else if constexpr (std::is_same_v<T, SchoolMove>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.from);
                ar.value(command.to);
                ar.check(command.from < kSchoolQueueSlots && command.to < command.from);
            } else if constexpr (std::is_same_v<T, EquipWarriors>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.unitType);
                ar.value(command.count);
            } else if constexpr (std::is_same_v<T, SetRallyPoint>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.tile.x);
                ar.value(command.tile.y);
            } else if constexpr (std::is_same_v<T, OrderGroupFeed>) {
                EntityId<Group>::visit(ar, command.group);
            } else if constexpr (std::is_same_v<T, SetMarketWares>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.side);
                ar.value(command.ware);
                ar.check(command.side <= MarketSide::To);
                ar.check(command.ware < kWareCount || command.ware == kNoWare);
            } else if constexpr (std::is_same_v<T, SetMarketAmount>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.delta);
            } else if constexpr (std::is_same_v<T, SetDeliveryMode>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.mode);
                ar.check(command.mode <= DeliveryMode::TakeOut);
            } else if constexpr (std::is_same_v<T, SetHouseAccept>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.ware);
                ar.value(command.accept);
                ar.value(command.all);
                ar.check(command.ware < kWareCount);
            } else if constexpr (std::is_same_v<T, SetBarracksRecruitAccept>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.accept);
            } else if constexpr (std::is_same_v<T, SetWareDistribution>) {
                ar.value(command.ware);
                ar.value(command.house);
                ar.value(command.value);
                // The table is data the codec cannot see; World::apply bounds the slot against it and drops
                // a value out of range, as the script actions do.
                ar.check(command.ware < data::kDistributionRows && command.house < data::kDistributionSlots);
            } else if constexpr (std::is_same_v<T, SetClosedForWorker>) {
                EntityId<House>::visit(ar, command.house);
            } else if constexpr (std::is_same_v<T, SetHouseTakeOut>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.ware);
                ar.value(command.allow);
                ar.value(command.all);
                ar.check(command.ware < kWareCount);
            } else if constexpr (std::is_same_v<T, SetWoodcutterMode>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.mode);
                ar.check(command.mode <= WoodcutterMode::PlantOnly);
            } else if constexpr (std::is_same_v<T, OrderGroupSplit>) {
                EntityId<Group>::visit(ar, command.group);
                ar.value(command.single);
            } else if constexpr (std::is_same_v<T, OrderGroupLink>) {
                EntityId<Group>::visit(ar, command.group);
                EntityId<Group>::visit(ar, command.target);
            } else {
                static_assert(kAlwaysFalse<T>, "visitCommand: a Command alternative without an encoding");
            }
        }

        template <std::size_t... Index>
        bool emplaceAlternative(Command& command, std::size_t index, std::index_sequence<Index...> /*all*/) {
            return ((index == Index ? (command.emplace<Index>(), true) : false) || ...);
        }

    }

    std::vector<std::byte> encodeCommands(std::span<const IssuedCommand> commands) {
        core::BinaryWriter writer;
        core::SaveArchive ar(writer);
        ar.count(static_cast<std::uint32_t>(commands.size()), std::numeric_limits<std::uint32_t>::max());
        for (const IssuedCommand& issued : commands) {
            ar.value(issued.hand);
            ar.value(static_cast<std::uint8_t>(issued.command.index()));
            std::visit([&ar](const auto& command) { visitCommand(ar, command); }, issued.command);
        }
        return writer.takeBuffer();
    }

    std::optional<std::vector<IssuedCommand>> decodeCommands(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        core::LoadArchive ar(reader);
        std::uint32_t count = 0;
        // Bounded by the bytes left, so the reserve stays proportional to the input.
        ar.count(count, std::numeric_limits<std::uint32_t>::max());
        std::vector<IssuedCommand> commands;
        commands.reserve(std::min<std::size_t>(count, reader.remaining() / kMinEncodedCommandBytes));
        for (std::uint32_t i = 0; i < count && ar.ok(); ++i) {
            IssuedCommand issued;
            ar.value(issued.hand);
            std::uint8_t index = 0;
            ar.value(index);
            if (!ar.ok() || !emplaceAlternative(issued.command, index,
                                                std::make_index_sequence<std::variant_size_v<Command>>{})) {
                return std::nullopt;
            }
            std::visit([&ar](auto& command) { visitCommand(ar, command); }, issued.command);
            commands.push_back(std::move(issued));
        }
        if (!ar.ok() || reader.remaining() != 0) {
            return std::nullopt;
        }
        return commands;
    }

}
