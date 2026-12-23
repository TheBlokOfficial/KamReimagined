#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/plan.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

// The placement query (ADR-0018 point 6, economy-g2-construction.md P5-P13): one rule for the plan commands
// and the build cursor. Computed on demand from World, without a cached build passability (P11); it reads
// and never changes anything.

namespace kr::sim {

    // What the query needs from state later slices add; the defaults: no plans, every tile revealed and the
    // live ground (no fog of war). Whether the hand may build the type (K2) comes from World::houseUnlocked.
    // An implementation must be deterministic and must not change state.
    class BuildQueryInputs {
    public:
        BuildQueryInputs() = default;
        BuildQueryInputs(const BuildQueryInputs&) = default;
        BuildQueryInputs& operator=(const BuildQueryInputs&) = default;
        virtual ~BuildQueryInputs() = default;

        // Every plan on `tile`, of any hand, in the tile index's fixed order.
        [[nodiscard]] virtual std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept;
        [[nodiscard]] virtual bool revealed(std::uint8_t hand, TilePos tile) const noexcept;
        // Whether the query reads the live ground; else the ground as the hand believes it (ADR-0029 player
        // view: World::playerTile, playerSurroundings), so the cursor and the commands leak nothing.
        [[nodiscard]] virtual bool live() const noexcept;
    };

    // The inputs of `world` today: its plans (World::plansAt), its fog, where a plan needs a tile the hand
    // has explored, visible or not (ADR-0029 S7), and the hand's view of the ground unless `live`, which
    // only opening a site wants (its builder stands there). Valid while `world` lives.
    class WorldBuildInputs : public BuildQueryInputs {
    public:
        explicit WorldBuildInputs(const World& world, bool live = false) noexcept
            : m_world(&world), m_live(live) {}

        [[nodiscard]] std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept override;
        [[nodiscard]] bool revealed(std::uint8_t hand, TilePos tile) const noexcept override;
        [[nodiscard]] bool live() const noexcept override { return m_live; }

    private:
        const World* m_world;
        bool m_live;
    };

    // Build cursor marks (P13; the GUI maps them to KaM Remake's TC_OUTLINE, TC_ENTRANCE, TC_BLOCK,
    // TC_BLOCK_ENTRANCE and TC_BLOCK_MINE).
    enum class MarkerKind : std::uint8_t { Outline, Entrance, Block, BlockEntrance, BlockMine };

    struct PlacementMarker {
        TilePos tile;
        MarkerKind kind = MarkerKind::Outline;

        friend bool operator==(const PlacementMarker&, const PlacementMarker&) = default;
    };

    // A candidate house plan: one mark per tile, on the map only, row by row from the north-west of the
    // plan area and its one-tile ring. `valid` iff every footprint tile is on the map and marked Outline or
    // Entrance and the hand may build the type; that is also what the place command accepts (P12).
    struct HousePlanCheck {
        static constexpr std::size_t kMaxMarkers = 36; // the 4x4 plan area and its ring

        bool valid = false;
        std::array<PlacementMarker, kMaxMarkers> markerSlots{};
        std::size_t markerCount = 0;

        [[nodiscard]] std::span<const PlacementMarker> markers() const noexcept {
            return std::span<const PlacementMarker>(markerSlots).first(markerCount);
        }
    };

    // True when the ground of a tile is level enough for a house to stand on it: the slope rule of
    // checkHousePlan, stricter than walking's. An iron or gold mine does not use it. `cornerHeights` as in
    // TileSurroundings.
    [[nodiscard]] bool heightAllowsHouse(const std::array<std::int32_t, 4>& cornerHeights,
                                         HeightScale scale) noexcept;

    // True when the ground of a tile can carry a house: no object or one a build removes, level enough
    // (heightAllowsHouse) and roadable. Only the tile's ground: fields, locks and the free tile at the map
    // edge are checkHousePlan's.
    [[nodiscard]] bool groundAllowsHouse(const TileSurroundings& ground,
                                         const PassabilityRules& rules) noexcept;

    // House plan of type id `type` anchored at (x, y) as House is (P5-P7, P13). An iron or gold mine's
    // footprint tiles need the terrain's ore bit instead of house ground (P8); a failing one is BlockMine. An
    // unknown type: invalid, no marks.
    [[nodiscard]] HousePlanCheck checkHousePlan(const World& world, const BuildQueryInputs& inputs,
                                                std::uint8_t hand, std::uint8_t type, std::int32_t x,
                                                std::int32_t y) noexcept;

    // A road (P9), corn or wine (P10) plan of `hand` on `tile`; false for PlanKind::House. A tile holding an
    // own or allied plan of any kind refuses it, and so does one `inputs` does not reveal; toggling an own
    // plan off is the command's business.
    [[nodiscard]] bool canPlanField(const World& world, const BuildQueryInputs& inputs, std::uint8_t hand,
                                    TilePos tile, PlanKind kind) noexcept;

    // Every plan on `tile`, of any hand.
    [[nodiscard]] std::span<const PlanOnTile> planAt(const BuildQueryInputs& inputs, TilePos tile) noexcept;

    // The living house covering `tile` (World::houseAt).
    [[nodiscard]] EntityId<House> houseAt(const World& world, TilePos tile) noexcept;

}
