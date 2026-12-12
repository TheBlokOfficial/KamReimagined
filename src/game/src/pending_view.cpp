#include <kr/data/house_footprint.hpp>
#include <kr/game/pending_view.hpp>

#include <algorithm>
#include <variant>

namespace kr::game {

    namespace {

        // The last queued command of type T from `hand` that `matches` and the sim accepts, folded over
        // `value`: these commands set one value each, so the last one wins.
        template <class T, class Value, class Match, class Read>
        Value lastAccepted(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                           std::uint8_t hand, Value value, Match matches, Read read) {
            for (const sim::IssuedCommand& issued : queue) {
                const T* command = std::get_if<T>(&issued.command);
                if (command != nullptr && issued.hand == hand && matches(*command) &&
                    world.accepts(hand, *command)) {
                    value = read(*command);
                }
            }
            return value;
        }

    }

    PendingPlans::PendingPlans(const sim::World& world, std::span<const sim::IssuedCommand> queue)
        : m_world(&world) {
        for (const sim::IssuedCommand& issued : queue) {
            if (issued.hand >= sim::kMaxPlayers) {
                continue; // the sim drops it
            }
            if (const auto* place = std::get_if<sim::PlaceHousePlan>(&issued.command)) {
                placeHouse(issued.hand, *place);
            } else if (const auto* remove = std::get_if<sim::RemoveHousePlan>(&issued.command)) {
                removeHouse(issued.hand, remove->tile);
            } else if (const auto* add = std::get_if<sim::AddFieldPlan>(&issued.command)) {
                if (sim::canPlanField(world, *this, issued.hand, add->tile, add->kind)) {
                    changeField(issued.hand, add->tile, add->kind);
                }
            } else if (const auto* removeField = std::get_if<sim::RemoveFieldPlan>(&issued.command)) {
                changeField(issued.hand, removeField->tile, std::nullopt);
            }
        }
    }

    std::span<const sim::PlanOnTile> PendingPlans::plansAt(sim::TilePos tile) const noexcept {
        const auto at = m_tiles.find({tile.x, tile.y});
        return at != m_tiles.end() ? std::span<const sim::PlanOnTile>(at->second) : m_world->plansAt(tile);
    }

    bool PendingPlans::revealed(std::uint8_t hand, sim::TilePos tile) const noexcept {
        return sim::WorldBuildInputs(*m_world).revealed(hand, tile);
    }

    std::vector<sim::PlanOnTile>& PendingPlans::touch(sim::TilePos tile) {
        const auto [at, inserted] = m_tiles.try_emplace({tile.x, tile.y});
        if (inserted) {
            const std::span<const sim::PlanOnTile> plans = m_world->plansAt(tile);
            at->second.assign(plans.begin(), plans.end());
        }
        return at->second;
    }

    std::vector<sim::TilePos> PendingPlans::footprint(const sim::HousePlan& plan) const {
        std::vector<sim::TilePos> tiles;
        const sim::TerrainView terrain = m_world->terrainView();
        data::forEachFootprintTile(m_world->houseTypes().types[plan.type], plan.x, plan.y,
                                   [&](data::FootprintTile at, data::HousePlanTile) {
                                       if (at.x >= 0 && at.x < terrain.width && at.y >= 0 &&
                                           at.y < terrain.height) {
                                           tiles.push_back({at.x, at.y});
                                       }
                                   });
        return tiles;
    }

    void PendingPlans::placeHouse(std::uint8_t hand, const sim::PlaceHousePlan& command) {
        if (!sim::checkHousePlan(*m_world, *this, hand, command.type, command.x, command.y).valid) {
            return;
        }
        const sim::HousePlan plan{.hand = hand, .type = command.type, .x = command.x, .y = command.y};
        for (const sim::TilePos tile : footprint(plan)) {
            touch(tile).push_back({.kind = sim::PlanKind::House, .hand = hand});
        }
        m_added.push_back(plan);
    }

    void PendingPlans::removeHouse(std::uint8_t hand, sim::TilePos tile) {
        const auto drops = [&](const sim::HousePlan& plan) {
            for (const sim::TilePos at : footprint(plan)) {
                std::vector<sim::PlanOnTile>& plans = touch(at);
                const auto own = std::ranges::find(plans, sim::PlanOnTile{sim::PlanKind::House, hand});
                if (own != plans.end()) {
                    plans.erase(own);
                }
            }
        };
        const auto covering = [&](const sim::HousePlan& plan) {
            if (plan.hand != hand) {
                return false;
            }
            const std::vector<sim::TilePos> tiles = footprint(plan);
            return std::ranges::find(tiles, tile) != tiles.end();
        };
        // The hand's own plans keep a gap, so at most one covers the tile (P7).
        if (const auto ghost = std::ranges::find_if(m_added, covering); ghost != m_added.end()) {
            drops(*ghost);
            m_added.erase(ghost);
            return;
        }
        m_world->housePlans().forEachAlive([&](sim::EntityId<sim::HousePlan>, const sim::HousePlan& plan) {
            const bool gone = std::ranges::find(m_removed, plan) != m_removed.end();
            if (!gone && plan.type < m_world->houseTypes().types.size() && covering(plan)) {
                drops(plan);
                m_removed.push_back(plan);
            }
        });
    }

    void PendingPlans::changeField(std::uint8_t hand, sim::TilePos tile, std::optional<sim::PlanKind> kind) {
        std::erase_if(m_fields, [&](const FieldPlanChange& change) {
            return change.hand == hand && change.tile == tile;
        });
        std::vector<sim::PlanOnTile>& plans = touch(tile);
        const auto own = std::ranges::find_if(plans, [&](const sim::PlanOnTile& plan) {
            return plan.hand == hand && plan.kind != sim::PlanKind::House;
        });
        if (own != plans.end()) {
            plans.erase(own);
        }
        if (kind) {
            plans.push_back({.kind = *kind, .hand = hand});
        }
        m_fields.push_back({hand, tile, kind});
    }

    std::optional<sim::House> pendingHouse(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                                           sim::EntityId<sim::House> id) {
        if (!world.houses().isAlive(id)) {
            return std::nullopt;
        }
        std::optional<sim::House> view = *world.houses().get(id);
        // The sim's own rule per command (World::applyToHouse), so the view and the tick cannot disagree;
        // it drops another hand's command, as World::apply does.
        for (const sim::IssuedCommand& issued : queue) {
            static_cast<void>(world.applyToHouse(issued.hand, id, *view, issued.command));
        }
        return view;
    }

    sim::UnitType pendingUnitChoice(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                                    std::uint8_t hand, sim::UnitChooser chooser) {
        return lastAccepted<sim::SetUnitChoice>(
            world, queue, hand, world.unitChoice(hand, chooser),
            [chooser](const sim::SetUnitChoice& command) { return command.building == chooser; },
            [](const sim::SetUnitChoice& command) { return command.unitType; });
    }

    std::uint8_t pendingWareDistribution(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                                         std::uint8_t hand, std::size_t row, std::size_t slot) {
        return lastAccepted<sim::SetWareDistribution>(
            world, queue, hand, world.wareDistribution(hand, row, slot),
            [row, slot](const sim::SetWareDistribution& command) {
                return std::size_t{command.ware} == row && std::size_t{command.house} == slot;
            },
            [](const sim::SetWareDistribution& command) { return command.value; });
    }

}
