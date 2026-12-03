#pragma once

#include <kr/data/color.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/market_look.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::render {

    // Finished houses as KaM Remake draws them (docs/research/kam-remake/house-render.md, ADR-0007 pkt 4), in
    // the same sprite pixels and terrain lift as map objects.

    // One finished house to draw; `game` builds the list from the world (and filters it by fog of war).
    struct HouseDrawItem {
        std::uint8_t type = 0;  // HouseTypeDefinition::id
        std::uint8_t owner = 0; // team colour owner + 1 (owner 255 draws without colour)
        std::int32_t x = 0;     // house position, KaM Remake's Position - 1: the bottom right plan tile
        std::int32_t y = 0;
        sim::HouseWorkState state = sim::HouseWorkState::Empty;
        std::optional<data::HouseAction> work = std::nullopt;       // Work1..Work5 of the worker's house step
        std::uint32_t workStep = 0;                                 // KaM Remake WorkAnimStep
        std::array<std::uint16_t, data::kHouseWareSlots> wareIn{};  // wares per input slot
        std::array<std::uint16_t, data::kHouseWareSlots> wareOut{}; // wares per output slot
        std::array<std::uint8_t, 5> beastAge{}; // swine farm and stables: 0 none, 1..3 growth stage
        // Construction (build != Done): the wood and stone bodies' reveal in 0..kRevealFull
        // (houseBuildSteps) and the delivered, unused timber and stone shown beside the site. A site has no
        // piles, animations or state.
        sim::BuildState build = sim::BuildState::Done;
        std::uint16_t woodStep = static_cast<std::uint16_t>(kRevealFull);
        std::uint16_t stoneStep = static_cast<std::uint16_t>(kRevealFull);
        std::uint8_t woodSupply = 0;
        std::uint8_t stoneSupply = 0;
        // Marketplace: the ware (id) with the most In + Out and that count; marketWare 0xFF = none.
        std::uint8_t marketWare = 0xFF;
        std::uint16_t marketCount = 0;
        std::uint8_t fire = 0; // burning fires of a finished house, 0..8 (houseFireLevel); sites have none
    };

    // How many of Fire1..Fire8 a house shows: Fire N while damage > (N - 1) * (maxHealth / 8), so any damage
    // shows Fire1 and damage above 7/8 of the health shows all eight (KaM Remake's cumulative house fire).
    [[nodiscard]] constexpr std::uint8_t houseFireLevel(std::int32_t damage,
                                                        std::int32_t maxHealth) noexcept {
        if (damage <= 0) {
            return 0;
        }
        const std::int32_t step = maxHealth / 8;
        if (step <= 0) {
            return 8;
        }
        return static_cast<std::uint8_t>(std::min<std::int32_t>((damage - 1) / step + 1, 8));
    }

    // How far, in sprite pixels, any layer collectHouses can draw reaches from its house's anchor in any
    // direction, the input of houseClip; includes the marketplace's layers when `market` is given.
    [[nodiscard]] std::int32_t houseSpriteReach(const data::HouseDatFile& houseDat,
                                                std::span<const SpriteGeometry> sprites,
                                                const data::MarketLook* market = nullptr);

    // Positions whose house can show in the view, clipped to the map: mapObjectClip with `reach` as the
    // sprite extent, widened by `reach` (rounded up to tiles) to the left, right and top as well.
    [[nodiscard]] TileRect houseClip(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                                     std::int32_t mapHeight, std::int32_t reach);

    // Appends the sprites of the houses whose position lies in `clip` to `out`, unsorted, in list order. Per
    // house, in this order: the body (StonePic, no team colour), the input ware piles (SupplyIn[slot]
    // [min(count, 5) - 1], none for count 0), the output piles (SupplyOut, the same), then the animations
    // that have frames, with MoveX / MoveY and team colour owner + 1, in HouseAction order: the item's Work
    // action and Smoke in state Work, Flagpole always, Idle in state Idle, Flag1..3 always. Work and Idle
    // show frame max(workStep - 1, 0) mod count; Smoke, Flagpole and the flags steps[tick mod count].
    // Last come Fire1..Fire`fire`, with steps[tick mod count] like the flags.
    // A house under construction (build != Done) has no piles, animations or flag; its layers are: the wood
    // body (WoodPic, revealed by woodStep, omitted at 0), the stone body (StonePic over it, stoneStep,
    // omitted at 0), then the timber and stone supply sprites (houses.dat sprites 260 + n - 1 and 267 + n -
    // 1, n = supply count clamped to 6, none for 0) placed at BuildSupply's move from the anchor instead of
    // the sprite pivot, all without team colour. A body drawn at kRevealFull is drawn whole. Every layer is
    // lifted by the height of the one vertex (x, y + 1) and carries the body's sort key: 40 * y - 20 + the
    // lower bottom edge of StonePic and WoodPic, without the lift, in kSortKeyScale units. Sprites are global
    // slots: `archiveBase` + houses.dat sprite index, `sprites` being the houses archive. Skipped: unknown
    // types, types without a houses.dat record (marketplace), houses without a body sprite, animations the
    // type hides (HouseTypeDefinition::hiddenActions) and frames whose slot is negative or empty.
    // `market` (optional) is the marketplace's look: a type with HouseTypeDefinition::market is drawn from it
    // as if it had a record, its body and site as above, then the one ware stack (marketWare, marketCount)
    // at the ware offset; it has no piles or animations. Without it the marketplace is skipped.
    void collectHouses(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                       const data::HouseDatFile& houseDat, const data::HouseTypeTable& houseTypes,
                       std::span<const SpriteGeometry> sprites, std::uint32_t archiveBase,
                       const TileRect& clip, std::uint32_t tick, std::vector<SpriteInstance>& out,
                       const data::MarketLook* market = nullptr);

    // Stable sort by sortKey: ties keep the order of addition, which is KaM Remake's tie rule. The buffers
    // are kept between calls, so sorting a list no longer than an earlier one allocates nothing.
    class SpriteSorter {
    public:
        // Precondition: instances.size() < 2^32.
        void sort(std::vector<SpriteInstance>& instances);

        // After sort: the indices the sorted list's sprites had before it (the order of addition), in the
        // sorted order, so order()[i] says which added sprite is now at instances[i]. Valid until the next
        // sort.
        [[nodiscard]] std::span<const std::uint32_t> order() const noexcept { return m_draw; }

    private:
        std::vector<std::uint64_t> m_order; // biased key << 32 | index of addition
        std::vector<std::uint32_t> m_draw;
        std::vector<SpriteInstance> m_sorted;
    };

    // The archives of the world sprite list, in their order in the renderer (ADR-0008 pkt 5).
    // Gui is GUI.rxx: cursor marks, ropes and tablets that lie on the world.
    enum class WorldArchive : std::uint8_t { Trees, Houses, Units, Gui };
    inline constexpr std::size_t kWorldArchiveCount = 4;
    // Sprite geometry per archive, indexed by WorldArchive.
    using WorldArchiveGeometry = std::array<std::vector<SpriteGeometry>, kWorldArchiveCount>;

    // Map objects, houses and units of a frame in one list, sorted once and drawn in one go. A frame is
    // beginFrame (map objects), then houses and ready sprites added in KaM Remake's tie order (per player:
    // units, flags, houses; animals last), then finishFrame; draw does it for objects and houses alone.
    // Adding or finishing outside beginFrame..finishFrame is a programming error (assert).
    class WorldSpriteLayer {
    public:
        // `renderer` was created from kWorldArchiveCount archives in WorldArchive order: Trees_a.rxx,
        // Houses_a.rxx, Units_a.rxx, GUI.rxx (any may be empty when its files are missing); `archives` is
        // their geometry.
        WorldSpriteLayer(SpriteRenderer renderer, WorldArchiveGeometry archives,
                         const MapElementTable& elements, data::HouseDatFile houseDat,
                         data::HouseTypeTable houseTypes,
                         std::optional<data::MarketLook> market = std::nullopt,
                         std::span<const data::MapObjectRules> objectRules = {});

        // Player colours in owner order, then the two selection colours (withSelectionColors).
        void setTeamColors(std::span<const data::Rgb8> colors);

        // Global slot of the archive's first sprite: a sprite with 0-based index i in that archive (unit.dat
        // and houses.dat steps) is slot archiveBase(archive) + i, see spriteWithTeam.
        [[nodiscard]] std::uint32_t archiveBase(WorldArchive archive) const noexcept;
        [[nodiscard]] std::span<const SpriteGeometry> geometry(WorldArchive archive) const noexcept;

        // Starts a frame with the map objects visible in the view; same viewport contract as
        // TerrainRenderer::draw, `tick` is the same simulation tick. `view` must outlive the frame.
        void beginFrame(const sim::TerrainView& view, const TerrainCamera& camera, Viewport viewport,
                        std::uint32_t tick);
        // Adds the visible `houses` (collectHouses).
        void addHouses(std::span<const HouseDrawItem> houses);
        // Adds the falling `trees` (collectFallingTrees), erasing the finished ones. Call right after
        // beginFrame so a fall sits after the objects.
        void addFallingTrees(std::vector<FallingTree>& trees);
        // Adds sprites placed by the caller (units, flags): global slots with team colour, sortKey in
        // kSortKeyScale units on the same scale as objects and houses. Not clipped. Returns the frame index
        // of the first sprite added: the call's n sprites are the frame indices [base, base + n), after the
        // map objects and houses added so far.
        std::uint32_t addSprites(std::span<const SpriteInstance> sprites);
        // Sorts the frame's list (SpriteSorter) and draws it over what is already drawn.
        void finishFrame();
        // TerrainRenderer::fogTexture() for the following frames (0: no fog): map objects, houses and the
        // sprites added by the caller are darkened by the fog at their foot. Set it each frame, the texture
        // is replaced by TerrainRenderer::setTerrain().
        void setFogTexture(std::uint32_t texture) noexcept { m_fogTexture = texture; }
        // The last finished frame in draw order (back to front, SpriteSorter's order) as frame indices, the
        // order of addition counted from the map objects: what a picking test walks from the end to find the
        // sprite nearest to the viewer, keeping the indices in the range addSprites returned for its own.
        // Valid until the next beginFrame.
        [[nodiscard]] std::span<const std::uint32_t> lastFrameOrder() const noexcept;

        // Draws ground decals (SpriteRenderer::drawDecals); the slots are global, see archiveBase. Meant
        // after the terrain and before the frame's sprites.
        void drawDecals(std::span<const GroundDecal> decals, std::uint32_t heightsTexture,
                        const TerrainCamera& camera, Viewport viewport) const;

        // beginFrame, addHouses(houses), finishFrame.
        void draw(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                  const TerrainCamera& camera, Viewport viewport, std::uint32_t tick);

    private:
        struct Frame {
            sim::TerrainView view;
            TerrainCamera camera;
            Viewport viewport;
            std::uint32_t tick = 0;
        };

        SpriteRenderer m_renderer;
        WorldArchiveGeometry m_archives;
        MapElementTable m_elements;
        data::HouseDatFile m_houseDat;
        data::HouseTypeTable m_houseTypes;
        std::optional<data::MarketLook> m_market;
        std::int32_t m_objectExtent = 0;
        std::int32_t m_houseReach = 0;
        std::array<data::MapObjectRules, 256>
            m_objectRules{}; // copy of the constructor's span, ids past it default
        Frame m_frame;
        std::uint32_t m_fogTexture = 0;
        bool m_frameOpen = false; // between beginFrame and finishFrame; add* and finishFrame need it
        std::vector<SpriteInstance> m_instances; // reused every frame
        SpriteSorter m_sorter;
    };

}
