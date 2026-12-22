#include <kr/data/house_footprint.hpp>
#include <kr/sim/build_query.hpp>

#include <optional>

namespace kr::sim {

    namespace {

        // KaM Remake's CheckHeightPass limits in Remake units: hpBuilding for houses, hpWalking for roads
        // and fields, hpBuildingMines for iron and gold mines (P6, P8, P9, P10).
        constexpr std::int32_t kHouseSlope = 18;
        constexpr std::int32_t kFieldSlope = 25;
        constexpr std::int32_t kMineSlope = 25;

        // The marks grid: the 4x4 plan area of an anchor (x, y), columns x-2..x+1 and rows y-3..y, with its
        // ring, so x-3..x+2 and y-4..y+1.
        constexpr std::int32_t kGridEdge = 6;
        constexpr std::int32_t kGridLeft = 3;
        constexpr std::int32_t kGridTop = 4;

        // A house keeps one free tile inside the map edge (KaM Remake TileInMapCoords(.., 1)).
        [[nodiscard]] bool insideInsetOne(const Terrain& terrain, TilePos tile) noexcept {
            return tile.x >= 1 && tile.y >= 1 && tile.x <= terrain.width() - 2 &&
                   tile.y <= terrain.height() - 2;
        }

        [[nodiscard]] bool footprintLock(TileLock lock) noexcept {
            return lock == TileLock::House || lock == TileLock::Fenced || lock == TileLock::Digged;
        }

        // Own or allied as `hand` sees `other` (KaM Remake: a hand is its own ally).
        [[nodiscard]] bool ownOrAllied(const World& world, std::uint8_t hand, std::uint8_t other) noexcept {
            return hand == other || (hand < kMaxPlayers && other < kMaxPlayers &&
                                     world.alliance(hand, other) == Alliance::Ally);
        }

        [[nodiscard]] bool ownOrAlliedPlanAt(const World& world, const BuildQueryInputs& inputs,
                                             std::uint8_t hand, TilePos tile, bool housesOnly) noexcept {
            for (const PlanOnTile& plan : inputs.plansAt(tile)) {
                if ((!housesOnly || plan.kind == PlanKind::House) && ownOrAllied(world, hand, plan.hand)) {
                    return true;
                }
            }
            return false;
        }

        // The ground the query reads: live for live inputs, else as `hand` believes it (ADR-0029 player
        // view). Tiles on the map.
        struct Ground {
            const World& world;
            std::uint8_t hand;
            bool live;

            [[nodiscard]] TileLock lockAt(TilePos tile) const noexcept {
                return live ? world.terrain().lockAt(tile.x, tile.y) : world.playerTile(hand, tile).lock;
            }
            [[nodiscard]] bool fieldAt(TilePos tile) const noexcept {
                return live ? world.fieldAt(tile).has_value()
                            : world.playerTile(hand, tile).fieldKind != SeenTile::kNoField;
            }
            [[nodiscard]] TileSurroundings at(TilePos tile) const noexcept {
                return live ? tileSurroundings(world.terrain(), tile.x, tile.y, HeightScale::Terrain)
                            : playerSurroundings(world, hand, tile);
            }
        };

        // No lock on the tile and no house's lock in its 3x3, which lies on the map inside inset 1.
        [[nodiscard]] bool unlockedAround(const Ground& ground, TilePos tile) noexcept {
            if (ground.lockAt(tile) != TileLock::None) {
                return false;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    if (footprintLock(ground.lockAt({tile.x + dx, tile.y + dy}))) {
                        return false;
                    }
                }
            }
            return true;
        }

        // P6 for a tile inside inset 1.
        [[nodiscard]] bool houseGroundAt(const Ground& view, TilePos tile) noexcept {
            if (view.fieldAt(tile) || !unlockedAround(view, tile)) {
                return false;
            }
            const TileSurroundings ground = view.at(tile);
            const PassabilityRules& rules = view.world.passabilityRules();
            return (ground.object == Terrain::kNoObject || rules.canBeRemoved(ground.object)) &&
                   heightAllowsHouse(ground.cornerHeights, ground.heightScale) && tileRoadable(ground, rules);
        }

        // P8 for a tile inside inset 1: the mine's ore instead of the house ground, and a mine's slope. The
        // ore bit is live: the fog keeps no memory of it.
        [[nodiscard]] bool mineGroundAt(const Ground& view, TilePos tile, std::uint8_t ore) noexcept {
            if ((view.world.terrain().mineSiteAt(tile.x, tile.y) & ore) == 0 || !unlockedAround(view, tile)) {
                return false;
            }
            const TileSurroundings ground = view.at(tile);
            return (ground.object == Terrain::kNoObject ||
                    view.world.passabilityRules().canBeRemoved(ground.object)) &&
                   slopeBelow(ground.cornerHeights, ground.heightScale, kMineSlope);
        }

        class MarkGrid {
        public:
            MarkGrid(std::int32_t x, std::int32_t y) noexcept : m_left(x - kGridLeft), m_top(y - kGridTop) {}

            std::optional<MarkerKind>& at(TilePos tile) noexcept {
                return m_marks[static_cast<std::size_t>((tile.y - m_top) * kGridEdge + tile.x - m_left)];
            }

            // Terrain pass: the first mark other than Outline wins (KaM Remake TKMTerrain.GetHouseMarks).
            void markFirst(TilePos tile, MarkerKind kind) noexcept {
                std::optional<MarkerKind>& mark = at(tile);
                if (!mark || *mark == MarkerKind::Outline) {
                    mark = kind;
                }
            }

            void copyTo(const Terrain& terrain, HousePlanCheck& check) const noexcept {
                for (std::int32_t row = 0; row < kGridEdge; ++row) {
                    for (std::int32_t column = 0; column < kGridEdge; ++column) {
                        const std::optional<MarkerKind>& mark =
                            m_marks[static_cast<std::size_t>(row * kGridEdge + column)];
                        const TilePos tile{m_left + column, m_top + row};
                        if (mark && terrain.containsTile(tile.x, tile.y)) {
                            check.markerSlots[check.markerCount++] = {tile, *mark};
                        }
                    }
                }
            }

        private:
            std::int32_t m_left;
            std::int32_t m_top;
            std::array<std::optional<MarkerKind>, HousePlanCheck::kMaxMarkers> m_marks{};
        };

    }

    bool heightAllowsHouse(const std::array<std::int32_t, 4>& cornerHeights, HeightScale scale) noexcept {
        return slopeBelow(cornerHeights, scale, kHouseSlope);
    }

    std::span<const PlanOnTile> BuildQueryInputs::plansAt(TilePos) const noexcept {
        return {};
    }

    std::span<const PlanOnTile> WorldBuildInputs::plansAt(TilePos tile) const noexcept {
        return m_world->plansAt(tile);
    }

    bool BuildQueryInputs::revealed(std::uint8_t, TilePos) const noexcept {
        return true;
    }

    bool WorldBuildInputs::revealed(std::uint8_t hand, TilePos tile) const noexcept {
        return m_world->fog().isExplored(hand, tile);
    }

    bool BuildQueryInputs::live() const noexcept {
        return true;
    }

    HousePlanCheck checkHousePlan(const World& world, const BuildQueryInputs& inputs, std::uint8_t hand,
                                  std::uint8_t type, std::int32_t x, std::int32_t y) noexcept {
        HousePlanCheck check;
        if (type >= world.houseTypes().types.size()) {
            return check;
        }
        const data::HouseTypeDefinition& definition = world.houseTypes().types[type];
        const Terrain& terrain = world.terrain();
        const bool mine = definition.mine != data::MineKind::None;
        const std::uint8_t ore = definition.mine == data::MineKind::Iron ? kMineSiteIron : kMineSiteGold;
        const auto failedMark = [mine](data::HousePlanTile planTile) noexcept {
            return planTile == data::HousePlanTile::Entrance ? MarkerKind::BlockEntrance
                   : mine                                    ? MarkerKind::BlockMine
                                                             : MarkerKind::Block;
        };
        const Ground view{.world = world, .hand = hand, .live = inputs.live()};
        MarkGrid grid(x, y);
        bool valid = true;

        // Terrain pass. A failing tile also blocks each neighbour holding a house's lock.
        data::forEachFootprintTile(
            definition, x, y, [&](data::FootprintTile at, data::HousePlanTile planTile) {
                const TilePos tile{at.x, at.y};
                if (!insideInsetOne(terrain, tile)) {
                    valid = false;
                    if (terrain.containsTile(tile.x, tile.y)) {
                        grid.markFirst(tile, MarkerKind::Block);
                    }
                    return;
                }
                if (mine ? mineGroundAt(view, tile, ore) : houseGroundAt(view, tile)) {
                    grid.markFirst(tile, planTile == data::HousePlanTile::Entrance ? MarkerKind::Entrance
                                                                                   : MarkerKind::Outline);
                    return;
                }
                valid = false;
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        const TilePos next{tile.x + dx, tile.y + dy};
                        if ((dx != 0 || dy != 0) && footprintLock(view.lockAt(next))) {
                            grid.markFirst(next, MarkerKind::Block);
                        }
                    }
                }
                grid.markFirst(tile, failedMark(planTile));
            });

        // Hand pass (P7, the revealed-tile hook): its marks replace the terrain pass's. A neighbour holding
        // an own or allied house plan is blocked too: plans keep a one-tile gap.
        data::forEachFootprintTile(
            definition, x, y, [&](data::FootprintTile at, data::HousePlanTile planTile) {
                const TilePos tile{at.x, at.y};
                if (!insideInsetOne(terrain, tile)) {
                    return;
                }
                bool allowed =
                    inputs.revealed(hand, tile) && !ownOrAlliedPlanAt(world, inputs, hand, tile, false);
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        const TilePos next{tile.x + dx, tile.y + dy};
                        if ((dx != 0 || dy != 0) && ownOrAlliedPlanAt(world, inputs, hand, next, true)) {
                            grid.at(next) = MarkerKind::Block;
                            allowed = false;
                        }
                    }
                }
                if (!allowed) {
                    valid = false;
                    grid.at(tile) = failedMark(planTile);
                }
            });

        grid.copyTo(terrain, check);
        check.valid = valid && world.houseUnlocked(hand, type);
        return check;
    }

    bool canPlanField(const World& world, const BuildQueryInputs& inputs, std::uint8_t hand, TilePos tile,
                      PlanKind kind) noexcept {
        const Terrain& terrain = world.terrain();
        if (kind == PlanKind::House || !terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const Ground view{.world = world, .hand = hand, .live = inputs.live()};
        const TileSurroundings ground = view.at(tile);
        const PassabilityRules& rules = world.passabilityRules();
        if (ground.lock != TileLock::None || rules.allBlocked(ground.object) ||
            ground.overlay == TileOverlay::Road ||
            !slopeBelow(ground.cornerHeights, ground.heightScale, kFieldSlope)) {
            return false;
        }
        // A road may replace a field (P15); a crop needs soil and a tile that is not a field or a dug site
        // yet.
        const bool groundFits = kind == PlanKind::Road ? tileRoadable(ground, rules)
                                                       : ground.overlay != TileOverlay::Dig4 &&
                                                             !view.fieldAt(tile) && tileIsSoil(ground, rules);
        return groundFits && inputs.revealed(hand, tile) &&
               !ownOrAlliedPlanAt(world, inputs, hand, tile, false);
    }

    std::span<const PlanOnTile> planAt(const BuildQueryInputs& inputs, TilePos tile) noexcept {
        return inputs.plansAt(tile);
    }

    EntityId<House> houseAt(const World& world, TilePos tile) noexcept {
        return world.houseAt(tile);
    }

}
