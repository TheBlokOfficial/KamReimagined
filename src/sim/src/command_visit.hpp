#pragma once

#include <kr/sim/command.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace kr::sim {

    namespace command_visit_detail {
        template <class> constexpr bool kAlwaysFalse = false;
    }

    // One description per Command alternative for every archive: the replay codec and the world save share
    // it, so both have one wire layout. Loading checks structure only (a canonical optional, enum values in
    // range); values World would drop at apply time load as they are, so a queued stale command never makes
    // a save or replay unloadable.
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
        } else if constexpr (std::is_same_v<T, SetUnitChoice>) {
            ar.value(command.building);
            ar.value(command.unitType);
            ar.check(command.building <= UnitChooser::Barracks);
        } else if constexpr (std::is_same_v<T, SchoolRemove>) {
            EntityId<House>::visit(ar, command.house);
            ar.value(command.slot);
            ar.value(command.andFollowing);
        } else if constexpr (std::is_same_v<T, SchoolMove>) {
            EntityId<House>::visit(ar, command.house);
            ar.value(command.from);
            ar.value(command.to);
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
            ar.value(command.hungryOnly);
        } else if constexpr (std::is_same_v<T, SetMarketWares>) {
            EntityId<House>::visit(ar, command.house);
            ar.value(command.side);
            ar.value(command.ware);
            ar.check(command.side <= MarketSide::To);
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
        } else if constexpr (std::is_same_v<T, SetBarracksRecruitAccept>) {
            EntityId<House>::visit(ar, command.house);
            ar.value(command.accept);
        } else if constexpr (std::is_same_v<T, SetWareDistribution>) {
            ar.value(command.ware);
            ar.value(command.house);
            ar.value(command.value);
        } else if constexpr (std::is_same_v<T, SetClosedForWorker>) {
            EntityId<House>::visit(ar, command.house);
        } else if constexpr (std::is_same_v<T, SetHouseTakeOut>) {
            EntityId<House>::visit(ar, command.house);
            ar.value(command.ware);
            ar.value(command.allow);
            ar.value(command.all);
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
        } else if constexpr (std::is_same_v<T, HandLeft>) {
            ar.value(command.target);
        } else if constexpr (std::is_same_v<T, Surrender>) {
            // No fields: the alternative index is the whole command.
        } else if constexpr (std::is_same_v<T, HandAbsent>) {
            ar.value(command.target);
        } else {
            static_assert(command_visit_detail::kAlwaysFalse<T>,
                          "visitCommand: a Command alternative without an encoding");
        }
    }

    // Default-constructs alternative `index` in `command`; false for an index past the last alternative.
    template <std::size_t... Index>
    bool emplaceAlternative(Command& command, std::size_t index, std::index_sequence<Index...> /*all*/) {
        return ((index == Index ? (command.emplace<Index>(), true) : false) || ...);
    }

    // u8 hand, u8 alternative index (alternatives are only ever appended), then the alternative's fields. A
    // load with an unknown index fails.
    template <class Ar, class Issued> void visitIssuedCommand(Ar& ar, Issued& issued) {
        ar.value(issued.hand);
        if constexpr (Ar::kLoading) {
            std::uint8_t index = 0;
            ar.value(index);
            if (!ar.ok()) {
                return;
            }
            if (!emplaceAlternative(issued.command, index,
                                    std::make_index_sequence<std::variant_size_v<Command>>{})) {
                ar.check(false);
                return;
            }
        } else {
            ar.value(static_cast<std::uint8_t>(issued.command.index()));
        }
        std::visit([&ar](auto& command) { visitCommand(ar, command); }, issued.command);
    }

}
