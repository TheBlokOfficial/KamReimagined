#include <kr/render/world_sprite_layer.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <utility>

namespace kr::render {

    namespace {

        constexpr std::int32_t kTile = kSpritePixelsPerTile;

        // The animations of a finished house without a worker (house-render.md §3.1), in KaM Remake's
        // TKMHouseActionType order, which is the order they are drawn in.
        constexpr std::array<data::HouseAction, 4> kIdleHouseActions{
            data::HouseAction::Flagpole, data::HouseAction::Flag1, data::HouseAction::Flag2,
            data::HouseAction::Flag3};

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
            return y * kTile - kTile / 2 + bottom;
        }

        struct HousePlacement {
            std::int32_t anchorX = 0; // top-left corner of the position tile, sprite pixels
            std::int32_t anchorY = 0; // the same, lifted
            std::int32_t sortKey = 0;
            std::uint32_t archiveBase = 0;
        };

        void addLayer(const HousePlacement& place, const SpriteGeometry& sprite, std::int32_t slot,
                      std::int32_t moveX, std::int32_t moveY, std::uint8_t team,
                      std::vector<SpriteInstance>& out) {
            out.push_back({place.anchorX + sprite.pivotX + moveX, place.anchorY + sprite.pivotY + moveY,
                           spriteWithTeam(place.archiveBase + static_cast<std::uint32_t>(slot), team),
                           place.sortKey});
        }

    }

    std::int32_t houseSpriteReach(const data::HouseDatFile& houseDat,
                                  std::span<const SpriteGeometry> sprites) {
        std::int32_t reach = 0;
        for (const std::optional<data::HouseDatRecord>& record : houseDat.records) {
            if (!record.has_value()) {
                continue;
            }
            if (const SpriteGeometry* body = geometryOf(sprites, record->stonePic)) {
                reach = std::max(reach, reachOf(*body, 0, 0));
            }
            for (const data::HouseAction action : kIdleHouseActions) {
                const data::HouseAnimLoop& anim = record->anim(action);
                for (std::size_t frame = 0; frame < anim.count; ++frame) {
                    if (const SpriteGeometry* sprite = geometryOf(sprites, anim.steps[frame])) {
                        reach = std::max(reach, reachOf(*sprite, anim.moveX, anim.moveY));
                    }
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
                       const TileRect& clip, std::uint32_t tick, std::vector<SpriteInstance>& out) {
        const std::size_t first = out.size();
        for (const HouseDrawItem& house : houses) {
            if (house.x < clip.x0 || house.x >= clip.x1 || house.y < clip.y0 || house.y >= clip.y1) {
                continue;
            }
            const data::HouseDatRecord* record = recordOf(houseDat, houseTypes, house.type);
            const SpriteGeometry* body = record != nullptr ? geometryOf(sprites, record->stonePic) : nullptr;
            if (body == nullptr) {
                continue;
            }
            const data::HouseTypeDefinition& type = houseTypes.types[house.type];
            // One height for the whole house: the bottom left vertex of the position tile, LandExt[Y + 1, X]
            // (house-render.md §1), sampled exactly at the vertex so nothing is interpolated.
            const std::int32_t lift = spriteLiftAt(view, 2 * house.x * kTile, (house.y + 1) * kTile);
            const HousePlacement place{house.x * kTile, house.y * kTile - lift,
                                       houseSortKey(*record, sprites, *body, house.y), archiveBase};
            addLayer(place, *body, record->stonePic, 0, 0, 0, out);
            const auto team = static_cast<std::uint8_t>(house.owner < 255 ? house.owner + 1 : 0);
            for (const data::HouseAction action : kIdleHouseActions) {
                const data::HouseAnimLoop& anim = record->anim(action);
                if (anim.count == 0 || type.hides(action)) {
                    continue;
                }
                const std::int16_t step = anim.steps[tick % anim.count];
                if (const SpriteGeometry* sprite = geometryOf(sprites, step)) {
                    addLayer(place, *sprite, step, anim.moveX, anim.moveY, team, out);
                }
            }
        }
        std::stable_sort(
            out.begin() + static_cast<std::ptrdiff_t>(first), out.end(),
            [](const SpriteInstance& a, const SpriteInstance& b) { return a.sortKey < b.sortKey; });
    }

    WorldSpriteLayer::WorldSpriteLayer(SpriteRenderer renderer, std::vector<SpriteGeometry> trees,
                                       std::vector<SpriteGeometry> houses, const MapElementTable& elements,
                                       data::HouseDatFile houseDat, data::HouseTypeTable houseTypes)
        : m_renderer(std::move(renderer)), m_trees(std::move(trees)), m_houses(std::move(houses)),
          m_elements(elements), m_houseDat(std::move(houseDat)), m_houseTypes(std::move(houseTypes)),
          m_objectExtent(mapObjectSpriteExtent(m_elements, m_trees)),
          m_houseReach(houseSpriteReach(m_houseDat, m_houses)) {
        assert(m_renderer.archiveCount() == 2);
    }

    void WorldSpriteLayer::setTeamColors(std::span<const data::Rgb8> colors) {
        m_renderer.setTeamColors(colors);
    }

    void WorldSpriteLayer::draw(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                                const TerrainCamera& camera, Viewport viewport, std::uint32_t tick) {
        m_instances.clear();
        // The trees archive is the first, so its slots are global slots already.
        collectMapObjects(view, m_elements, m_trees,
                          mapObjectClip(camera, viewport, view.width, view.height, m_objectExtent), tick,
                          m_instances);
        const auto objectsEnd = static_cast<std::ptrdiff_t>(m_instances.size());
        collectHouses(view, houses, m_houseDat, m_houseTypes, m_houses, m_renderer.archiveBase(1),
                      houseClip(camera, viewport, view.width, view.height, m_houseReach), tick, m_instances);
        // Both runs are sorted; the merge is stable, so objects stay before houses on equal keys.
        std::inplace_merge(
            m_instances.begin(), m_instances.begin() + objectsEnd, m_instances.end(),
            [](const SpriteInstance& a, const SpriteInstance& b) { return a.sortKey < b.sortKey; });
        m_renderer.draw(m_instances, camera, viewport);
    }

}
