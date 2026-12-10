#include <kr/core/archive.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <bit>
#include <optional>
#include <type_traits>
#include <utility>

namespace kr::sim {

    namespace {

        constexpr std::size_t kMaxTiles = std::size_t{Terrain::kMaxEdge} * std::size_t{Terrain::kMaxEdge};
        constexpr std::uint32_t kMaxSources = 1U << 20;

        [[nodiscard]] std::uint8_t radiusOf(std::int32_t sight) noexcept {
            return static_cast<std::uint8_t>(std::clamp(sight, 0, 255));
        }

        // The distance along one axis from a tile's nearer corner to vertex `v`.
        [[nodiscard]] std::int64_t cornerGap(std::int32_t t, std::int32_t v) noexcept {
            return t > v ? t - v : (t + 1 < v ? v - t - 1 : 0);
        }

        template <class Out> void addDisc(std::int32_t vx, std::int32_t vy, std::int32_t radius, Out& out) {
            const std::int64_t r2 = std::int64_t{radius} * radius;
            for (std::int32_t dy = vy - radius - 1; dy <= vy + radius; ++dy) {
                for (std::int32_t dx = vx - radius - 1; dx <= vx + radius; ++dx) {
                    const std::int64_t gx = cornerGap(dx, vx);
                    const std::int64_t gy = cornerGap(dy, vy);
                    if (gx * gx + gy * gy <= r2) {
                        out.push_back({dx, dy});
                    }
                }
            }
        }

        // Whether any of the (up to) 4 tiles sharing vertex index `vertex` of a `width` x `height` tile map
        // passes `test(tile)`.
        template <class Test>
        [[nodiscard]] bool anyTileAtVertex(std::uint32_t vertex, std::int32_t width, std::int32_t height,
                                           const Test& test) {
            const auto vertexWidth = static_cast<std::uint32_t>(width) + 1U;
            const auto vx = static_cast<std::int32_t>(vertex % vertexWidth);
            const auto vy = static_cast<std::int32_t>(vertex / vertexWidth);
            for (std::int32_t ty = vy - 1; ty <= vy; ++ty) {
                for (std::int32_t tx = vx - 1; tx <= vx; ++tx) {
                    if (tx >= 0 && tx < width && ty >= 0 && ty < height && test(TilePos{tx, ty})) {
                        return true;
                    }
                }
            }
            return false;
        }

    }

    SeenHouse seenHouseOf(EntityId<House> id, const House& house) noexcept {
        const bool site = house.buildState != BuildState::Done;
        const auto supply = [site](std::uint16_t count) {
            return static_cast<std::uint8_t>(site ? std::min<std::uint16_t>(count, 255) : 0);
        };
        return {id.slot,
                id.generation,
                house.x,
                house.y,
                house.owner,
                house.type,
                house.buildState,
                house.progress,
                house.damage,
                supply(house.wareIn[0]),
                supply(house.wareIn[1])};
    }

    FogState::FogState(std::int32_t width, std::int32_t height) : m_width(width), m_height(height) {
        start(FogMode::Classic);
        setReceivers({});
    }

    void FogState::start(FogMode mode) {
        m_mode = mode;
        m_knowsAll = 0;
        for (std::vector<std::uint8_t>& plane : m_explored) {
            plane.clear();
        }
        for (std::vector<std::uint16_t>& plane : m_viewers) {
            plane.clear();
        }
        for (std::vector<SeenHouse>& records : m_seenHouses) {
            records.clear();
        }
        for (std::vector<SeenTile>& entries : m_seenTiles) {
            entries.clear();
        }
        for (std::vector<SeenVertex>& entries : m_seenVertices) {
            entries.clear();
        }
        m_viewerHands.clear();
        m_unitSources.clear();
        m_houseSources.clear();
    }

    void FogState::setReceivers(const FogReceivers& receivers) noexcept {
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            m_receivers[hand] = receivers[hand] & ((1U << kMaxPlayers) - 1U) & ~(1U << hand);
            m_feeders[hand] = 1U << hand;
        }
        for (std::uint32_t from = 0; from < kMaxPlayers; ++from) {
            for (std::uint32_t to = 0; to < kMaxPlayers; ++to) {
                if (((m_receivers[from] >> to) & 1U) != 0) {
                    m_feeders[to] |= 1U << from;
                }
            }
        }
    }

    std::size_t FogState::tileIndex(TilePos tile) const noexcept {
        return static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(m_width) +
               static_cast<std::size_t>(tile.x);
    }

    bool FogState::isExplored(std::uint8_t hand, TilePos tile) const noexcept {
        if (hand >= kMaxPlayers) {
            return true;
        }
        if (tile.x < 0 || tile.y < 0 || tile.x >= m_width || tile.y >= m_height) {
            return false;
        }
        const std::vector<std::uint8_t>& plane = m_explored[hand];
        const std::size_t index = tileIndex(tile);
        return !plane.empty() && ((plane[index >> 3U] >> (index & 7U)) & 1U) != 0;
    }

    bool FogState::isVisible(std::uint8_t hand, TilePos tile) const noexcept {
        if (m_mode == FogMode::Classic || hand >= kMaxPlayers) {
            return isExplored(hand, tile);
        }
        if (tile.x < 0 || tile.y < 0 || tile.x >= m_width || tile.y >= m_height) {
            return false;
        }
        const std::size_t index = tileIndex(tile);
        for (std::uint32_t feeders = m_feeders[hand]; feeders != 0; feeders &= feeders - 1U) {
            const std::vector<std::uint16_t>& plane =
                m_viewers[static_cast<std::size_t>(std::countr_zero(feeders))];
            if (!plane.empty() && plane[index] > 0) {
                return true;
            }
        }
        return false;
    }

    bool FogState::knowsHouse(std::uint8_t hand, EntityId<House> id, const House& house,
                              const data::HouseTypeTable& houseTypes) const noexcept {
        if (hand >= kMaxPlayers || knowsAll(hand) || receivesFrom(hand, house.owner)) {
            return true;
        }
        if (house.type < houseTypes.types.size()) {
            bool lit = false;
            data::forEachViewVertex(
                houseTypes.types[house.type], house.x, house.y,
                [&](data::FootprintTile vertex) { lit = lit || isVertexLit(hand, {vertex.x, vertex.y}); });
            if (lit) {
                return true;
            }
        }
        return std::ranges::any_of(seenHouses(hand), [id](const SeenHouse& record) {
            return record.slot == id.slot && record.generation == id.generation;
        });
    }

    const SeenHouse* FogState::seenHouseAt(std::uint8_t hand, TilePos tile,
                                           const data::HouseTypeTable& houseTypes) const noexcept {
        for (const SeenHouse& record : seenHouses(hand)) {
            if (record.type >= houseTypes.types.size()) {
                continue;
            }
            const HouseCells cells = houseCells(houseTypes.types[record.type].plan, {record.x, record.y});
            if (std::find(cells.tiles.begin(), cells.tiles.begin() + cells.count, tile) !=
                cells.tiles.begin() + cells.count) {
                return &record;
            }
        }
        return nullptr;
    }

    // The reference points into m_unitStamps, which the next call may grow: use it before calling again.
    const std::vector<FogState::Offset>& FogState::unitStamp(std::uint8_t radius) {
        if (m_unitStamps.size() <= radius) {
            m_unitStamps.resize(std::size_t{radius} + 1);
        }
        std::vector<Offset>& stamp = m_unitStamps[radius];
        if (stamp.empty()) {
            // The source vertex is the lower-right vertex of the unit's tile.
            addDisc(1, 1, radius, stamp);
        }
        return stamp;
    }

    // The reference points into m_houseStamps, which the next call may grow: use it before calling again.
    const std::vector<FogState::Offset>& FogState::houseStamp(const data::HouseTypeTable& houseTypes,
                                                              std::uint8_t type, std::uint8_t radius) {
        for (const HouseStamp& stamp : m_houseStamps) {
            if (stamp.type == type && stamp.radius == radius) {
                return stamp.offsets;
            }
        }
        HouseStamp& stamp = m_houseStamps.emplace_back(HouseStamp{type, radius, {}});
        const HouseCells cells = houseCells(houseTypes.types[type].plan, {0, 0});
        for (std::size_t i = 0; i < cells.count; ++i) {
            addDisc(cells.tiles[i].x + 1, cells.tiles[i].y + 1, radius, stamp.offsets);
        }
        std::ranges::sort(stamp.offsets);
        const auto duplicates = std::ranges::unique(stamp.offsets);
        stamp.offsets.erase(duplicates.begin(), duplicates.end());
        return stamp.offsets;
    }

    std::size_t FogState::exploredPlanes(std::uint8_t hand, std::array<std::uint8_t*, kMaxPlayers>& out,
                                         std::array<std::uint8_t, kMaxPlayers>& hands) {
        const std::size_t tiles = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
        // The hand's plane and those of its receivers; OR-only, so their order does not matter.
        std::size_t count = 0;
        for (std::uint32_t rest = (1U << hand) | m_receivers[hand]; rest != 0; rest &= rest - 1U) {
            const auto owner = static_cast<std::uint8_t>(std::countr_zero(rest));
            std::vector<std::uint8_t>& plane = m_explored[owner];
            if (plane.empty()) {
                plane.assign((tiles + 7) / 8, 0);
            }
            hands[count] = owner;
            out[count++] = plane.data();
        }
        return count;
    }

    void FogState::explore(std::uint8_t hand, TilePos vertex, std::int32_t radius) {
        if (hand >= kMaxPlayers || radius < 0) {
            return;
        }
        std::array<std::uint8_t*, kMaxPlayers> explored{};
        std::array<std::uint8_t, kMaxPlayers> hands{};
        const std::size_t count = exploredPlanes(hand, explored, hands);
        // addDisc's rule, clipped to the map first so a huge radius stays cheap.
        const std::int64_t r2 = std::int64_t{radius} * radius;
        const auto clip = [](std::int64_t value, std::int32_t edge) {
            return static_cast<std::int32_t>(std::clamp<std::int64_t>(value, 0, edge - 1));
        };
        const std::int32_t x0 = clip(std::int64_t{vertex.x} - radius - 1, m_width);
        const std::int32_t x1 = clip(std::int64_t{vertex.x} + radius, m_width);
        const std::int32_t y0 = clip(std::int64_t{vertex.y} - radius - 1, m_height);
        const std::int32_t y1 = clip(std::int64_t{vertex.y} + radius, m_height);
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const std::int64_t gx = cornerGap(x, vertex.x);
                const std::int64_t gy = cornerGap(y, vertex.y);
                if (gx * gx + gy * gy > r2) {
                    continue;
                }
                const std::size_t index = tileIndex({x, y});
                const auto bit = static_cast<std::uint8_t>(1U << (index & 7U));
                for (std::size_t i = 0; i < count; ++i) {
                    explored[i][index >> 3U] = static_cast<std::uint8_t>(explored[i][index >> 3U] | bit);
                }
            }
        }
    }

    void FogState::exploreAll(std::uint8_t hand) {
        if (hand >= kMaxPlayers) {
            return;
        }
        std::array<std::uint8_t*, kMaxPlayers> explored{};
        std::array<std::uint8_t, kMaxPlayers> hands{};
        const std::size_t count = exploredPlanes(hand, explored, hands);
        const std::size_t tiles = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
        for (std::size_t i = 0; i < count; ++i) {
            std::fill_n(explored[i], tiles / 8, std::uint8_t{0xFF});
            if (tiles % 8 != 0) {
                explored[i][tiles / 8] =
                    static_cast<std::uint8_t>(explored[i][tiles / 8] | ((1U << (tiles % 8)) - 1U));
            }
        }
    }

    void FogState::apply(const FogSource& source, bool house, const data::HouseTypeTable& houseTypes,
                         bool add, bool reveal) {
        const bool dynamic = m_mode == FogMode::Dynamic;
        reveal = reveal && add;
        if (!reveal && !dynamic) {
            return;
        }
        const std::size_t tiles = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
        std::array<std::uint8_t*, kMaxPlayers> explored{};
        std::array<std::uint8_t, kMaxPlayers> exploredHands{};
        const std::size_t exploredCount = reveal ? exploredPlanes(source.hand, explored, exploredHands) : 0;
        std::vector<std::uint16_t>& viewers = m_viewers[source.hand];
        if (dynamic && viewers.empty()) {
            viewers.assign(tiles, 0);
        }
        if (dynamic && m_viewerHands.empty()) {
            m_viewerHands.assign(tiles, 0);
        }
        const std::uint32_t handBit = 1U << source.hand;
        const std::vector<Offset>& offsets =
            house ? houseStamp(houseTypes, source.houseType, source.radius) : unitStamp(source.radius);
        for (const Offset& offset : offsets) {
            const TilePos tile{source.x + offset.dx, source.y + offset.dy};
            if (tile.x < 0 || tile.y < 0 || tile.x >= m_width || tile.y >= m_height) {
                continue;
            }
            const std::size_t index = tileIndex(tile);
            if (dynamic) {
                viewers[index] = static_cast<std::uint16_t>(add ? viewers[index] + 1 : viewers[index] - 1);
                m_viewerHands[index] =
                    viewers[index] > 0 ? m_viewerHands[index] | handBit : m_viewerHands[index] & ~handBit;
            }
            const auto bit = static_cast<std::uint8_t>(1U << (index & 7U));
            for (std::size_t i = 0; i < exploredCount; ++i) {
                std::uint8_t& byte = explored[i][index >> 3U];
                if ((byte & bit) == 0) {
                    byte = static_cast<std::uint8_t>(byte | bit);
                    m_viewChanged[exploredHands[i]].push_back(static_cast<std::uint32_t>(index));
                }
            }
        }
    }

    // Rows of entities gone from the pool are subtracted; a row that differs from what its entity wants now
    // is subtracted and the new one added.
    template <class T, class Describe>
    void FogState::diff(std::vector<FogSource>& rows, const Pool<T>& pool, bool house,
                        const data::HouseTypeTable& houseTypes, const Describe& describe) {
        m_scratch.clear();
        std::size_t old = 0;
        pool.forEachAlive([&](EntityId<T> id, const T& entity) {
            while (old < rows.size() && rows[old].slot < id.slot) {
                apply(rows[old++], house, houseTypes, false, false);
            }
            const std::optional<FogSource> wanted = describe(id, entity);
            if (old < rows.size() && rows[old].slot == id.slot) {
                const FogSource previous = rows[old++];
                if (wanted && previous == *wanted) {
                    m_scratch.push_back(previous);
                    return;
                }
                apply(previous, house, houseTypes, false, false);
            }
            if (wanted) {
                apply(*wanted, house, houseTypes, true, true);
                m_scratch.push_back(*wanted);
            }
        });
        while (old < rows.size()) {
            apply(rows[old++], house, houseTypes, false, false);
        }
        rows.swap(m_scratch);
    }

    void FogState::update(const Pool<Unit>& units, const Pool<House>& houses,
                          const UnitDefinitions& definitions, const data::HouseTypeTable& houseTypes,
                          const FogReceivers& receivers, const LiveTile& live) {
        setReceivers(receivers);
        for (std::vector<std::uint32_t>& tiles : m_viewChanged) {
            tiles.clear();
        }
        diff(m_unitSources, units, false, houseTypes,
             [&](EntityId<Unit> id, const Unit& unit) -> std::optional<FogSource> {
                 const auto type = static_cast<std::size_t>(unit.type);
                 if (unit.owner >= kMaxPlayers || type >= definitions.stats.size()) {
                     return std::nullopt;
                 }
                 // A dying unit keeps its sight until its corpse is gone, so the death animation and sound
                 // are seen; one dying inside a house has no animation, and a vanishing one is gone.
                 if (isDeadOrDying(unit) &&
                     (!std::holds_alternative<DieTask>(unit.task) || unit.insideHouse)) {
                     return std::nullopt;
                 }
                 const TilePos tile = unit.logicalTile();
                 return FogSource{id.slot,
                                  id.generation,
                                  tile.x,
                                  tile.y,
                                  unit.owner,
                                  0,
                                  radiusOf(definitions.stats[type].sight)};
             });
        // A house is never a source by itself (fog-of-war.md "Sight sources"): its assigned worker inside a
        // completed house sees with the house's reach (session 144). Other units inside change nothing, and a
        // house whose type has no worker never sees.
        diff(m_houseSources, houses, true, houseTypes,
             [&](EntityId<House> id, const House& house) -> std::optional<FogSource> {
                 if (house.owner >= kMaxPlayers || house.type >= houseTypes.types.size() ||
                     house.buildState != BuildState::Done) {
                     return std::nullopt;
                 }
                 const Unit* worker = units.get(house.worker);
                 if (worker == nullptr || !worker->insideHouse || worker->insideOf != id ||
                     worker->owner != house.owner || isDeadOrDying(*worker)) {
                     return std::nullopt;
                 }
                 const std::uint8_t radius = radiusOf(
                     house.type < definitions.houseSight.size() ? definitions.houseSight[house.type] : 0);
                 return FogSource{id.slot, id.generation, house.x, house.y, house.owner, house.type, radius};
             });
        updateSeenHouses(houses, houseTypes);
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            std::vector<std::uint32_t>& changed = m_viewChanged[hand];
            const auto id = static_cast<std::uint8_t>(hand);
            settleSeenTiles(id, live);
            std::erase_if(m_seenVertices[hand], [&](const SeenVertex& entry) {
                const bool seen = anyTileAtVertex(entry.vertex, m_width, m_height,
                                                  [&](TilePos tile) { return isVisible(id, tile); });
                // A dropped corner changes the look of every tile sharing it, a grey one too.
                if (seen) {
                    static_cast<void>(anyTileAtVertex(entry.vertex, m_width, m_height, [&](TilePos tile) {
                        changed.push_back(static_cast<std::uint32_t>(tileIndex(tile)));
                        return false;
                    }));
                }
                return seen;
            });
            std::ranges::sort(changed);
            const auto duplicates = std::ranges::unique(changed);
            changed.erase(duplicates.begin(), duplicates.end());
        }
    }

    // A seen tile shows its live look, but its object only while the object's anchor, the tile's top-left
    // vertex, is lit; until then the entry keeps the last-seen object over the live rest.
    void FogState::settleSeenTiles(std::uint8_t hand, const LiveTile& live) {
        const auto width = static_cast<std::uint32_t>(m_width);
        std::vector<std::uint32_t>& changed = m_viewChanged[hand];
        std::vector<SeenTile>& entries = m_seenTiles[hand];
        std::size_t kept = 0;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            SeenTile entry = entries[i];
            const TilePos tile{static_cast<std::int32_t>(entry.tile % width),
                               static_cast<std::int32_t>(entry.tile / width)};
            if (isVisible(hand, tile)) {
                SeenTile settled = live(entry.tile);
                if (isVertexLit(hand, tile) || settled.object == entry.object) {
                    changed.push_back(entry.tile);
                    continue;
                }
                settled.object = entry.object;
                if (!(settled == entry)) {
                    entry = settled;
                    changed.push_back(entry.tile);
                }
            }
            entries[kept++] = entry;
        }
        entries.resize(kept);
    }

    std::uint32_t FogState::viewSeers(const data::HouseTypeTable& houseTypes, std::uint8_t type,
                                      TilePos position) const noexcept {
        if (m_viewerHands.empty() || type >= houseTypes.types.size()) {
            return 0;
        }
        // isVertexLit for every hand at once: a tile is visible to the hands with a viewer on it and their
        // receivers, and a vertex is lit for the hands every tile around it is visible to.
        const auto seersOf = [&](TilePos tile) {
            std::uint32_t seers = 0;
            for (std::uint32_t rest = m_viewerHands[tileIndex(tile)]; rest != 0; rest &= rest - 1U) {
                const auto viewer = static_cast<std::size_t>(std::countr_zero(rest));
                seers |= (1U << viewer) | m_receivers[viewer];
            }
            return seers;
        };
        std::uint32_t hands = 0;
        data::forEachViewVertex(
            houseTypes.types[type], position.x, position.y, [&](data::FootprintTile vertex) {
                std::uint32_t lit = (1U << kMaxPlayers) - 1U;
                // The visitor always passes, so the result says only whether the vertex is on the map.
                if (allTilesAtVertex({vertex.x, vertex.y}, m_width, m_height, [&](TilePos tile) {
                        lit &= seersOf(tile);
                        return true;
                    })) {
                    hands |= lit;
                }
            });
        return hands;
    }

    // Every alive house costs one view-extent read of the viewer-hand plane, independent of the hand count;
    // only houses someone sees touch the records.
    void FogState::updateSeenHouses(const Pool<House>& houses, const data::HouseTypeTable& houseTypes) {
        if (m_mode != FogMode::Dynamic) {
            return;
        }
        const auto byId = [](const SeenHouse& record) { return std::pair{record.slot, record.generation}; };
        houses.forEachAlive([&](EntityId<House> id, const House& house) {
            if (house.owner >= kMaxPlayers) {
                return;
            }
            // A hand sees the house while any vertex of its view extent is lit for it.
            for (std::uint32_t seeing = viewSeers(houseTypes, house.type, {house.x, house.y}); seeing != 0;
                 seeing &= seeing - 1U) {
                const auto hand = static_cast<std::uint8_t>(std::countr_zero(seeing));
                if (receivesFrom(hand, house.owner)) {
                    continue;
                }
                std::vector<SeenHouse>& records = m_seenHouses[hand];
                const auto at =
                    std::ranges::lower_bound(records, std::pair{id.slot, id.generation}, {}, byId);
                const SeenHouse look = seenHouseOf(id, house);
                if (at != records.end() && at->slot == id.slot && at->generation == id.generation) {
                    *at = look;
                } else {
                    records.insert(at, look);
                }
            }
        });
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            std::erase_if(m_seenHouses[hand], [&](const SeenHouse& record) {
                return !houses.isAlive({record.slot, record.generation}) &&
                       ((viewSeers(houseTypes, record.type, {record.x, record.y}) >> hand) & 1U) != 0;
            });
        }
    }

    void FogState::rebuildViewers(const data::HouseTypeTable& houseTypes, const FogReceivers& receivers) {
        setReceivers(receivers);
        for (std::vector<std::uint16_t>& viewers : m_viewers) {
            std::ranges::fill(viewers, std::uint16_t{0});
        }
        std::ranges::fill(m_viewerHands, 0U);
        if (m_mode != FogMode::Dynamic) {
            return;
        }
        // No reveal: `explored` is saved state, and the receivers may differ from those of the stamps.
        for (const FogSource& source : m_unitSources) {
            apply(source, false, houseTypes, true, false);
        }
        for (const FogSource& source : m_houseSources) {
            apply(source, true, houseTypes, true, false);
        }
    }

    bool FogState::viewersMatchSources(const data::HouseTypeTable& houseTypes) const {
        FogState rebuilt = *this;
        rebuilt.rebuildViewers(houseTypes, m_receivers);
        if (m_viewerHands != rebuilt.m_viewerHands) {
            return false;
        }
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            const std::vector<std::uint16_t>& live = m_viewers[hand];
            const std::vector<std::uint16_t>& fresh = rebuilt.m_viewers[hand];
            if (live != fresh) {
                return false;
            }
            const std::vector<std::uint8_t>& explored = m_explored[hand];
            for (std::size_t index = 0; index < live.size(); ++index) {
                if (live[index] > 0 &&
                    (explored.empty() || ((explored[index >> 3U] >> (index & 7U)) & 1U) == 0)) {
                    return false;
                }
            }
        }
        return true;
    }

    bool FogState::houseTypesBelow(std::size_t count) const noexcept {
        return std::ranges::all_of(m_houseSources,
                                   [count](const FogSource& s) { return s.houseType < count; }) &&
               std::ranges::all_of(m_seenHouses, [count](const std::vector<SeenHouse>& records) {
                   return std::ranges::all_of(records,
                                              [count](const SeenHouse& r) { return r.type < count; });
               });
    }

    namespace {

        template <class Ar, class Rows> void visitSources(Ar& ar, Rows& rows) {
            auto count = static_cast<std::uint32_t>(rows.size());
            ar.count(count, kMaxSources);
            if constexpr (Ar::kLoading) {
                rows.assign(count, {});
            }
            const auto visitRow = [&ar](auto& row) {
                ar.value(row.slot);
                ar.value(row.generation);
                ar.value(row.x);
                ar.value(row.y);
                ar.value(row.hand);
                ar.value(row.houseType);
                ar.value(row.radius);
            };
            if constexpr (std::is_same_v<Ar, core::SchemaArchive>) {
                // The layout of a row, so the fingerprint covers it with an empty table.
                const FogSource sample{};
                visitRow(sample);
            }
            for (std::size_t i = 0; i < rows.size() && ar.ok(); ++i) {
                auto& row = rows[i];
                visitRow(row);
                ar.check(row.generation != 0 && row.hand < kMaxPlayers &&
                         (i == 0 || rows[i - 1].slot < row.slot));
            }
        }

        template <class Ar, class Records> void visitSeenHouses(Ar& ar, Records& records, bool dynamic) {
            auto count = static_cast<std::uint32_t>(records.size());
            ar.count(count, kMaxSources);
            ar.check(dynamic || count == 0);
            if constexpr (Ar::kLoading) {
                records.assign(count, {});
            }
            const auto visitRow = [&ar](auto& row) {
                ar.value(row.slot);
                ar.value(row.generation);
                ar.value(row.x);
                ar.value(row.y);
                ar.value(row.owner);
                ar.value(row.type);
                ar.value(row.buildState);
                ar.value(row.progress);
                ar.value(row.damage);
                ar.value(row.woodSupply);
                ar.value(row.stoneSupply);
            };
            if constexpr (std::is_same_v<Ar, core::SchemaArchive>) {
                const SeenHouse sample{};
                visitRow(sample);
            }
            for (std::size_t i = 0; i < records.size() && ar.ok(); ++i) {
                auto& row = records[i];
                visitRow(row);
                ar.check(row.generation != 0 && row.owner < kMaxPlayers &&
                         row.buildState <= BuildState::Done && row.damage >= 0 &&
                         (i == 0 || std::pair{records[i - 1].slot, records[i - 1].generation} <
                                        std::pair{row.slot, row.generation}));
            }
        }

        // Entries lie on tiles of the map the hand has explored, by strictly ascending tile.
        template <class Ar, class Entries>
        void visitSeenTiles(Ar& ar, Entries& entries, bool dynamic, const std::vector<std::uint8_t>& explored,
                            std::size_t tiles) {
            auto count = static_cast<std::uint32_t>(entries.size());
            ar.count(count, static_cast<std::uint32_t>(kMaxTiles));
            ar.check(dynamic || count == 0);
            if constexpr (Ar::kLoading) {
                entries.assign(count, {});
            }
            const auto visitRow = [&ar](auto& row) {
                ar.value(row.tile);
                ar.value(row.object);
                ar.value(row.overlay);
                ar.value(row.lock);
                ar.value(row.deposit);
                ar.value(row.fieldKind);
                ar.value(row.fieldAge);
                ar.value(row.fieldStubble);
            };
            if constexpr (std::is_same_v<Ar, core::SchemaArchive>) {
                const SeenTile sample{};
                visitRow(sample);
            }
            for (std::size_t i = 0; i < entries.size() && ar.ok(); ++i) {
                auto& row = entries[i];
                visitRow(row);
                // FieldKind (world.hpp) has Corn = 0 and Wine = 1.
                const bool fieldValid = row.fieldKind <= 1 || (row.fieldKind == SeenTile::kNoField &&
                                                               row.fieldAge == 0 && !row.fieldStubble);
                const bool seen = row.tile < tiles && !explored.empty() &&
                                  ((explored[row.tile >> 3U] >> (row.tile & 7U)) & 1U) != 0;
                ar.check(seen && static_cast<std::uint8_t>(row.overlay) <= kTileOverlayMax &&
                         static_cast<std::uint8_t>(row.lock) <= kTileLockMax && isValidDeposit(row.deposit) &&
                         fieldValid && (i == 0 || entries[i - 1].tile < row.tile));
            }
        }

        // Entries lie on vertices of the map next to a tile the hand has explored, by strictly ascending
        // vertex.
        template <class Ar, class Entries>
        void visitSeenVertices(Ar& ar, Entries& entries, bool dynamic,
                               const std::vector<std::uint8_t>& explored, std::int32_t width,
                               std::int32_t height) {
            const std::size_t vertices =
                (static_cast<std::size_t>(width) + 1) * (static_cast<std::size_t>(height) + 1);
            auto count = static_cast<std::uint32_t>(entries.size());
            ar.count(count, static_cast<std::uint32_t>((Terrain::kMaxEdge + 1) * (Terrain::kMaxEdge + 1)));
            ar.check(dynamic || count == 0);
            if constexpr (Ar::kLoading) {
                entries.assign(count, {});
            }
            const auto visitRow = [&ar](auto& row) {
                ar.value(row.vertex);
                ar.value(row.height);
                ar.value(row.kind);
            };
            if constexpr (std::is_same_v<Ar, core::SchemaArchive>) {
                const SeenVertex sample{};
                visitRow(sample);
            }
            for (std::size_t i = 0; i < entries.size() && ar.ok(); ++i) {
                auto& row = entries[i];
                visitRow(row);
                const bool seen = row.vertex < vertices && !explored.empty() &&
                                  anyTileAtVertex(
                                      row.vertex, width, height,
                                      [&](TilePos tile) {
                                          const auto index = static_cast<std::size_t>(tile.y) *
                                                                 static_cast<std::size_t>(width) +
                                                             static_cast<std::size_t>(tile.x);
                                          return ((explored[index >> 3U] >> (index & 7U)) & 1U) != 0;
                                      });
                ar.check(seen && isValidTerrainKind(static_cast<std::uint8_t>(row.kind)) &&
                         (i == 0 || entries[i - 1].vertex < row.vertex));
            }
        }

    }

    const SeenTile* FogState::seenTileAt(std::uint8_t hand, std::uint32_t tile) const noexcept {
        if (hand >= kMaxPlayers) {
            return nullptr;
        }
        const std::vector<SeenTile>& entries = m_seenTiles[hand];
        const auto at = std::ranges::lower_bound(entries, tile, {}, &SeenTile::tile);
        return at != entries.end() && at->tile == tile ? &*at : nullptr;
    }

    void FogState::rememberTiles(std::span<const SeenTile> before, const LiveTile& live) {
        if (m_mode != FogMode::Dynamic || before.empty()) {
            return;
        }
        const auto width = static_cast<std::uint32_t>(m_width);
        std::vector<SeenTile> added;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (m_explored[hand].empty()) {
                continue;
            }
            const auto id = static_cast<std::uint8_t>(hand);
            std::vector<SeenTile>& entries = m_seenTiles[hand];
            added.clear();
            for (const SeenTile& look : before) {
                const TilePos tile{static_cast<std::int32_t>(look.tile % width),
                                   static_cast<std::int32_t>(look.tile / width)};
                if (!isExplored(id, tile)) {
                    continue;
                }
                const auto at = std::ranges::lower_bound(entries, look.tile, {}, &SeenTile::tile);
                const bool remembered = at != entries.end() && at->tile == look.tile;
                if (!isVisible(id, tile)) {
                    if (!remembered) {
                        added.push_back(look);
                    }
                    continue;
                }
                // Seen, so only the object can stay as last seen (settleSeenTiles).
                SeenTile settled = live(look.tile);
                const std::uint8_t object = remembered ? at->object : look.object;
                if (isVertexLit(id, tile) || object == settled.object) {
                    if (remembered) {
                        entries.erase(at);
                    }
                    continue;
                }
                settled.object = object;
                if (remembered) {
                    *at = settled;
                } else {
                    added.push_back(settled);
                }
            }
            if (!added.empty()) {
                const auto middle = static_cast<std::ptrdiff_t>(entries.size());
                entries.insert(entries.end(), added.begin(), added.end());
                std::ranges::inplace_merge(entries, entries.begin() + middle, {}, &SeenTile::tile);
            }
        }
    }

    const SeenVertex* FogState::seenVertexAt(std::uint8_t hand, std::uint32_t vertex) const noexcept {
        if (hand >= kMaxPlayers) {
            return nullptr;
        }
        const std::vector<SeenVertex>& entries = m_seenVertices[hand];
        const auto at = std::ranges::lower_bound(entries, vertex, {}, &SeenVertex::vertex);
        return at != entries.end() && at->vertex == vertex ? &*at : nullptr;
    }

    void FogState::rememberVertices(std::span<const SeenVertex> before) {
        if (m_mode != FogMode::Dynamic || before.empty()) {
            return;
        }
        std::vector<SeenVertex> added;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (m_explored[hand].empty()) {
                continue;
            }
            const auto id = static_cast<std::uint8_t>(hand);
            std::vector<SeenVertex>& entries = m_seenVertices[hand];
            added.clear();
            const auto explored = [&](TilePos tile) { return isExplored(id, tile); };
            const auto visible = [&](TilePos tile) { return isVisible(id, tile); };
            for (const SeenVertex& look : before) {
                if (anyTileAtVertex(look.vertex, m_width, m_height, explored) &&
                    !anyTileAtVertex(look.vertex, m_width, m_height, visible) &&
                    seenVertexAt(id, look.vertex) == nullptr) {
                    added.push_back(look);
                }
            }
            if (!added.empty()) {
                const auto middle = static_cast<std::ptrdiff_t>(entries.size());
                entries.insert(entries.end(), added.begin(), added.end());
                std::ranges::inplace_merge(entries, entries.begin() + middle, {}, &SeenVertex::vertex);
            }
        }
    }

    template <class Ar, class Self> void FogState::visit(Ar& ar, Self& self) {
        ar.marker("fog");
        ar.value(self.m_mode);
        ar.check(self.m_mode <= FogMode::Dynamic);
        ar.value(self.m_knowsAll);
        ar.check((self.m_knowsAll >> kMaxPlayers) == 0);
        if constexpr (Ar::kLoading) {
            for (auto& plane : self.m_viewers) {
                plane.clear();
            }
            self.m_viewerHands.clear();
        }
        const std::size_t tiles =
            static_cast<std::size_t>(self.m_width) * static_cast<std::size_t>(self.m_height);
        for (auto& plane : self.m_explored) {
            ar.bytes(plane, kMaxTiles / 8);
            ar.check(plane.empty() || plane.size() == (tiles + 7) / 8);
        }
        visitSources(ar, self.m_unitSources);
        visitSources(ar, self.m_houseSources);
        for (auto& records : self.m_seenHouses) {
            visitSeenHouses(ar, records, self.m_mode == FogMode::Dynamic);
        }
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            visitSeenTiles(ar, self.m_seenTiles[hand], self.m_mode == FogMode::Dynamic, self.m_explored[hand],
                           tiles);
        }
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            visitSeenVertices(ar, self.m_seenVertices[hand], self.m_mode == FogMode::Dynamic,
                              self.m_explored[hand], self.m_width, self.m_height);
        }
    }

    template void FogState::visit<core::SaveArchive, const FogState>(core::SaveArchive&, const FogState&);
    template void FogState::visit<core::LoadArchive, FogState>(core::LoadArchive&, FogState&);
    template void FogState::visit<core::HashArchive, const FogState>(core::HashArchive&, const FogState&);
    template void FogState::visit<core::SchemaArchive, const FogState>(core::SchemaArchive&, const FogState&);

}
