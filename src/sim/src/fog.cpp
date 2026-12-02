#include <kr/core/archive.hpp>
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

    }

    FogState::FogState(std::int32_t width, std::int32_t height) : m_width(width), m_height(height) {
        std::array<std::uint32_t, kMaxPlayers> none{};
        start(FogMode::Classic, none);
    }

    void FogState::start(FogMode mode, const std::array<std::uint32_t, kMaxPlayers>& shares) {
        constexpr std::uint8_t kNone = 0xFF;
        m_handGroup.fill(kNone);
        std::uint8_t next = 0;
        for (std::uint32_t first = 0; first < kMaxPlayers; ++first) {
            if (m_handGroup[first] != kNone) {
                continue;
            }
            std::uint32_t component = 1U << first;
            for (std::uint32_t grown = 0; grown != component;) {
                grown = component;
                for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
                    if (((grown >> hand) & 1U) != 0) {
                        component |= shares[hand];
                    }
                }
            }
            bool clique = true;
            for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (((component >> hand) & 1U) != 0 &&
                    ((shares[hand] | (1U << hand)) & component) != component) {
                    clique = false;
                }
            }
            for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (((component >> hand) & 1U) != 0) {
                    m_handGroup[hand] = clique ? next : next++;
                }
            }
            next = clique ? static_cast<std::uint8_t>(next + 1) : next;
        }
        m_mode = mode;
        m_explored.assign(next, {});
        m_viewers.assign(next, {});
        m_unitSources.clear();
        m_houseSources.clear();
    }

    std::uint8_t FogState::groupOf(std::uint8_t hand) const noexcept {
        return hand < kMaxPlayers ? m_handGroup[hand] : static_cast<std::uint8_t>(groupCount());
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
        const std::vector<std::uint8_t>& plane = m_explored[m_handGroup[hand]];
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
        const std::vector<std::uint16_t>& plane = m_viewers[m_handGroup[hand]];
        return !plane.empty() && plane[tileIndex(tile)] > 0;
    }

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

    void FogState::apply(const FogSource& source, bool house, const data::HouseTypeTable& houseTypes,
                         bool add) {
        const bool dynamic = m_mode == FogMode::Dynamic;
        if (!add && !dynamic) {
            return;
        }
        const std::size_t tiles = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
        std::vector<std::uint8_t>& explored = m_explored[source.group];
        std::vector<std::uint16_t>& viewers = m_viewers[source.group];
        if (explored.empty()) {
            explored.assign((tiles + 7) / 8, 0);
        }
        if (dynamic && viewers.empty()) {
            viewers.assign(tiles, 0);
        }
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
            }
            if (add) {
                explored[index >> 3U] =
                    static_cast<std::uint8_t>(explored[index >> 3U] | (1U << (index & 7U)));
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
                apply(rows[old++], house, houseTypes, false);
            }
            const std::optional<FogSource> wanted = describe(id, entity);
            if (old < rows.size() && rows[old].slot == id.slot) {
                const FogSource previous = rows[old++];
                if (wanted && previous == *wanted) {
                    m_scratch.push_back(previous);
                    return;
                }
                apply(previous, house, houseTypes, false);
            }
            if (wanted) {
                apply(*wanted, house, houseTypes, true);
                m_scratch.push_back(*wanted);
            }
        });
        while (old < rows.size()) {
            apply(rows[old++], house, houseTypes, false);
        }
        rows.swap(m_scratch);
    }

    void FogState::update(const Pool<Unit>& units, const Pool<House>& houses,
                          const UnitDefinitions& definitions, const data::HouseTypeTable& houseTypes) {
        diff(m_unitSources, units, false, houseTypes,
             [&](EntityId<Unit> id, const Unit& unit) -> std::optional<FogSource> {
                 const auto type = static_cast<std::size_t>(unit.type);
                 if (unit.owner >= kMaxPlayers || isDeadOrDying(unit) || type >= definitions.stats.size()) {
                     return std::nullopt;
                 }
                 const TilePos tile = unit.logicalTile();
                 return FogSource{id.slot,
                                  id.generation,
                                  tile.x,
                                  tile.y,
                                  m_handGroup[unit.owner],
                                  0,
                                  radiusOf(definitions.stats[type].sight)};
             });
        // A house is never a source by itself (fog-of-war.md "Sight sources"): an own unit inside a completed
        // house sees with the house's reach, so the house's row exists only while one is in.
        m_occupied.assign(houses.slotCount(), 0);
        units.forEachAlive([&](EntityId<Unit>, const Unit& unit) {
            if (!unit.insideHouse || unit.owner >= kMaxPlayers || isDeadOrDying(unit)) {
                return;
            }
            const House* house = houses.get(unit.insideOf);
            if (house != nullptr && house->owner == unit.owner && unit.insideOf.slot < m_occupied.size()) {
                m_occupied[unit.insideOf.slot] = 1;
            }
        });
        diff(m_houseSources, houses, true, houseTypes,
             [&](EntityId<House> id, const House& house) -> std::optional<FogSource> {
                 if (house.owner >= kMaxPlayers || house.type >= houseTypes.types.size() ||
                     house.buildState != BuildState::Done || m_occupied[id.slot] == 0) {
                     return std::nullopt;
                 }
                 const std::uint8_t radius = radiusOf(
                     house.type < definitions.houseSight.size() ? definitions.houseSight[house.type] : 0);
                 return FogSource{id.slot,    id.generation, house.x, house.y, m_handGroup[house.owner],
                                  house.type, radius};
             });
    }

    void FogState::rebuildViewers(const data::HouseTypeTable& houseTypes) {
        for (std::vector<std::uint16_t>& viewers : m_viewers) {
            std::ranges::fill(viewers, std::uint16_t{0});
        }
        if (m_mode != FogMode::Dynamic) {
            return;
        }
        for (const FogSource& source : m_unitSources) {
            apply(source, false, houseTypes, true);
        }
        for (const FogSource& source : m_houseSources) {
            apply(source, true, houseTypes, true);
        }
    }

    bool FogState::viewersMatchSources(const data::HouseTypeTable& houseTypes) const {
        FogState rebuilt = *this;
        rebuilt.rebuildViewers(houseTypes);
        for (std::size_t group = 0; group < m_viewers.size(); ++group) {
            const std::vector<std::uint16_t>& live = m_viewers[group];
            const std::vector<std::uint16_t>& fresh = rebuilt.m_viewers[group];
            if (live != fresh) {
                return false;
            }
            for (std::size_t index = 0; index < live.size(); ++index) {
                const std::vector<std::uint8_t>& explored = m_explored[group];
                if (live[index] > 0 &&
                    (explored.empty() || ((explored[index >> 3U] >> (index & 7U)) & 1U) == 0)) {
                    return false;
                }
            }
        }
        return rebuilt.m_explored == m_explored;
    }

    bool FogState::houseTypesBelow(std::size_t count) const noexcept {
        return std::ranges::all_of(m_houseSources,
                                   [count](const FogSource& s) { return s.houseType < count; });
    }

    namespace {

        template <class Ar, class Rows> void visitSources(Ar& ar, Rows& rows, std::size_t groupCount) {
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
                ar.value(row.group);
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
                ar.check(row.generation != 0 && row.group < groupCount &&
                         (i == 0 || rows[i - 1].slot < row.slot));
            }
        }

    }

    template <class Ar, class Self> void FogState::visit(Ar& ar, Self& self) {
        ar.marker("fog");
        ar.value(self.m_mode);
        ar.check(self.m_mode <= FogMode::Dynamic);
        auto groups = static_cast<std::uint32_t>(self.m_explored.size());
        ar.count(groups, kMaxPlayers);
        if constexpr (Ar::kLoading) {
            self.m_explored.assign(groups, {});
            self.m_viewers.assign(groups, {});
        }
        for (auto& group : self.m_handGroup) {
            ar.value(group);
            ar.check(group < groups);
        }
        const std::size_t tiles =
            static_cast<std::size_t>(self.m_width) * static_cast<std::size_t>(self.m_height);
        for (auto& plane : self.m_explored) {
            ar.bytes(plane, kMaxTiles / 8);
            ar.check(plane.empty() || plane.size() == (tiles + 7) / 8);
        }
        visitSources(ar, self.m_unitSources, groups);
        visitSources(ar, self.m_houseSources, groups);
    }

    template void FogState::visit<core::SaveArchive, const FogState>(core::SaveArchive&, const FogState&);
    template void FogState::visit<core::LoadArchive, FogState>(core::LoadArchive&, FogState&);
    template void FogState::visit<core::HashArchive, const FogState>(core::HashArchive&, const FogState&);
    template void FogState::visit<core::SchemaArchive, const FogState>(core::SchemaArchive&, const FogState&);

}
