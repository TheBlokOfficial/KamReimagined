#include "work.hpp"

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        using sim::TerrainKind;

        // How far a barrier's rock stands over the ground opened between it and water: more than a walker
        // climbs.
        constexpr std::int32_t kCliff = 28;
        constexpr std::int32_t kBankStep = 6;
        constexpr std::int32_t kDeposited = 3 * 256; // rank of a mountain vertex under a deposit

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // Water and rock give the tile set the fewest transitions, so they stay and soft ground around
        // them adapts. Coal needs no such care: its vertices lie only between tiles that hold its deposit,
        // which draws them.
        bool isHard(std::uint8_t kind) {
            return isMount(kind) || kind == kindByte(TerrainKind::Water);
        }

        class Separator {
        public:
            Separator(const Context& context, const Masks& masks, Content& content)
                : m_context(context), m_masks(masks), m_content(content), m_side(context.side()),
                  m_bank(content.kind.size(), 0) {}

            void run() {
                separateHard();
                // Opening ground beside water and merging rock kinds make mine feet, and a foot broken
                // for that may leave a metal's ore and barren rock on soft ground, so the two take turns
                // until neither finds anything. Rock only shrinks, so this ends.
                while (closeEmptyMineFeet(m_context, m_content)) {
                    separateHard();
                }
                // The cliffs over the opened ground are the one place rock rises straight from soft
                // ground, so they go up after everything else is laid down.
                settleMountains(m_context, m_masks, m_content);
                raiseCliffs();
                keepEarth();
                unifyRims();
                turfStone();
                closeGreenThreads();
                // After the shores have their kinds, so that the earth round the cobbles is not spread
                // along a whole river bank.
                layPaving();
                separateSoft();
                closeCutShores();
            }

        private:
            // Water has a whole transition picture only on a tile with one kind of land, on corners that
            // are side by side. Any other shore tile is put together from the thin masks of the soft
            // kinds, which leave its land all but missing, so that it looks cut out beside its
            // neighbours. Two kinds of land become one, and of two corners of land that face each other
            // one floods. A vertex only ever turns to water or to grass, so this ends.
            void closeCutShores() {
                const std::uint8_t water = kindByte(TerrainKind::Water);
                bool changed = true;
                while (changed) {
                    changed = false;
                    for (std::int32_t y = 0; y < m_context.size; ++y) {
                        for (std::int32_t x = 0; x < m_context.size; ++x) {
                            const std::size_t tile = cell(m_context.size, x, y);
                            if (!m_content.looks.empty() &&
                                m_content.looks[tile].baseTile != data::kNoSavedLook) {
                                continue;
                            }
                            const std::array<std::size_t, 4> at = corners(x, y);
                            std::array<bool, 4> wet{};
                            std::ranges::transform(at, wet.begin(),
                                                   [&](std::size_t i) { return m_content.kind[i] == water; });
                            if (std::ranges::none_of(wet, std::identity{})) {
                                continue;
                            }
                            if (wet[0] == wet[2] && wet[1] == wet[3] && wet[0] != wet[1]) {
                                changed = flood(at[wet[0] ? 1 : 0], at[wet[0] ? 3 : 2]) || changed;
                                continue;
                            }
                            std::uint8_t land = water;
                            bool mixed = false;
                            for (const std::size_t i : at) {
                                const std::uint8_t kind = m_content.kind[i];
                                mixed = mixed || (kind != water && land != water && kind != land);
                                land = kind != water ? kind : land;
                            }
                            if (mixed) {
                                changed = unifyLand(at) || changed;
                            }
                        }
                    }
                }
            }

            // Gives the soft land of one tile a single kind: earth where a paved end or the coal's floor
            // reaches it, which cobbles and coal need, else grass.
            bool unifyLand(const std::array<std::size_t, 4>& at) {
                const bool earthy = std::ranges::any_of(
                    at, [&](std::size_t i) { return !isHard(m_content.kind[i]) && m_bare[i] != 0; });
                const std::uint8_t target = kindByte(earthy ? TerrainKind::Dirt : TerrainKind::Grass);
                bool changed = false;
                for (const std::size_t i : at) {
                    const std::uint8_t kind = m_content.kind[i];
                    if (isHard(kind) || kind == target || kind == kindByte(TerrainKind::CobbleStone)) {
                        continue;
                    }
                    m_content.kind[i] = m_content.ground[i] = target;
                    m_bare[i] = earthy ? 1 : 0;
                    changed = true;
                }
                return changed;
            }

            // How much of the four vertices beside `vertex` is water; -1 when it has to stay dry: rock, a
            // level mine front, ground next to rock or cobbles, which would then share a tile with water and
            // soft ground, or ground a deposit or a bridge lies on.
            [[nodiscard]] std::int32_t floodable(std::size_t vertex) const {
                bool held = m_content.pinned[vertex] != 0;
                forNeighbours(vertex, [&](std::size_t n) {
                    held = held || isMount(m_content.kind[n]) ||
                           m_content.kind[n] == kindByte(TerrainKind::CobbleStone);
                });
                if (held) {
                    return -1;
                }
                const auto x = static_cast<std::int32_t>(vertex) % m_side;
                const auto y = static_cast<std::int32_t>(vertex) / m_side;
                for (std::int32_t ty = std::max(y - 1, 0); ty <= std::min(y, m_context.size - 1); ++ty) {
                    for (std::int32_t tx = std::max(x - 1, 0); tx <= std::min(x, m_context.size - 1); ++tx) {
                        const std::size_t tile = cell(m_context.size, tx, ty);
                        if (m_content.deposit[tile] != sim::kDepositNone ||
                            (!m_content.looks.empty() &&
                             m_content.looks[tile].baseTile != data::kNoSavedLook)) {
                            return -1;
                        }
                    }
                }
                std::int32_t count = 0;
                forNeighbours(vertex, [&](std::size_t n) {
                    const std::size_t apart = n > vertex ? n - vertex : vertex - n;
                    count += (apart == 1 || apart == static_cast<std::size_t>(m_side)) &&
                             m_content.kind[n] == kindByte(TerrainKind::Water);
                });
                return count;
            }

            // Turns to water whichever of the two vertices has more water round it, so that an islet or a
            // thin spit goes rather than a bank.
            bool flood(std::size_t a, std::size_t b) {
                const std::int32_t first = floodable(a);
                const std::int32_t second = floodable(b);
                if (first < 0 && second < 0) {
                    return false;
                }
                const std::size_t vertex = first >= second ? a : b;
                std::uint8_t level = m_content.height[vertex];
                forNeighbours(vertex, [&](std::size_t n) {
                    if (m_content.kind[n] == kindByte(TerrainKind::Water)) {
                        level = std::min(level, m_content.height[n]);
                    }
                });
                m_content.kind[vertex] = m_content.ground[vertex] = kindByte(TerrainKind::Water);
                m_content.height[vertex] = m_content.under[vertex] = level;
                return true;
            }

            [[nodiscard]] std::array<std::size_t, 4> corners(std::int32_t x, std::int32_t y) const {
                return {cell(m_side, x, y), cell(m_side, x + 1, y), cell(m_side, x + 1, y + 1),
                        cell(m_side, x, y + 1)};
            }

            [[nodiscard]] bool paired(std::uint8_t a, std::uint8_t b) const {
                return m_context.rules.import.transitions.findCombo(a, b) != nullptr;
            }

            void setSoft(std::size_t i, TerrainKind kind) {
                m_content.kind[i] = m_content.ground[i] = kindByte(kind);
                m_content.height[i] = m_content.under[i];
            }

            // Which mountain kind takes over where two cannot share a tile. A vertex under a deposit keeps
            // its kind, so that the deposit keeps its picture and its mine; barren ore goes over plain rock
            // and over ore that holds nothing.
            [[nodiscard]] std::vector<std::int32_t> mountRanks() const {
                std::vector<std::int32_t> rank(m_content.kind.size(), 0);
                for (std::size_t i = 0; i < rank.size(); ++i) {
                    const auto kind = static_cast<TerrainKind>(m_content.kind[i]);
                    const bool barren = kind == TerrainKind::IronMount || kind == TerrainKind::GoldMount;
                    rank[i] = (barren ? 2 : (kind == TerrainKind::Stone ? 1 : 0)) * 256 + m_content.kind[i];
                }
                for (std::int32_t y = 0; y < m_context.size; ++y) {
                    for (std::int32_t x = 0; x < m_context.size; ++x) {
                        if (m_content.deposit[cell(m_context.size, x, y)] == sim::kDepositNone) {
                            continue;
                        }
                        for (const std::size_t i : corners(x, y)) {
                            rank[i] = kDeposited + m_content.kind[i];
                        }
                    }
                }
                return rank;
            }

            // Leaves no tile where water and rock meet soft ground, or a metal's ore and barren rock do, or
            // two hard kinds meet on rock and water alone without a transition. Two mountains of different
            // rock may share a tile with soft ground: three surfaces there barely show, while handing that
            // tile to one rock would do the same to the next one, round the other's whole outline. Every
            // change either turns a hard vertex soft for good or raises a mountain vertex's rank, so this
            // ends.
            void separateHard() {
                std::vector<std::int32_t> rank = mountRanks();
                bool changed = true;
                while (changed) {
                    changed = false;
                    for (std::int32_t y = 0; y < m_context.size; ++y) {
                        for (std::int32_t x = 0; x < m_context.size; ++x) {
                            changed = separateHardTile(corners(x, y), rank) || changed;
                        }
                    }
                }
            }

            bool separateHardTile(const std::array<std::size_t, 4>& at, std::vector<std::int32_t>& rank) {
                const std::uint8_t water = kindByte(TerrainKind::Water);
                bool soft = false;
                bool wet = false;
                std::array<std::uint8_t, 4> mounts{};
                std::int32_t count = 0;
                std::size_t best = at[0];
                for (const std::size_t i : at) {
                    const std::uint8_t kind = m_content.kind[i];
                    soft = soft || !isHard(kind);
                    wet = wet || kind == water;
                    if (!isMount(kind)) {
                        continue;
                    }
                    if (std::find(mounts.begin(), mounts.begin() + count, kind) == mounts.begin() + count) {
                        mounts[static_cast<std::size_t>(count++)] = kind;
                    }
                    if (!isMount(m_content.kind[best]) || rank[i] > rank[best]) {
                        best = i;
                    }
                }
                if (count + (wet ? 1 : 0) < 2) {
                    return false;
                }
                if (wet && count > 0 && soft) {
                    // Water and rock cannot both touch one stretch of soft ground without sharing a tile
                    // with it somewhere, so ground is opened all along their contact and the rock over it is
                    // cut into a cliff.
                    for (const std::size_t i : at) {
                        if (!isMount(m_content.kind[i])) {
                            continue;
                        }
                        setSoft(i, TerrainKind::Grass);
                        if (m_masks.barrier.values[i] == kRock) {
                            m_content.height[i] = m_content.under[i] =
                                static_cast<std::uint8_t>(std::max(m_content.under[i] - kBankStep, 0));
                            m_bank[i] = 1;
                        }
                    }
                    return true;
                }
                if (!soft && !wet && count >= 2 && turnBarren(at, best, rank)) {
                    return true;
                }
                if (count < 2 || (!soft && !wet && count == 2 && paired(mounts[0], mounts[1]))) {
                    return false;
                }
                // The metal that holds two of the tile's kinds, its ore and its barren rock.
                std::int32_t metals = 0;
                std::uint8_t twice = 0;
                for (std::int32_t k = 0; k < count; ++k) {
                    const std::uint8_t metal = barrenKind(mounts[static_cast<std::size_t>(k)]);
                    if (std::any_of(mounts.begin(), mounts.begin() + k,
                                    [&](std::uint8_t kind) { return barrenKind(kind) == metal; })) {
                        twice = metal;
                    } else {
                        ++metals;
                    }
                }
                // Where two mountains meet, only the kinds of one of them are still to be settled.
                const bool meeting = soft && metals == 2;
                if (meeting) {
                    if (count == metals) {
                        return false;
                    }
                    for (const std::size_t i : at) {
                        if (barrenKind(m_content.kind[i]) == twice &&
                            (barrenKind(m_content.kind[best]) != twice || rank[i] > rank[best])) {
                            best = i;
                        }
                    }
                }
                // Ore stays on a player's own mine mountain: passed on over other rock it would run along
                // a whole foot that holds none, as specks no miner finds. A vertex under a deposit keeps
                // its kind. Beside soft ground the rock of the same metal next to it must be the same ore,
                // or the tile would hold two surfaces of one mountain: on the mine mountain it takes the
                // ore, which keeps the mine sites, elsewhere it opens to earth. Where three rocks meet one
                // tile, two are too many: the winner takes over, and another rock's deposit opens to earth.
                const std::uint8_t target = barrenKind(m_content.kind[best]);
                std::uint8_t ore = target; // of a deposit on this tile; `target` when it has none
                for (const std::size_t i : at) {
                    if (rank[i] >= kDeposited && barrenKind(m_content.kind[i]) == target &&
                        m_content.kind[i] != target) {
                        ore = m_content.kind[i];
                    }
                }
                bool changed = false;
                for (const std::size_t i : at) {
                    const std::uint8_t kind = m_content.kind[i];
                    if (!isMount(kind) || (meeting && barrenKind(kind) != target)) {
                        continue;
                    }
                    const bool deposited = rank[i] >= kDeposited;
                    if (deposited && barrenKind(kind) != target) {
                        setSoft(i, TerrainKind::Dirt);
                        changed = true;
                    } else if (!deposited && soft && ore != target && barrenKind(kind) == target) {
                        if (m_content.pinned[i] != 0) {
                            m_content.kind[i] = ore;
                            rank[i] = kDeposited + ore;
                        } else {
                            setSoft(i, TerrainKind::Dirt);
                        }
                        changed = true;
                    } else if (!deposited && kind != target) {
                        m_content.kind[i] = target;
                        rank[i] = std::max(rank[i], rank[best]);
                        changed = true;
                    }
                }
                return changed;
            }

            // The barren rock of an ore's metal; any other kind is its own.
            [[nodiscard]] static std::uint8_t barrenKind(std::uint8_t kind) {
                if (kind == kindByte(TerrainKind::Iron)) {
                    return kindByte(TerrainKind::IronMount);
                }
                if (kind == kindByte(TerrainKind::Gold)) {
                    return kindByte(TerrainKind::GoldMount);
                }
                return kind;
            }

            // On a tile of rock alone, turns the other metal's barren rock beside ore into the ore's own,
            // which has a transition to it. Spreading the ore itself would carry it through a whole ridge
            // that holds none. False when there is nothing to turn.
            bool turnBarren(const std::array<std::size_t, 4>& at, std::size_t best,
                            std::vector<std::int32_t>& rank) {
                const auto ore = static_cast<TerrainKind>(m_content.kind[best]);
                if (ore != TerrainKind::Iron && ore != TerrainKind::Gold) {
                    return false;
                }
                const bool iron = ore == TerrainKind::Iron;
                const std::uint8_t own = kindByte(iron ? TerrainKind::IronMount : TerrainKind::GoldMount);
                const std::uint8_t other = kindByte(iron ? TerrainKind::GoldMount : TerrainKind::IronMount);
                // Above any barren rock, so that the change is never undone by it.
                const std::int32_t raised = 2 * 256 + 128 + own;
                bool turned = false;
                for (const std::size_t i : at) {
                    if (m_content.kind[i] == other && rank[i] < raised) {
                        m_content.kind[i] = own;
                        rank[i] = raised;
                        turned = true;
                    }
                }
                return turned;
            }

            void raiseCliffs() {
                for (std::int32_t y = 0; y < m_context.size; ++y) {
                    for (std::int32_t x = 0; x < m_context.size; ++x) {
                        std::int32_t bank = -1;
                        for (const std::size_t i : corners(x, y)) {
                            if (m_bank[i] != 0) {
                                bank = std::max(bank, std::int32_t{m_content.height[i]});
                            }
                        }
                        if (bank < 0) {
                            continue;
                        }
                        for (const std::size_t i : corners(x, y)) {
                            if (isMount(m_content.kind[i])) {
                                m_content.height[i] = static_cast<std::uint8_t>(std::clamp(
                                    std::max(std::int32_t{m_content.height[i]}, bank + kCliff), 0, 150));
                            }
                        }
                    }
                }
            }

            template <typename Visit> void forNeighbours(std::size_t vertex, const Visit& visit) const {
                const auto x = static_cast<std::int32_t>(vertex) % m_side;
                const auto y = static_cast<std::int32_t>(vertex) / m_side;
                for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, m_side - 1); ++ny) {
                    for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, m_side - 1); ++nx) {
                        visit(cell(m_side, nx, ny));
                    }
                }
            }

            // Runs the earth under the coal up to any rock or water near it, so that no strip of grass is
            // left squeezed between, and takes it back from what was painted over it since.
            void keepEarth() {
                const std::vector<std::uint8_t> bare = m_masks.bare.values;
                m_bare = bare;
                const auto near = [&](std::int32_t x, std::int32_t y, const auto& is) {
                    constexpr std::int32_t kStrip = 3;
                    for (std::int32_t ny = std::max(y - kStrip, 0); ny <= std::min(y + kStrip, m_side - 1);
                         ++ny) {
                        for (std::int32_t nx = std::max(x - kStrip, 0);
                             nx <= std::min(x + kStrip, m_side - 1); ++nx) {
                            if (is(cell(m_side, nx, ny))) {
                                return true;
                            }
                        }
                    }
                    return false;
                };
                for (std::int32_t y = 0; y < m_side; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        if (isHard(m_content.kind[i])) {
                            m_bare[i] = 0;
                            continue;
                        }
                        // Stone lies in the grass, so the earth is not run up to it.
                        const auto walls = [&](std::size_t n) {
                            return isHard(m_content.kind[n]) &&
                                   m_content.kind[n] != kindByte(TerrainKind::Stone);
                        };
                        if (bare[i] == 0 && near(x, y, [&](std::size_t n) { return bare[n] != 0; }) &&
                            near(x, y, walls)) {
                            m_bare[i] = 1;
                        }
                        if (m_bare[i] != 0 && m_content.kind[i] != kindByte(TerrainKind::Coal)) {
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Dirt);
                        }
                    }
                }
            }

            // The soft ground that touches hard ground gets one kind along each unbroken outline: where
            // two soft kinds met on it, their tile would hold the hard kind as a third.
            void unifyRims() {
                m_rim.assign(m_content.kind.size(), 0);
                for (std::size_t i = 0; i < m_rim.size(); ++i) {
                    if (!isHard(m_content.kind[i])) {
                        forNeighbours(i, [&](std::size_t n) {
                            if (isHard(m_content.kind[n])) {
                                m_rim[i] = 1;
                            }
                        });
                    }
                }
                std::vector<std::uint8_t> seen(m_rim.size(), 0);
                std::vector<std::size_t> outline;
                for (std::size_t first = 0; first < m_rim.size(); ++first) {
                    if (m_rim[first] == 0 || seen[first] != 0) {
                        continue;
                    }
                    outline.assign(1, first);
                    seen[first] = 1;
                    for (std::size_t next = 0; next < outline.size(); ++next) {
                        forNeighbours(outline[next], [&](std::size_t n) {
                            if (m_rim[n] != 0 && seen[n] == 0) {
                                seen[n] = 1;
                                outline.push_back(n);
                            }
                        });
                    }
                    const TerrainKind kind = rimKind(outline);
                    for (const std::size_t i : outline) {
                        m_content.kind[i] = m_content.ground[i] = kindByte(kind);
                    }
                }

                // A beach cut off from the water by an outline that stayed green goes with it.
                const std::uint8_t sand = kindByte(TerrainKind::CoastSand);
                for (std::size_t i = 0; i < m_rim.size(); ++i) {
                    if (m_rim[i] != 0 || m_content.kind[i] != sand) {
                        continue;
                    }
                    bool beach = false;
                    forNeighbours(i, [&](std::size_t n) {
                        beach = beach || (m_rim[n] != 0 && m_content.kind[n] == sand);
                    });
                    if (!beach) {
                        m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Grass);
                    }
                }
            }

            // Stone stands in the grass: earth shows its edge tiles almost bare, so that the outcrop's
            // square tiles stand out. Its rim is grass already; this greens one vertex more, so that the
            // passage to the earth does not begin against the rock.
            void turfStone() {
                m_turf.assign(m_content.kind.size(), 0);
                for (std::int32_t y = 0; y < m_side; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        const std::uint8_t kind = m_content.kind[i];
                        if (isHard(kind) || m_bare[i] != 0 || kind == kindByte(TerrainKind::CobbleStone)) {
                            continue;
                        }
                        bool stony = false;
                        for (std::int32_t ny = std::max(y - 2, 0); ny <= std::min(y + 2, m_side - 1); ++ny) {
                            for (std::int32_t nx = std::max(x - 2, 0); nx <= std::min(x + 2, m_side - 1);
                                 ++nx) {
                                stony = stony ||
                                        m_content.kind[cell(m_side, nx, ny)] == kindByte(TerrainKind::Stone);
                            }
                        }
                        if (!stony) {
                            continue;
                        }
                        m_turf[i] = 1;
                        // A rim keeps the one kind chosen for its whole outline.
                        if (m_rim[i] == 0) {
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Grass);
                        }
                    }
                }
            }

            // Turns to earth the grass left in a thread, at most three vertices across, between a
            // mountain's rim or the coal's floor and more earth: that thin a line reads as drawn.
            void closeGreenThreads() {
                const std::uint8_t grass = kindByte(TerrainKind::Grass);
                const std::uint8_t dirt = kindByte(TerrainKind::Dirt);
                const std::uint8_t worn = kindByte(TerrainKind::GrassDirt);
                const std::vector<std::uint8_t> before = m_content.kind;
                constexpr std::array<std::array<std::int32_t, 2>, 4> kAxes{{{1, 0}, {0, 1}, {1, 1}, {1, -1}}};
                for (std::int32_t y = 0; y < m_side; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        if (before[i] != grass || m_turf[i] != 0) {
                            continue;
                        }
                        // How far along (dx, dy) the grass ends, and where; 0 when it goes on.
                        const auto end = [&](std::int32_t dx, std::int32_t dy) {
                            for (std::int32_t k = 1; k <= 3; ++k) {
                                const std::int32_t nx = x + k * dx;
                                const std::int32_t ny = y + k * dy;
                                if (nx < 0 || ny < 0 || nx >= m_side || ny >= m_side) {
                                    break;
                                }
                                const std::size_t n = cell(m_side, nx, ny);
                                if (before[n] != grass) {
                                    return std::pair{k, n};
                                }
                            }
                            return std::pair{0, i};
                        };
                        const bool thread = std::ranges::any_of(kAxes, [&](const auto& axis) {
                            const auto [a, one] = end(axis[0], axis[1]);
                            const auto [b, two] = end(-axis[0], -axis[1]);
                            const auto earth = [&](std::size_t n) {
                                return before[n] == dirt || before[n] == worn;
                            };
                            const auto edge = [&](std::size_t n) {
                                return before[n] == dirt && (m_rim[n] != 0 || m_bare[n] != 0);
                            };
                            return a != 0 && b != 0 && a + b <= 4 && earth(one) && earth(two) &&
                                   (edge(one) || edge(two));
                        });
                        if (thread) {
                            m_content.kind[i] = m_content.ground[i] = dirt;
                            m_bare[i] = 1;
                        }
                    }
                }
            }

            // Grass round stone alone, sand where a fair share of a shore was beach, else the commonest
            // ground of the outline that every hard kind along it has a transition to. Grass has one to
            // all of them.
            [[nodiscard]] TerrainKind rimKind(const std::vector<std::size_t>& outline) const {
                std::vector<std::uint8_t> touched;
                std::array<std::int32_t, 3> votes{};
                std::int32_t sand = 0;
                bool shore = false;
                constexpr std::array<TerrainKind, 3> kGreen{TerrainKind::Grass, TerrainKind::GrassDirt,
                                                            TerrainKind::Dirt};
                // Earth has a transition to every hard kind, so an outline that reaches the coal's earth
                // takes it whole.
                if (std::ranges::any_of(outline, [&](std::size_t i) { return m_bare[i] != 0; })) {
                    return TerrainKind::Dirt;
                }
                for (const std::size_t i : outline) {
                    forNeighbours(i, [&](std::size_t n) {
                        const std::uint8_t kind = m_content.kind[n];
                        if (isHard(kind) && std::ranges::find(touched, kind) == touched.end()) {
                            touched.push_back(kind);
                            shore = shore || kind == kindByte(TerrainKind::Water);
                        }
                    });
                    sand += m_content.kind[i] == kindByte(TerrainKind::CoastSand) ? 1 : 0;
                    for (std::size_t k = 0; k < kGreen.size(); ++k) {
                        votes[k] += m_content.kind[i] == kindByte(kGreen[k]) ? 1 : 0;
                    }
                }
                if (!touched.empty() && std::ranges::all_of(touched, [](std::uint8_t hard) {
                        return hard == kindByte(TerrainKind::Stone);
                    })) {
                    return TerrainKind::Grass;
                }
                const auto fits = [&](TerrainKind kind) {
                    return std::ranges::all_of(
                        touched, [&](std::uint8_t hard) { return paired(kindByte(kind), hard); });
                };
                if (shore && static_cast<std::size_t>(sand) * 3 >= outline.size() &&
                    fits(TerrainKind::CoastSand)) {
                    return TerrainKind::CoastSand;
                }
                // Ore rock stands on brown ground: its grey tiles beside grass read as a collar drawn round
                // the mountain. Earth has a transition to every hard kind.
                const bool ore = std::ranges::any_of(touched, [](std::uint8_t hard) {
                    return hard != kindByte(TerrainKind::Water) && hard != kindByte(TerrainKind::Stone);
                });
                if (ore) {
                    return TerrainKind::Dirt;
                }
                std::size_t best = 0;
                for (std::size_t k = 1; k < kGreen.size(); ++k) {
                    if (votes[k] > votes[best] && fits(kGreen[k])) {
                        best = k;
                    }
                }
                return kGreen[best];
            }

            // Visits the tiles round a vertex that are drawn from their corners, not by a bridge.
            template <typename Visit> void forPlainTiles(std::size_t vertex, const Visit& visit) const {
                const auto x = static_cast<std::int32_t>(vertex) % m_side;
                const auto y = static_cast<std::int32_t>(vertex) / m_side;
                for (std::int32_t ty = std::max(y - 1, 0); ty <= std::min(y, m_context.size - 1); ++ty) {
                    for (std::int32_t tx = std::max(x - 1, 0); tx <= std::min(x, m_context.size - 1); ++tx) {
                        const std::size_t tile = cell(m_context.size, tx, ty);
                        if (m_content.looks.empty() || m_content.looks[tile].baseTile == data::kNoSavedLook) {
                            visit(corners(tx, ty));
                        }
                    }
                }
            }

            // Whether every plain tile round a vertex has only earth that can stay as it is beside
            // cobbles: no water, rock or coal, and no beach, whose tiles with grass and earth together
            // would have no transition.
            [[nodiscard]] bool inland(std::size_t vertex) const {
                bool clear = true;
                forPlainTiles(vertex, [&](const std::array<std::size_t, 4>& at) {
                    for (const std::size_t i : at) {
                        const auto kind = static_cast<TerrainKind>(m_content.kind[i]);
                        clear = clear && !isHard(m_content.kind[i]) && kind != TerrainKind::Coal &&
                                kind != TerrainKind::CoastSand;
                    }
                });
                return clear;
            }

            [[nodiscard]] bool sandless(std::size_t vertex) const {
                bool clear = true;
                forPlainTiles(vertex, [&](const std::array<std::size_t, 4>& at) {
                    for (const std::size_t i : at) {
                        clear = clear && m_content.kind[i] != kindByte(TerrainKind::CoastSand);
                    }
                });
                return clear;
            }

            // Cobbles have a transition to earth only, so a vertex is paved where earth can be put all
            // round it without bringing a third kind to a shore, a beach or a mountain. A run ends at the
            // first vertex that cannot, so no cobbles lie cut off from their bridge.
            void layPaving() {
                const std::uint8_t cobble = kindByte(TerrainKind::CobbleStone);
                const std::uint8_t dirt = kindByte(TerrainKind::Dirt);
                const auto earthOrCobble = [&](std::size_t i) {
                    return m_content.kind[i] == dirt || m_content.kind[i] == cobble;
                };
                // Puts earth on every plain tile round a vertex, where that can be done.
                const auto bare = [&](std::size_t vertex) {
                    bool fits = inland(vertex);
                    forPlainTiles(vertex, [&](const std::array<std::size_t, 4>& at) {
                        for (const std::size_t i : at) {
                            fits = fits && (earthOrCobble(i) ? sandless(i) : inland(i));
                        }
                    });
                    if (!fits) {
                        return false;
                    }
                    forPlainTiles(vertex, [&](const std::array<std::size_t, 4>& at) {
                        for (const std::size_t i : at) {
                            if (!earthOrCobble(i)) {
                                m_content.kind[i] = m_content.ground[i] = dirt;
                            }
                            m_bare[i] = 1;
                        }
                    });
                    return true;
                };
                // Where the ground round the end of a deck cannot all be bared, as beside the water, its own
                // earth still stays, or grass would be cut off by the paving's straight edge.
                const auto keep = [&](std::size_t vertex) {
                    if (earthOrCobble(vertex)) {
                        m_bare[vertex] = 1;
                    }
                };
                for (const std::vector<std::size_t>& run : m_content.paving) {
                    for (const std::size_t vertex : run) {
                        if (!bare(vertex)) {
                            if (vertex == run.front()) {
                                keep(vertex);
                            }
                            break;
                        }
                        m_content.kind[vertex] = m_content.ground[vertex] = cobble;
                    }
                }
                // Earth that runs off a bridge meets the deck's paving, so no grass may lie beside it.
                for (const std::size_t vertex : m_content.wornEnds) {
                    if (!bare(vertex)) {
                        keep(vertex);
                    }
                }
            }
            // Away from hard ground, moves vertices towards grass until every tile has a transition. Rims
            // and the coal's earth stay as chosen; every change goes one way (coal, dirt, worn grass, grass;
            // sand, grass), so it ends. Coal goes first: its deposits draw their own tiles, whatever lies
            // under the corners.
            void separateSoft() {
                const std::uint8_t coal = kindByte(TerrainKind::Coal);
                const std::uint8_t grass = kindByte(TerrainKind::Grass);
                const std::uint8_t worn = kindByte(TerrainKind::GrassDirt);
                const std::uint8_t dirt = kindByte(TerrainKind::Dirt);
                const std::uint8_t sand = kindByte(TerrainKind::CoastSand);
                bool changed = true;
                while (changed) {
                    changed = false;
                    for (std::int32_t y = 0; y < m_context.size; ++y) {
                        for (std::int32_t x = 0; x < m_context.size; ++x) {
                            const std::array<std::size_t, 4> at = corners(x, y);
                            const auto has = [&](std::uint8_t kind) {
                                return std::ranges::any_of(
                                    at, [&](std::size_t i) { return m_content.kind[i] == kind; });
                            };
                            std::array<std::uint8_t, 4> kinds{};
                            std::ranges::transform(at, kinds.begin(),
                                                   [&](std::size_t i) { return m_content.kind[i]; });
                            std::ranges::sort(kinds);
                            const auto distinct =
                                std::distance(kinds.begin(), std::ranges::unique(kinds).begin());
                            if (distinct < 2 || (distinct == 2 && paired(kinds[0], kinds[1]))) {
                                continue;
                            }
                            const auto lower = [&](std::uint8_t from, std::uint8_t to) {
                                bool moved = false;
                                for (const std::size_t i : at) {
                                    if (m_content.kind[i] == from && m_rim[i] == 0 && m_bare[i] == 0 &&
                                        !isHard(from)) {
                                        m_content.kind[i] = m_content.ground[i] = to;
                                        moved = true;
                                    }
                                }
                                return moved;
                            };
                            changed = lower(coal, dirt) || (has(grass) && has(worn) && lower(dirt, worn)) ||
                                      lower(worn, grass) || lower(dirt, grass) || lower(sand, grass) ||
                                      changed;
                        }
                    }
                }
            }

            const Context& m_context;
            const Masks& m_masks;
            Content& m_content;
            std::int32_t m_side;
            std::vector<std::uint8_t> m_bank; // rock opened into ground beside water
            std::vector<std::uint8_t> m_rim;  // soft ground touching hard ground
            std::vector<std::uint8_t> m_bare; // the earth under and round coal and cobbles
            std::vector<std::uint8_t> m_turf; // soft ground within two vertices of stone
        };

    }

    void separateKinds(const Context& context, const Masks& masks, Content& content) {
        Separator(context, masks, content).run();
    }

}
