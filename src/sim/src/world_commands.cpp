#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace kr::sim {

    bool World::setRepair(std::uint8_t hand, EntityId<House> id, bool on) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->owner != hand) {
            return false;
        }
        house->repair = on;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetRepair& command) {
        static_cast<void>(setRepair(hand, command.house, command.on));
    }

    void World::apply(std::uint8_t hand, const SetDeliveryMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].acceptsWares() || command.mode > DeliveryMode::TakeOut) {
            return;
        }
        house->pendingMode = command.mode;
        house->modeAt = m_tick + kDeliveryModeDelay;
    }

    void World::apply(std::uint8_t hand, const SetHouseAccept& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || command.ware >= kWareCount) {
            return;
        }
        if (refusesInputs(m_houseTypes, *house)) {
            // The armor workshop flags each of its inputs on its own, with no Shift for all (KM_Houses.pas:
            // 1001-1004); the queued demand stays, openDemand hides it.
            if (!command.all &&
                wareSlot(m_houseEconomy, house->type, true, command.ware) < data::kHouseWareSlots) {
                house->notAccept[command.ware] = !command.accept;
                markLogisticsDirty();
            }
            return;
        }
        const DeliveryKind kind = deliveryKind(m_houseTypes, *house);
        if (kind != DeliveryKind::Store && kind != DeliveryKind::Barracks) {
            return;
        }
        const bool barracks = kind == DeliveryKind::Barracks;
        // A barracks takes only arms wares, so only they carry a flag (KM_HouseBarracks.pas:259-271).
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return;
        }
        // D8: immediate, unlike the delivery mode; the next pass drops deliveries the house now refuses.
        if (command.all) {
            for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                if (!barracks || isArmsWare(m_wares, ware)) {
                    house->notAccept[ware] = !command.accept;
                }
            }
        } else {
            house->notAccept[command.ware] = !command.accept;
        }
        markLogisticsDirty();
    }

    void World::apply(std::uint8_t hand, const SetHouseTakeOut& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || command.ware >= kWareCount) {
            return;
        }
        const DeliveryKind kind = deliveryKind(m_houseTypes, *house);
        if (kind != DeliveryKind::Store && kind != DeliveryKind::Barracks) {
            return;
        }
        const bool barracks = kind == DeliveryKind::Barracks;
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return;
        }
        // D5: immediate; the next pass pairs by it, and a serf walking for a kept ware abandons
        // (deliver.cpp).
        for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
            if (command.all ? !barracks || isArmsWare(m_wares, ware) : ware == command.ware) {
                house->notTakeOut[ware] = !command.allow;
            }
        }
        markLogisticsDirty();
    }

    void World::apply(std::uint8_t hand, const SetBarracksRecruitAccept& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || !sim::isBarracks(m_houseTypes, *house)) {
            return;
        }
        // D7: immediate; seekHome skips the barracks and a recruit walking there seeks again (updateGoHome).
        house->notAcceptRecruit = !command.accept;
    }

    void World::apply(std::uint8_t hand, const SetClosedForWorker& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || !m_houseEconomy[house->type].worker.has_value() ||
            sim::isBarracks(m_houseTypes, *house)) {
            return;
        }
        // D9: immediate; seekHome skips a closed house, so a reopened one is findable from the next tick.
        house->closedForWorker = !house->closedForWorker;
        HouseStats& stats = m_handStats[house->owner].houses[house->type];
        if (house->closedForWorker) {
            --stats.open;
        } else {
            ++stats.open;
        }
    }

    void World::apply(std::uint8_t hand, const SetWoodcutterMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || command.mode > WoodcutterMode::PlantOnly) {
            return;
        }
        const auto& fieldWork = m_houseEconomy[house->type].fieldWork;
        const auto works = [&](data::FieldWorkKind kind) {
            return std::ranges::find(fieldWork, kind, &data::FieldWork::kind) != fieldWork.end();
        };
        if (!works(data::FieldWorkKind::Chop) || !works(data::FieldWorkKind::Plant)) {
            return;
        }
        // P10: immediate, read by the next plan. A switch to a single mode re-arms the exhausted message
        // (Remake KM_HouseWoodcutters.pas:89-91); no event, as a cleared state has none.
        if (command.mode != house->woodcutterMode && command.mode != WoodcutterMode::PlantAndFell) {
            house->exhausted = HouseExhaustion::None;
        }
        house->woodcutterMode = command.mode;
    }

    void World::apply(std::uint8_t hand, const SetWareDistribution& command) {
        if (hand >= kMaxPlayers ||
            command.ware >= std::min(m_wareDistribution.rows.size(), data::kDistributionRows) ||
            command.house >=
                std::min(m_wareDistribution.rows[command.ware].slots.size(), data::kDistributionSlots) ||
            command.value > data::kMaxDistribution) {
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

    bool World::setWareOrder(std::uint8_t hand, EntityId<House> id, std::uint8_t slot, std::int16_t delta) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->owner != hand) {
            return false;
        }
        const data::HouseTypeDefinition& type = houseTypes().types[house->type];
        if (!type.orders || slot >= type.outputs.size()) {
            return false;
        }
        house->order[slot] = static_cast<std::uint16_t>(
            std::clamp(house->order[slot] + delta, 0, static_cast<int>(kMaxWareOrder)));
        house->orderCompletedShown = false;
        return true;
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

    void World::apply(std::uint8_t hand, const SetUnitChoice& command) {
        const auto index = static_cast<std::size_t>(command.building);
        // Without a list there is no page to choose on.
        if (hand < kMaxPlayers && index < kUnitChooserCount && !m_unitChoiceTypes[index].empty() &&
            isUnitChoice(command.building, command.unitType)) {
            m_unitChoices[hand][index] = command.unitType;
        }
    }

    void World::apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept {
        // Any uint8 height is in range (Terrain::kMaxHeight = 255), so only the position is checked.
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        writeHeight(command.x, command.y, command.height, dirty);
    }

    void World::apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        // int64 so that extreme deltas cannot overflow before the clamp.
        const std::int64_t target = std::int64_t{m_terrain.heightAt(command.x, command.y)} + command.delta;
        const auto clamped =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(target, 0, Terrain::kMaxHeight));
        writeHeight(command.x, command.y, clamped, dirty);
    }

    void World::apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y) ||
            !isValidTerrainKind(static_cast<std::uint8_t>(command.kind))) {
            return;
        }
        if (m_terrain.kindAt(command.x, command.y) == command.kind) {
            return;
        }
        m_terrain.setVertexKind(command.x, command.y, command.kind);
        dirty.include(command.x, command.y, TerrainDirtyMask::Kind);
    }

    // A write that leaves the value unchanged is not reported, so consumers never rebuild for no-op edits.
    void World::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height,
                            TerrainDirty& dirty) noexcept {
        if (m_terrain.heightAt(x, y) == height) {
            return;
        }
        m_terrain.setVertexHeight(x, y, height);
        dirty.include(x, y, TerrainDirtyMask::Height);
    }

}
