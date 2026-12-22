#include "terrain_layers.hpp"

#include "marks.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <array>
#include <memory>

namespace kr::gizmo {

    namespace {

        constexpr render::Rgba8 kHouseLock{130, 60, 230, 150};
        constexpr render::Rgba8 kFencedLock{255, 140, 0, 150};
        constexpr render::Rgba8 kDiggedLock{200, 80, 40, 170};
        constexpr render::Rgba8 kRoadWorkLock{255, 230, 0, 140};
        constexpr render::Rgba8 kFieldWorkLock{230, 0, 140, 150};
        constexpr std::array<LegendEntry, 5> kLockLegend{{{data::kTextGizmoHouse, kHouseLock},
                                                          {data::kTextGizmoFence, kFencedLock},
                                                          {data::kTextGizmoDigging, kDiggedLock},
                                                          {data::kTextGizmoRoad, kRoadWorkLock},
                                                          {data::kTextGizmoField, kFieldWorkLock}}};

        render::Rgba8 lockColour(const sim::Terrain& terrain, sim::TilePos tile) {
            switch (terrain.lockAt(tile.x, tile.y)) {
            case sim::TileLock::None:
                return {};
            case sim::TileLock::House:
                return kHouseLock;
            case sim::TileLock::Fenced:
                return kFencedLock;
            case sim::TileLock::Digged:
                return kDiggedLock;
            case sim::TileLock::RoadWork:
                return kRoadWorkLock;
            case sim::TileLock::FieldWork:
                return kFieldWorkLock;
            }
            return {};
        }

        constexpr render::Rgba8 kDigOverlay{255, 140, 0, 160};
        constexpr render::Rgba8 kRoadOverlay{0, 90, 255, 150};
        constexpr render::Rgba8 kWineOverlay{230, 0, 140, 150};
        constexpr std::array<LegendEntry, 3> kOverlayLegend{{{data::kTextGizmoDigging, kDigOverlay},
                                                             {data::kTextGizmoRoad, kRoadOverlay},
                                                             {data::kTextGizmoVineyard, kWineOverlay}}};

        render::Rgba8 overlayColour(const sim::Terrain& terrain, sim::TilePos tile) {
            const sim::TileOverlay overlay = terrain.overlayAt(tile.x, tile.y);
            switch (overlay) {
            case sim::TileOverlay::None:
                return {};
            case sim::TileOverlay::Road:
                return kRoadOverlay;
            case sim::TileOverlay::WineSoil:
                return kWineOverlay;
            case sim::TileOverlay::Dig1:
            case sim::TileOverlay::Dig2:
            case sim::TileOverlay::Dig3:
            case sim::TileOverlay::Dig4:
                break;
            }
            // Deeper stages are more opaque.
            render::Rgba8 colour = kDigOverlay;
            colour.a = static_cast<std::uint8_t>(70 + 30 * static_cast<int>(overlay));
            return colour;
        }

        constexpr render::Rgba8 kSetBase{0, 200, 230, 130};
        constexpr render::Rgba8 kLayeredBase{230, 0, 200, 140};
        constexpr std::array<LegendEntry, 2> kBaseLegend{
            {{data::kTextGizmoPlainTile, kSetBase}, {data::kTextGizmoBlendedTile, kLayeredBase}}};

        render::Rgba8 baseColour(const sim::Terrain& terrain, sim::TilePos tile) {
            const std::uint8_t base = terrain.tileBaseAt(tile.x, tile.y);
            if (base == sim::kTileBaseNone) {
                return {};
            }
            return (base & sim::kTileBaseLayered) != 0 ? kLayeredBase : kSetBase;
        }

        constexpr render::Rgba8 kStoneDeposit{130, 60, 230, 160};
        constexpr render::Rgba8 kCoalDeposit{0, 110, 110, 180};
        constexpr render::Rgba8 kIronDeposit{0, 90, 255, 160};
        constexpr render::Rgba8 kGoldDeposit{255, 200, 0, 170};
        constexpr render::Rgba8 kSpentDeposit{220, 30, 30, 170};
        constexpr std::array<LegendEntry, 5> kDepositLegend{{{data::kTextGizmoStone, kStoneDeposit},
                                                             {data::kTextGizmoCoal, kCoalDeposit},
                                                             {data::kTextGizmoIron, kIronDeposit},
                                                             {data::kTextGizmoGold, kGoldDeposit},
                                                             {data::kTextGizmoSpent, kSpentDeposit}}};

        render::Rgba8 depositColour(const sim::Terrain& terrain, sim::TilePos tile) {
            const auto deposit = sim::decodeDeposit(terrain.depositAt(tile.x, tile.y));
            if (!deposit) {
                return {};
            }
            if (deposit->exhausted) {
                return kSpentDeposit;
            }
            render::Rgba8 colour;
            switch (deposit->resource) {
            case data::DepositResource::Stone:
                colour = kStoneDeposit;
                break;
            case data::DepositResource::Coal:
                colour = kCoalDeposit;
                break;
            case data::DepositResource::Iron:
                colour = kIronDeposit;
                break;
            case data::DepositResource::Gold:
                colour = kGoldDeposit;
                break;
            }
            // A fuller deposit is more opaque.
            colour.a = static_cast<std::uint8_t>(70 + 25 * deposit->stage);
            return colour;
        }

        constexpr render::Rgba8 kIronSite{40, 120, 255, 255};
        constexpr render::Rgba8 kGoldSite{255, 215, 0, 255};
        constexpr render::Rgba8 kBothSites{255, 60, 220, 255};
        constexpr std::array<LegendEntry, 3> kMineLegend{
            {{data::kTextGizmoIron, kIronSite, Swatch::Outline},
             {data::kTextGizmoGold, kGoldSite, Swatch::Outline},
             {data::kTextGizmoBoth, kBothSites, Swatch::Outline}}};

        render::Rgba8 mineColour(const sim::Terrain& terrain, sim::TilePos tile) {
            switch (terrain.mineSiteAt(tile.x, tile.y)) {
            case sim::kMineSiteIron:
                return kIronSite;
            case sim::kMineSiteGold:
                return kGoldSite;
            case sim::kMineSiteMask:
                return kBothSites;
            default:
                return {};
            }
        }

        // Heights run from blue over cyan and yellow to red, the stops at equal distances.
        constexpr std::array<render::Rgba8, 4> kHeightStops{
            {{40, 60, 230, 140}, {0, 210, 230, 140}, {255, 220, 0, 140}, {230, 30, 30, 140}}};
        constexpr std::array<LegendEntry, 4> kHeightLegend{{{data::kTextGizmoLow, kHeightStops[0]},
                                                            {0, kHeightStops[1]},
                                                            {0, kHeightStops[2]},
                                                            {data::kTextGizmoHigh, kHeightStops[3]}}};

        render::Rgba8 heightColour(const sim::Terrain& terrain, sim::TilePos tile) {
            const int height =
                (terrain.heightAt(tile.x, tile.y) + terrain.heightAt(tile.x + 1, tile.y) +
                 terrain.heightAt(tile.x, tile.y + 1) + terrain.heightAt(tile.x + 1, tile.y + 1) + 2) /
                4;
            constexpr int kStep = sim::Terrain::kMaxHeight / (kHeightStops.size() - 1);
            const int stop = std::min(height / kStep, static_cast<int>(kHeightStops.size()) - 2);
            const int part = height - stop * kStep;
            const render::Rgba8 low = kHeightStops[static_cast<std::size_t>(stop)];
            const render::Rgba8 high = kHeightStops[static_cast<std::size_t>(stop) + 1];
            const auto mix = [part](int from, int to) {
                return static_cast<std::uint8_t>(from + (to - from) * part / kStep);
            };
            return {mix(low.r, high.r), mix(low.g, high.g), mix(low.b, high.b), low.a};
        }

        constexpr render::Rgba8 kTooSteep{255, 255, 255, 210};
        constexpr std::array<LegendEntry, 1> kSteepnessLegend{
            {{data::kTextGizmoNoHouse, kTooSteep, Swatch::Hatch}}};

        // The slope alone: what else keeps a house off the tile is not shown. A slope too steep to walk has
        // no colour of its own, as the passability layers show where nobody walks.
        render::Rgba8 steepnessColour(const sim::Terrain& terrain, sim::TilePos tile) {
            const sim::TileSurroundings ground =
                sim::tileSurroundings(terrain, tile.x, tile.y, sim::HeightScale::Terrain);
            const bool fits = sim::heightAllowsWalking(ground.cornerHeights, ground.heightScale) &&
                              sim::heightAllowsHouse(ground.cornerHeights, ground.heightScale);
            return fits ? render::Rgba8{} : kTooSteep;
        }

        // Marks each tile of the map with what `colour` says of it, in the way `swatch` names.
        class TileLayer final : public Layer {
        public:
            using Colour = render::Rgba8 (*)(const sim::Terrain&, sim::TilePos);

            TileLayer(LayerInfo info, Colour colour, Swatch swatch) noexcept
                : m_info(info), m_colour(colour), m_swatch(swatch) {}

            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            [[nodiscard]] render::Rgba8 tileColour(const Source& source, sim::TilePos tile) const override {
                return m_swatch == Swatch::Fill ? minimapColour(source, tile) : render::Rgba8{};
            }

            [[nodiscard]] render::Rgba8 minimapColour(const Source& source,
                                                      sim::TilePos tile) const override {
                if (!source.terrain->containsTile(tile.x, tile.y)) {
                    return {};
                }
                return m_colour(*source.terrain, tile);
            }

            void primitives(const Source& source, const render::TileRect& visible, float,
                            render::MapDrawList& out) const override {
                if (m_swatch == Swatch::Fill) {
                    return;
                }
                for (std::int32_t y = visible.y0; y < visible.y1; ++y) {
                    for (std::int32_t x = visible.x0; x < visible.x1; ++x) {
                        const render::Rgba8 colour = minimapColour(source, {x, y});
                        if (colour.a == 0) {
                            continue;
                        }
                        if (m_swatch == Swatch::Hatch) {
                            addHatch(out, x, y, colour);
                        } else {
                            addOutline(out, x, y, colour);
                        }
                    }
                }
            }

        private:
            LayerInfo m_info;
            Colour m_colour;
            Swatch m_swatch;
        };

        class GridLayer final : public Layer {
        public:
            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            void primitives(const Source&, const render::TileRect& visible, float pixelsPerTile,
                            render::MapDrawList& out) const override {
                if (pixelsPerTile < kGridMinPixelsPerTile) {
                    return;
                }
                constexpr render::Rgba8 kLine{0, 0, 0, 150};
                constexpr std::int32_t kUnit = render::kMapPointsPerTile;
                for (std::int32_t y = visible.y0; y <= visible.y1; ++y) {
                    out.lines.push_back(
                        {{visible.x0 * kUnit, y * kUnit}, {visible.x1 * kUnit, y * kUnit}, kLine});
                }
                for (std::int32_t x = visible.x0; x <= visible.x1; ++x) {
                    out.lines.push_back(
                        {{x * kUnit, visible.y0 * kUnit}, {x * kUnit, visible.y1 * kUnit}, kLine});
                }
            }

        private:
            LayerInfo m_info{
                "terrain.grid", data::kTextGizmoGrid, data::kTextGizmoTerrain, kNeedsTerrain, 0, {}, 5};
        };

        // One colour per family of kinds; the kinds of a family differ in shade.
        constexpr std::array<render::Rgba8, sim::kTerrainKindCount> kKindColours{{
            {255, 0, 255, 255},   // Custom
            {0, 230, 60, 255},    // Grass
            {0, 150, 40, 255},    // Moss
            {150, 255, 140, 255}, // PaleGrass
            {255, 185, 215, 255}, // CoastSand
            {255, 150, 205, 255}, // GrassSand1
            {255, 140, 200, 255}, // GrassSand2
            {255, 130, 195, 255}, // GrassSand3
            {255, 115, 185, 255}, // Sand
            {190, 140, 60, 255},  // GrassDirt
            {160, 90, 30, 255},   // Dirt
            {175, 175, 175, 255}, // CobbleStone
            {60, 180, 170, 255},  // GrassyWater
            {120, 130, 0, 255},   // Swamp
            {170, 240, 255, 255}, // Ice
            {200, 255, 220, 255}, // SnowOnGrass
            {235, 220, 210, 255}, // SnowOnDirt
            {255, 255, 255, 255}, // Snow
            {215, 225, 255, 255}, // DeepSnow
            {120, 120, 120, 255}, // Stone
            {255, 170, 0, 255},   // GoldMount
            {210, 90, 60, 255},   // IronMount
            {120, 0, 170, 255},   // Abyss
            {150, 150, 130, 255}, // Gravel
            {20, 20, 20, 255},    // Coal
            {255, 195, 0, 255},   // Gold
            {230, 110, 80, 255},  // Iron
            {0, 90, 255, 255},    // Water
            {0, 190, 255, 255},   // FastWater
            {255, 30, 0, 255},    // Lava
        }};

        constexpr render::Rgba8 kindColour(sim::TerrainKind kind) noexcept {
            return kKindColours[static_cast<std::size_t>(kind)];
        }

        constexpr std::array<LegendEntry, 9> kKindLegend{
            {{data::kTextGizmoGrass, kindColour(sim::TerrainKind::Grass)},
             {data::kTextGizmoSand, kindColour(sim::TerrainKind::Sand)},
             {data::kTextGizmoDirt, kindColour(sim::TerrainKind::GrassDirt)},
             {data::kTextGizmoRock, kindColour(sim::TerrainKind::CobbleStone)},
             {data::kTextGizmoSnow, kindColour(sim::TerrainKind::Snow)},
             {data::kTextGizmoWater, kindColour(sim::TerrainKind::Water)},
             {data::kTextGizmoSwamp, kindColour(sim::TerrainKind::Swamp)},
             {data::kTextGizmoLava, kindColour(sim::TerrainKind::Lava)},
             {data::kTextGizmoOres, kindColour(sim::TerrainKind::GoldMount)}}};

        // A mark on every vertex in the colour of its kind, which is what a tile's look comes from.
        class KindLayer final : public Layer {
        public:
            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            void primitives(const Source& source, const render::TileRect& visible, float pixelsPerTile,
                            render::MapDrawList& out) const override {
                if (pixelsPerTile < kMarkMinPixelsPerTile) {
                    return;
                }
                const sim::Terrain& terrain = *source.terrain;
                for (std::int32_t y = visible.y0; y <= visible.y1; ++y) {
                    for (std::int32_t x = visible.x0; x <= visible.x1; ++x) {
                        addMark(out, x, y, 56, kindColour(terrain.kindAt(x, y)));
                    }
                }
            }

        private:
            LayerInfo m_info{
                "terrain.kind", data::kTextGizmoGround, data::kTextGizmoTerrain, kNeedsTerrain, 0,
                kKindLegend};
        };

    }

    void addTerrainLayers(Registry& registry) {
        const auto add = [&registry](std::string_view id, std::uint32_t name, std::uint32_t group,
                                     std::span<const LegendEntry> legend, TileLayer::Colour colour,
                                     std::uint8_t minimapRank, std::uint8_t editorRank = 0,
                                     Swatch swatch = Swatch::Fill) {
            registry.add(std::make_unique<TileLayer>(
                LayerInfo{id, name, group, kNeedsTerrain, minimapRank, legend, editorRank}, colour, swatch));
        };
        add("tiles.locks", data::kTextGizmoReserved, data::kTextGizmoTiles, kLockLegend, lockColour, 3);
        add("tiles.overlays", data::kTextGizmoRoadWorks, data::kTextGizmoTiles, kOverlayLegend, overlayColour,
            4);
        add("tiles.base", data::kTextGizmoFixedLook, data::kTextGizmoTiles, kBaseLegend, baseColour, 5);
        add("tiles.deposits", data::kTextGizmoDeposits, data::kTextGizmoTiles, kDepositLegend, depositColour,
            2);
        add("tiles.mines", data::kTextGizmoMineSites, data::kTextGizmoTiles, kMineLegend, mineColour, 1, 4,
            Swatch::Outline);
        registry.add(std::make_unique<GridLayer>());
        add("terrain.height", data::kTextGizmoHeight, data::kTextGizmoTerrain, kHeightLegend, heightColour,
            13);
        registry.add(std::make_unique<KindLayer>());
        add("terrain.steepness", data::kTextGizmoSteepness, data::kTextGizmoTerrain, kSteepnessLegend,
            steepnessColour, 7, 3, Swatch::Hatch);
    }

}
