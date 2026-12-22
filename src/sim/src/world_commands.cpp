#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace kr::sim {

    bool World::applyToHouse(std::uint8_t hand, EntityId<House> id, House& house,
                             const Command& command) const {
        return std::visit(
            [&](const auto& each) {
                if constexpr (requires { this->changeHouse(hand, house, each); }) {
                    return each.house == id && changeHouse(hand, house, each);
                } else {
                    return false;
                }
            },
            command);
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetRepair& command) const noexcept {
        if (house.owner != hand) {
            return false;
        }
        house.repair = command.on;
        return true;
    }

    bool World::setRepair(std::uint8_t hand, EntityId<House> id, bool on) {
        return applyHouseCommand(hand, SetRepair{.house = id, .on = on});
    }

    void World::apply(std::uint8_t hand, const SetRepair& command) {
        static_cast<void>(setRepair(hand, command.house, command.on));
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetDeliveryMode& command) const noexcept {
        if (house.owner != hand || house.buildState != BuildState::Done ||
            !m_houseTypes.types[house.type].acceptsWares() || command.mode > DeliveryMode::TakeOut) {
            return false;
        }
        house.pendingMode = command.mode;
        house.modeAt = m_tick + kDeliveryModeDelay;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetDeliveryMode& command) {
        static_cast<void>(applyHouseCommand(hand, command));
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetHouseAccept& command) const noexcept {
        if (house.owner != hand || command.ware >= kWareCount) {
            return false;
        }
        if (refusesInputs(m_houseTypes, house)) {
            // The armor workshop flags each of its inputs on its own, with no Shift for all (KM_Houses.pas:
            // 1001-1004); the queued demand stays, openDemand hides it.
            if (command.all ||
                wareSlot(m_houseEconomy, house.type, true, command.ware) >= data::kHouseWareSlots) {
                return false;
            }
            house.notAccept[command.ware] = !command.accept;
            return true;
        }
        const DeliveryKind kind = deliveryKind(m_houseTypes, house);
        if (kind != DeliveryKind::Store && kind != DeliveryKind::Barracks) {
            return false;
        }
        const bool barracks = kind == DeliveryKind::Barracks;
        // A barracks takes only arms wares, so only they carry a flag (KM_HouseBarracks.pas:259-271).
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return false;
        }
        if (command.all) {
            for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                if (!barracks || isArmsWare(m_wares, ware)) {
                    house.notAccept[ware] = !command.accept;
                }
            }
        } else {
            house.notAccept[command.ware] = !command.accept;
        }
        return true;
    }

    void World::apply(std::uint8_t hand, const SetHouseAccept& command) {
        // D8: immediate, unlike the delivery mode; the next pass drops deliveries the house now refuses.
        if (applyHouseCommand(hand, command)) {
            markLogisticsDirty();
        }
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetHouseTakeOut& command) const noexcept {
        if (house.owner != hand || command.ware >= kWareCount) {
            return false;
        }
        const DeliveryKind kind = deliveryKind(m_houseTypes, house);
        if (kind != DeliveryKind::Store && kind != DeliveryKind::Barracks) {
            return false;
        }
        const bool barracks = kind == DeliveryKind::Barracks;
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return false;
        }
        for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
            if (command.all ? !barracks || isArmsWare(m_wares, ware) : ware == command.ware) {
                house.notTakeOut[ware] = !command.allow;
            }
        }
        return true;
    }

    void World::apply(std::uint8_t hand, const SetHouseTakeOut& command) {
        // D5: immediate; the next pass pairs by it, and a serf walking for a kept ware abandons
        // (deliver.cpp).
        if (applyHouseCommand(hand, command)) {
            markLogisticsDirty();
        }
    }

    bool World::changeHouse(std::uint8_t hand, House& house,
                            const SetBarracksRecruitAccept& command) const noexcept {
        if (house.owner != hand || !sim::isBarracks(m_houseTypes, house)) {
            return false;
        }
        house.notAcceptRecruit = !command.accept;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetBarracksRecruitAccept& command) {
        // D7: immediate; seekHome skips the barracks and a recruit walking there seeks again (updateGoHome).
        static_cast<void>(applyHouseCommand(hand, command));
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetClosedForWorker&) const noexcept {
        if (house.owner != hand || house.buildState != BuildState::Done ||
            house.type >= m_houseEconomy.size() || !m_houseEconomy[house.type].worker.has_value() ||
            sim::isBarracks(m_houseTypes, house)) {
            return false;
        }
        house.closedForWorker = !house.closedForWorker;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetClosedForWorker& command) {
        // D9: immediate; seekHome skips a closed house, so a reopened one is findable from the next tick.
        if (!applyHouseCommand(hand, command)) {
            return;
        }
        const House& house = *m_houses.get(command.house);
        HouseStats& stats = m_handStats[house.owner].houses[house.type];
        if (house.closedForWorker) {
            --stats.open;
        } else {
            ++stats.open;
        }
    }

    bool World::changeHouse(std::uint8_t hand, House& house,
                            const SetWoodcutterMode& command) const noexcept {
        if (house.owner != hand || house.buildState != BuildState::Done ||
            house.type >= m_houseEconomy.size() || command.mode > WoodcutterMode::PlantOnly) {
            return false;
        }
        const auto& fieldWork = m_houseEconomy[house.type].fieldWork;
        const auto works = [&](data::FieldWorkKind kind) {
            return std::ranges::find(fieldWork, kind, &data::FieldWork::kind) != fieldWork.end();
        };
        if (!works(data::FieldWorkKind::Chop) || !works(data::FieldWorkKind::Plant)) {
            return false;
        }
        // P10: immediate, read by the next plan. A switch to a single mode re-arms the exhausted message
        // (Remake KM_HouseWoodcutters.pas:89-91); no event, as a cleared state has none.
        if (command.mode != house.woodcutterMode && command.mode != WoodcutterMode::PlantAndFell) {
            house.exhausted = HouseExhaustion::None;
        }
        house.woodcutterMode = command.mode;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetWoodcutterMode& command) {
        static_cast<void>(applyHouseCommand(hand, command));
    }

    bool World::accepts(std::uint8_t hand, const SetWareDistribution& command) const noexcept {
        return hand < kMaxPlayers &&
               command.ware < std::min(m_wareDistribution.rows.size(), data::kDistributionRows) &&
               command.house <
                   std::min(m_wareDistribution.rows[command.ware].slots.size(), data::kDistributionSlots) &&
               command.value <= data::kMaxDistribution;
    }

    void World::apply(std::uint8_t hand, const SetWareDistribution& command) {
        if (!accepts(hand, command)) {
            return;
        }
        m_distribution[hand][command.ware][command.house] = command.value;
        // R2, R3: at once and in the same call, every house of the hand asks anew; R4 for a lowering.
        m_houses.forEachAlive([&](EntityId<House>, House& house) {
            if (house.owner == hand) {
                updateInputDemand(house);
            }
        });
    }

    void World::updateDeliveryMode(House& house) noexcept {
        if (house.modeAt == 0 || m_tick < house.modeAt) {
            return;
        }
        house.modeAt = 0;
        if (house.pendingMode != house.deliveryMode) {
            house.deliveryMode = house.pendingMode;
            markLogisticsDirty();
        }
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetWareOrder& command) const noexcept {
        if (house.owner != hand) {
            return false;
        }
        const data::HouseTypeDefinition& type = houseTypes().types[house.type];
        if (!type.orders || command.slot >= type.outputs.size()) {
            return false;
        }
        house.order[command.slot] = static_cast<std::uint16_t>(
            std::clamp(house.order[command.slot] + command.delta, 0, static_cast<int>(kMaxWareOrder)));
        house.orderCompletedShown = false;
        return true;
    }

    bool World::setWareOrder(std::uint8_t hand, EntityId<House> id, std::uint8_t slot, std::int16_t delta) {
        return applyHouseCommand(hand, SetWareOrder{.house = id, .slot = slot, .delta = delta});
    }

    void World::apply(std::uint8_t hand, const SetWareOrder& command) {
        static_cast<void>(setWareOrder(hand, command.house, command.slot, command.delta));
    }

    bool World::demolishHouse(std::uint8_t hand, EntityId<House> id) {
        // R3: repair switches off (A §1); setRepair also holds the owner check.
        if (!setRepair(hand, id, false)) {
            return false;
        }
        destroyHouse(id, hand);
        return true;
    }

    void World::apply(std::uint8_t hand, const DemolishHouse& command) {
        static_cast<void>(demolishHouse(hand, command.house));
    }

    bool World::accepts(std::uint8_t hand, const SetUnitChoice& command) const noexcept {
        const auto index = static_cast<std::size_t>(command.building);
        // Without a list there is no page to choose on.
        return hand < kMaxPlayers && index < kUnitChooserCount && !m_unitChoiceTypes[index].empty() &&
               isUnitChoice(command.building, command.unitType);
    }

    void World::apply(std::uint8_t hand, const SetUnitChoice& command) {
        if (accepts(hand, command)) {
            m_unitChoices[hand][static_cast<std::size_t>(command.building)] = command.unitType;
        }
    }

    void World::apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept {
        // Any uint8 height is in range (Terrain::kMaxHeight = 255), so only the position is checked.
        if (!terrain().containsVertex(command.x, command.y)) {
            return;
        }
        writeHeight(command.x, command.y, command.height, dirty);
    }

    void World::apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept {
        if (!terrain().containsVertex(command.x, command.y)) {
            return;
        }
        // int64 so that extreme deltas cannot overflow before the clamp.
        const std::int64_t target = std::int64_t{terrain().heightAt(command.x, command.y)} + command.delta;
        const auto clamped =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(target, 0, Terrain::kMaxHeight));
        writeHeight(command.x, command.y, clamped, dirty);
    }

    void World::apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept {
        if (!terrain().containsVertex(command.x, command.y) ||
            !isValidTerrainKind(static_cast<std::uint8_t>(command.kind))) {
            return;
        }
        if (terrain().kindAt(command.x, command.y) == command.kind) {
            return;
        }
        m_terrainState.legacyTerrain().setVertexKind(command.x, command.y, command.kind);
        dirty.include(command.x, command.y, TerrainDirtyMask::Kind);
    }

    // A write that leaves the value unchanged is not reported, so consumers never rebuild for no-op edits.
    void World::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height,
                            TerrainDirty& dirty) noexcept {
        if (terrain().heightAt(x, y) == height) {
            return;
        }
        m_terrainState.legacyTerrain().setVertexHeight(x, y, height);
        dirty.include(x, y, TerrainDirtyMask::Height);
    }

}
