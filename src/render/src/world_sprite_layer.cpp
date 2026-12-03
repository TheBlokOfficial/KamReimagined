#include <kr/render/world_sprite_layer.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>
#include <utility>

namespace kr::render {

    namespace {

        constexpr std::int32_t kTile = kSpritePixelsPerTile;

        // The animations of a finished house (house-render.md §3.1, §8; Fire is a burning house's), in KaM
        // Remake's TKMHouseActionType order, which is the order they are drawn in.
        constexpr std::array<data::HouseAction, 19> kHouseActions{
            data::HouseAction::Work1,    data::HouseAction::Work2, data::HouseAction::Work3,
            data::HouseAction::Work4,    data::HouseAction::Work5, data::HouseAction::Smoke,
            data::HouseAction::Flagpole, data::HouseAction::Idle,  data::HouseAction::Flag1,
            data::HouseAction::Flag2,    data::HouseAction::Flag3, data::HouseAction::Fire1,
            data::HouseAction::Fire2,    data::HouseAction::Fire3, data::HouseAction::Fire4,
            data::HouseAction::Fire5,    data::HouseAction::Fire6, data::HouseAction::Fire7,
            data::HouseAction::Fire8};

        // Whether `action` is drawn for a house in this state; Work1..5 only for the worker's current step.
        bool drawsAction(data::HouseAction action, const HouseDrawItem& house) {
            switch (action) {
            case data::HouseAction::Work1:
            case data::HouseAction::Work2:
            case data::HouseAction::Work3:
            case data::HouseAction::Work4:
            case data::HouseAction::Work5:
                return house.state == sim::HouseWorkState::Work && house.work == action;
            case data::HouseAction::Smoke:
                return house.state == sim::HouseWorkState::Work;
            case data::HouseAction::Idle:
                return house.state == sim::HouseWorkState::Idle;
            case data::HouseAction::Fire1:
            case data::HouseAction::Fire2:
            case data::HouseAction::Fire3:
            case data::HouseAction::Fire4:
            case data::HouseAction::Fire5:
            case data::HouseAction::Fire6:
            case data::HouseAction::Fire7:
            case data::HouseAction::Fire8:
                return static_cast<std::uint32_t>(action) -
                           static_cast<std::uint32_t>(data::HouseAction::Fire1) <
                       house.fire;
            default:
                return true;
            }
        }

        bool followsWorkStep(data::HouseAction action) {
            return action <= data::HouseAction::Work5 || action == data::HouseAction::Idle;
        }

        const SpriteGeometry* geometryOf(std::span<const SpriteGeometry> sprites, std::int32_t slot) {
            if (slot < 0 || static_cast<std::size_t>(slot) >= sprites.size() ||
                !sprites[static_cast<std::size_t>(slot)].present()) {
                return nullptr;
            }
            return &sprites[static_cast<std::size_t>(slot)];
        }

        const data::HouseDatRecord* recordOf(const data::HouseDatFile& houseDat,
                                             const data::HouseTypeTable& houseTypes, std::uint8_t type) {
            if (type >= houseTypes.types.size()) {
                return nullptr;
            }
            const std::uint8_t scriptId = houseTypes.types[type].scriptId;
            if (scriptId >= houseDat.records.size() || !houseDat.records[scriptId].has_value()) {
                return nullptr;
            }
            return &*houseDat.records[scriptId];
        }

        std::int32_t reachOf(const SpriteGeometry& sprite, std::int32_t moveX, std::int32_t moveY) {
            const std::int32_t left = sprite.pivotX + moveX;
            const std::int32_t top = sprite.pivotY + moveY;
            return std::max({std::abs(left), std::abs(left + sprite.width), std::abs(top),
                             std::abs(top + sprite.height)});
        }

        // Remake's Feet.Y = Loc.Y + max(WoodPic, StonePic bottom) / 40 - 1.5 with Loc.Y = y + 1 (RP:788-792).
        std::int32_t houseSortKey(const data::HouseDatRecord& record, std::span<const SpriteGeometry> sprites,
                                  const SpriteGeometry& body, std::int32_t y) {
            std::int32_t bottom = body.pivotY + body.height;
            if (const SpriteGeometry* wood = geometryOf(sprites, record.woodPic)) {
                bottom = std::max(bottom, wood->pivotY + wood->height);
            }
            return (y * kTile - kTile / 2 + bottom) * kSortKeyScale;
        }

        struct HousePlacement {
            std::int32_t anchorX = 0; // top-left corner of the position tile, sprite pixels
            std::int32_t anchorY = 0; // the same, lifted
            std::int32_t sortKey = 0;
            std::uint32_t archiveBase = 0;
            // SpriteInstance::reserved0..2: fogFootCode(FogFoot::House) with the foot below the bottom plan
            // row, its fogFootSpan and the lift.
            std::uint32_t fogTile = 0;
            std::uint32_t fogSpan = 0;
            std::uint32_t lift = 0;
        };

        // The foot vertices of a house: the bottom edge of its lowest plan row (always the position row,
        // it holds the entrance), from the left vertex of its first tile to the right one of its last.
        std::uint32_t houseFootSpan(const data::HouseTypeDefinition& type, std::int32_t x) {
            const auto& row = type.plan[data::kHousePlanPositionRow];
            std::int32_t first = -1;
            std::int32_t last = -1;
            for (std::size_t column = 0; column < row.size(); ++column) {
                if (row[column] != data::HousePlanTile::None) {
                    const std::int32_t tile = x + static_cast<std::int32_t>(column) -
                                              static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                    first = first < 0 ? tile : first;
                    last = tile;
                }
            }
            return first < 0 ? fogFootSpan(x, x + 1) : fogFootSpan(std::max(first, 0), last + 1);
        }

        void addLayer(const HousePlacement& place, const SpriteGeometry& sprite, std::int32_t slot,
                      std::int32_t moveX, std::int32_t moveY, std::uint8_t team,
                      std::vector<SpriteInstance>& out, std::uint32_t reveal = kRevealFull) {
            out.push_back({place.anchorX + sprite.pivotX + moveX, place.anchorY + sprite.pivotY + moveY,
                           spriteWithTeam(place.archiveBase + static_cast<std::uint32_t>(slot), team),
                           place.sortKey, reveal, place.fogTile, place.fogSpan, place.lift});
        }

        // Build supply sprites (houses.dat slots 259.. timber, 266.. stone, one per count 1..6): their
        // BuildSupply move takes the place of the sprite pivot, as in Remake.
        constexpr std::int32_t kSupplySlot[2] = {259, 266};

        void addSupply(const HousePlacement& place, std::span<const SpriteGeometry> sprites,
                       const data::HouseDatRecord& record, std::size_t ware, std::uint32_t count,
                       std::vector<SpriteInstance>& out) {
            if (count == 0) {
                return;
            }
            const std::size_t level = std::min<std::size_t>(count, data::kHouseBuildSupplyLevels) - 1;
            const std::int32_t slot = kSupplySlot[ware] + static_cast<std::int32_t>(level);
            if (geometryOf(sprites, slot) == nullptr) {
                return;
            }
            const data::HouseBuildSupplyOffset& move = record.buildSupply[ware][level];
            out.push_back({place.anchorX + move.moveX, place.anchorY + move.moveY,
                           spriteWithTeam(place.archiveBase + static_cast<std::uint32_t>(slot), 0),
                           place.sortKey, kRevealFull, place.fogTile, place.fogSpan, place.lift});
        }

    }

    std::int32_t houseSpriteReach(const data::HouseDatFile& houseDat, std::span<const SpriteGeometry> sprites,
                                  const data::MarketLook* market) {
        std::int32_t reach = 0;
        std::vector<const data::HouseDatRecord*> all;
        for (const std::optional<data::HouseDatRecord>& record : houseDat.records) {
            if (record.has_value()) {
                all.push_back(&*record);
            }
        }
        std::optional<data::HouseDatRecord> marketRecord;
        if (market != nullptr) {
            marketRecord = market->asRecord();
            all.push_back(&*marketRecord);
            for (std::size_t ware = 0; ware < market->wares.size(); ++ware) {
                for (std::uint32_t n = 1; n <= market->wares[ware].count; ++n) {
                    if (const SpriteGeometry* sprite = geometryOf(sprites, market->wareSlot(ware, n))) {
                        reach = std::max(reach, reachOf(*sprite, market->wareOffsetX, market->wareOffsetY));
                    }
                }
            }
        }
        for (const data::HouseDatRecord* record : all) {
            if (const SpriteGeometry* body = geometryOf(sprites, record->stonePic)) {
                reach = std::max(reach, reachOf(*body, 0, 0));
            }
            if (const SpriteGeometry* wood = geometryOf(sprites, record->woodPic)) {
                reach = std::max(reach, reachOf(*wood, 0, 0));
            }
            for (std::size_t ware = 0; ware < 2; ++ware) {
                for (std::size_t level = 0; level < data::kHouseBuildSupplyLevels; ++level) {
                    const std::int32_t slot = kSupplySlot[ware] + static_cast<std::int32_t>(level);
                    if (const SpriteGeometry* supply = geometryOf(sprites, slot)) {
                        const data::HouseBuildSupplyOffset& move = record->buildSupply[ware][level];
                        // The move replaces the pivot, so cancel the pivot reachOf adds.
                        reach = std::max(reach, reachOf(*supply, move.moveX - supply->pivotX,
                                                        move.moveY - supply->pivotY));
                    }
                }
            }
            for (const data::HouseWareSprites* piles : {&record->supplyIn, &record->supplyOut}) {
                for (const auto& stack : *piles) {
                    for (const std::int16_t slot : stack) {
                        if (const SpriteGeometry* pile = geometryOf(sprites, slot)) {
                            reach = std::max(reach, reachOf(*pile, 0, 0));
                        }
                    }
                }
            }
            for (const data::HouseAction action : kHouseActions) {
                const data::HouseAnimLoop& anim = record->anim(action);
                for (std::size_t frame = 0; frame < anim.count; ++frame) {
                    if (const SpriteGeometry* sprite = geometryOf(sprites, anim.steps[frame])) {
                        reach = std::max(reach, reachOf(*sprite, anim.moveX, anim.moveY));
                    }
                }
            }
        }
        for (const data::HouseAnimLoop& anim : houseDat.beasts) {
            for (std::size_t frame = 0; frame < anim.count; ++frame) {
                if (const SpriteGeometry* sprite = geometryOf(sprites, anim.steps[frame])) {
                    reach = std::max(reach, reachOf(*sprite, anim.moveX, anim.moveY));
                }
            }
        }
        return reach;
    }

    TileRect houseClip(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                       std::int32_t mapHeight, std::int32_t reach) {
        // Widened even when `rows` is empty: a view just past the map's right or bottom edge has no rows of
        // its own, yet houses on the last rows and columns can reach into it.
        const TileRect rows = mapObjectClip(camera, viewport, mapWidth, mapHeight, reach);
        const std::int32_t margin = (std::max(reach, 0) + kTile - 1) / kTile;
        return {std::max(rows.x0 - margin, 0), std::max(rows.y0 - margin, 0),
                std::min(rows.x1 + margin, mapWidth), rows.y1};
    }

    void collectHouses(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                       const data::HouseDatFile& houseDat, const data::HouseTypeTable& houseTypes,
                       std::span<const SpriteGeometry> sprites, std::uint32_t archiveBase,
                       const TileRect& clip, std::uint32_t tick, std::vector<SpriteInstance>& out,
                       const data::MarketLook* market) {
        // The marketplace has no houses.dat record; its body and site run through the same code from one
        // built out of market.json.
        std::optional<data::HouseDatRecord> marketRecord;
        if (market != nullptr) {
            marketRecord = market->asRecord();
        }
        for (const HouseDrawItem& house : houses) {
            if (house.x < clip.x0 || house.x >= clip.x1 || house.y < clip.y0 || house.y >= clip.y1 ||
                house.type >= houseTypes.types.size()) {
                continue;
            }
            const data::HouseTypeDefinition& type = houseTypes.types[house.type];
            const data::HouseDatRecord* record = recordOf(houseDat, houseTypes, house.type);
            const bool isMarket = record == nullptr && marketRecord.has_value() && type.market;
            if (isMarket) {
                record = &*marketRecord;
            }
            const SpriteGeometry* body = record != nullptr ? geometryOf(sprites, record->stonePic) : nullptr;
            if (body == nullptr) {
                continue;
            }
            // One height for the whole house: the bottom left vertex of the position tile, LandExt[Y + 1, X]
            // (house-render.md §1), sampled exactly at the vertex so nothing is interpolated.
            const std::int32_t lift = spriteLiftAt(view, 2 * house.x * kTile, (house.y + 1) * kTile);
            const HousePlacement place{house.x * kTile,
                                       house.y * kTile - lift,
                                       houseSortKey(*record, sprites, *body, house.y),
                                       archiveBase,
                                       fogFootCode(FogFoot::House, house.y + 1),
                                       houseFootSpan(type, house.x),
                                       static_cast<std::uint32_t>(lift)};
            if (house.build != sim::BuildState::Done) {
                if (house.woodStep > 0) {
                    if (const SpriteGeometry* wood = geometryOf(sprites, record->woodPic)) {
                        addLayer(place, *wood, record->woodPic, 0, 0, 0, out, house.woodStep);
                    }
                }
                if (house.stoneStep > 0) {
                    addLayer(place, *body, record->stonePic, 0, 0, 0, out, house.stoneStep);
                }
                addSupply(place, sprites, *record, 0, house.woodSupply, out);
                addSupply(place, sprites, *record, 1, house.stoneSupply, out);
                continue;
            }
            addLayer(place, *body, record->stonePic, 0, 0, 0, out);
            if (isMarket) {
                // One stack: the ware with the most In + Out, none when the market holds nothing.
                if (const std::int32_t slot = market->wareSlot(house.marketWare, house.marketCount);
                    slot >= 0) {
                    if (const SpriteGeometry* stack = geometryOf(sprites, slot)) {
                        addLayer(place, *stack, slot, market->wareOffsetX, market->wareOffsetY, 0, out);
                    }
                }
                continue;
            }
            // Piles: the stack rule for every slot. The workshops' 5-place output shelf waits for G3.
            const auto addPiles = [&](const data::HouseWareSprites& table,
                                      const std::array<std::uint16_t, data::kHouseWareSlots>& counts) {
                for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                    if (counts[slot] == 0) {
                        continue;
                    }
                    const std::size_t level =
                        std::min<std::size_t>(counts[slot], data::kHouseWareStackSprites);
                    const std::int16_t pile = table[slot][level - 1];
                    if (geometryOf(sprites, pile) != nullptr) {
                        addLayer(place, *geometryOf(sprites, pile), pile, 0, 0, 0, out);
                    }
                }
            };
            addPiles(record->supplyIn, house.wareIn);
            addPiles(record->supplyOut, house.wareOut);
            const auto team = static_cast<std::uint8_t>(house.owner < 255 ? house.owner + 1 : 0);
            const std::optional<std::uint8_t> beastSet = type.beastAnimSet;
            // Only the beast houses draw Work last (Remake's Paint override); the rest keep enum order.
            const auto addActions = [&](bool work, bool all = false, bool fire = false) {
                for (const data::HouseAction action : kHouseActions) {
                    if ((action >= data::HouseAction::Fire1) != fire) {
                        continue;
                    }
                    if (!all && !fire && (action <= data::HouseAction::Work5) != work) {
                        continue;
                    }
                    const data::HouseAnimLoop& anim = record->anim(action);
                    if (anim.count == 0 || type.hides(action) || !drawsAction(action, house)) {
                        continue;
                    }
                    const std::uint32_t frame =
                        followsWorkStep(action) ? (house.workStep > 0 ? house.workStep - 1 : 0) : tick;
                    const std::int16_t step = anim.steps[frame % anim.count];
                    if (const SpriteGeometry* sprite = geometryOf(sprites, step)) {
                        addLayer(place, *sprite, step, anim.moveX, anim.moveY, team, out);
                    }
                }
            };
            if (!beastSet) {
                addActions(false, true);
                addActions(false, true, true);
                continue;
            }
            addActions(false);
            // The beasts stand between the house's own animations and the breeder's Work layers.
            for (std::size_t slot = 0; slot < house.beastAge.size(); ++slot) {
                if (house.beastAge[slot] == 0) {
                    continue;
                }
                const std::size_t stage = std::min<std::size_t>(house.beastAge[slot], 3) - 1;
                const data::HouseAnimLoop& anim =
                    houseDat.beasts[data::houseDatBeastIndex(*beastSet, slot, stage)];
                if (anim.count == 0) {
                    continue;
                }
                const std::int16_t step = anim.steps[tick % anim.count];
                if (const SpriteGeometry* sprite = geometryOf(sprites, step)) {
                    addLayer(place, *sprite, step, anim.moveX, anim.moveY, 0, out);
                }
            }
            addActions(true);
            addActions(false, true, true);
        }
    }

    void SpriteSorter::sort(std::vector<SpriteInstance>& instances) {
        assert(instances.size() <= std::numeric_limits<std::uint32_t>::max());
        // Keys are unique once the index of addition is their low half, so the unstable, non-allocating
        // std::sort gives the stable order without std::stable_sort's per-call buffer.
        m_order.clear();
        for (std::size_t i = 0; i < instances.size(); ++i) {
            const std::uint32_t biasedKey = static_cast<std::uint32_t>(instances[i].sortKey) ^ 0x8000'0000U;
            m_order.push_back((std::uint64_t{biasedKey} << 32U) | i);
        }
        std::sort(m_order.begin(), m_order.end());
        m_sorted.clear();
        m_draw.clear();
        for (const std::uint64_t entry : m_order) {
            const auto index = static_cast<std::uint32_t>(entry & 0xFFFF'FFFFU);
            m_draw.push_back(index);
            m_sorted.push_back(instances[index]);
        }
        instances.swap(m_sorted); // both buffers keep their capacity for the next call
    }

    WorldSpriteLayer::WorldSpriteLayer(SpriteRenderer renderer, WorldArchiveGeometry archives,
                                       const MapElementTable& elements, data::HouseDatFile houseDat,
                                       data::HouseTypeTable houseTypes,
                                       std::optional<data::MarketLook> market,
                                       std::span<const data::MapObjectRules> objectRules)
        : m_renderer(std::move(renderer)), m_archives(std::move(archives)), m_elements(elements),
          m_houseDat(std::move(houseDat)), m_houseTypes(std::move(houseTypes)), m_market(std::move(market)),
          m_objectExtent(mapObjectSpriteExtent(m_elements, geometry(WorldArchive::Trees))),
          m_houseReach(
              houseSpriteReach(m_houseDat, geometry(WorldArchive::Houses), m_market ? &*m_market : nullptr)) {
        std::ranges::copy(objectRules.first(std::min(objectRules.size(), m_objectRules.size())),
                          m_objectRules.begin());
        assert(m_renderer.archiveCount() == kWorldArchiveCount);
        // collectMapObjects emits archive slots, which are global slots only for the first archive.
        assert(m_renderer.archiveBase(static_cast<std::size_t>(WorldArchive::Trees)) == 0);
    }

    void WorldSpriteLayer::setTeamColors(std::span<const data::Rgb8> colors) {
        m_renderer.setTeamColors(colors);
    }

    std::uint32_t WorldSpriteLayer::archiveBase(WorldArchive archive) const noexcept {
        return m_renderer.archiveBase(static_cast<std::size_t>(archive));
    }

    void WorldSpriteLayer::drawDecals(std::span<const GroundDecal> decals, std::uint32_t heightsTexture,
                                      const TerrainCamera& camera, Viewport viewport) const {
        m_renderer.drawDecals(decals, heightsTexture, camera, viewport, m_fogTexture);
    }

    std::span<const SpriteGeometry> WorldSpriteLayer::geometry(WorldArchive archive) const noexcept {
        return m_archives[static_cast<std::size_t>(archive)];
    }

    void WorldSpriteLayer::beginFrame(const sim::TerrainView& view, const TerrainCamera& camera,
                                      Viewport viewport, std::uint32_t tick) {
        m_frame = {view, camera, viewport, tick};
        m_frameOpen = true;
        m_instances.clear();
        collectMapObjects(view, m_elements, geometry(WorldArchive::Trees),
                          mapObjectClip(camera, viewport, view.width, view.height, m_objectExtent), tick,
                          m_instances, m_objectRules);
    }

    void WorldSpriteLayer::addFallingTrees(std::vector<FallingTree>& trees) {
        assert(m_frameOpen && "addFallingTrees outside beginFrame..finishFrame");
        collectFallingTrees(m_frame.view, m_elements, geometry(WorldArchive::Trees), m_frame.tick, trees,
                            m_instances, m_objectRules);
    }

    void WorldSpriteLayer::addHouses(std::span<const HouseDrawItem> houses) {
        // Without beginFrame the frame's view, camera and list are a previous frame's or empty.
        assert(m_frameOpen && "addHouses outside beginFrame..finishFrame");
        const sim::TerrainView& view = m_frame.view;
        collectHouses(view, houses, m_houseDat, m_houseTypes, geometry(WorldArchive::Houses),
                      archiveBase(WorldArchive::Houses),
                      houseClip(m_frame.camera, m_frame.viewport, view.width, view.height, m_houseReach),
                      m_frame.tick, m_instances, m_market ? &*m_market : nullptr);
    }

    std::uint32_t WorldSpriteLayer::addSprites(std::span<const SpriteInstance> sprites) {
        assert(m_frameOpen && "addSprites outside beginFrame..finishFrame");
        const auto base = static_cast<std::uint32_t>(m_instances.size());
        m_instances.insert(m_instances.end(), sprites.begin(), sprites.end());
        return base;
    }

    void WorldSpriteLayer::finishFrame() {
        assert(m_frameOpen && "finishFrame without beginFrame");
        m_frameOpen = false;
        m_sorter.sort(m_instances);
        m_renderer.draw(m_instances, m_frame.camera, m_frame.viewport, m_fogTexture);
    }

    std::span<const std::uint32_t> WorldSpriteLayer::lastFrameOrder() const noexcept {
        return m_sorter.order();
    }

    void WorldSpriteLayer::draw(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                                const TerrainCamera& camera, Viewport viewport, std::uint32_t tick) {
        beginFrame(view, camera, viewport, tick);
        addHouses(houses);
        finishFrame();
    }

}
