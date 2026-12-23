// Checking a map for what stops it from being played or what painting over it has made impossible.
#include "unit_passability.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/validate.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <cstddef>

namespace kr::mapdoc {

    namespace {

        // The kinds that are listed by patches of tiles, in ProblemKind's order.
        constexpr std::array kPatchKinds{ProblemKind::Road, ProblemKind::Field, ProblemKind::Tree,
                                         ProblemKind::Unit};

        // Which tiles of the map are wrong, and in what way.
        class Flags {
        public:
            explicit Flags(const sim::Terrain& terrain)
                : m_width(terrain.width()), m_height(terrain.height()),
                  m_bits(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), 0) {}

            void set(sim::TilePos tile, ProblemKind kind) {
                if (contains(tile)) {
                    m_bits[index(tile)] |= bit(kind);
                }
            }

            // One problem for every connected patch of each kind, by kind and then by the patch's first
            // tile in row order. Clears the flags.
            void collect(std::vector<Problem>& problems) {
                std::vector<sim::TilePos> open;
                for (const ProblemKind kind : kPatchKinds) {
                    for (std::int32_t y = 0; y < m_height; ++y) {
                        for (std::int32_t x = 0; x < m_width; ++x) {
                            if (!take({x, y}, kind)) {
                                continue;
                            }
                            std::int32_t count = 0;
                            open.push_back({x, y});
                            while (!open.empty()) {
                                const sim::TilePos tile = open.back();
                                open.pop_back();
                                ++count;
                                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                        const sim::TilePos next{tile.x + dx, tile.y + dy};
                                        if (take(next, kind)) {
                                            open.push_back(next);
                                        }
                                    }
                                }
                            }
                            problems.push_back({.kind = kind, .tile = sim::TilePos{x, y}, .count = count});
                        }
                    }
                }
            }

        private:
            static std::uint8_t bit(ProblemKind kind) noexcept {
                return static_cast<std::uint8_t>(
                    1U << (static_cast<unsigned>(kind) - static_cast<unsigned>(kPatchKinds.front())));
            }
            [[nodiscard]] bool contains(sim::TilePos tile) const noexcept {
                return tile.x >= 0 && tile.y >= 0 && tile.x < m_width && tile.y < m_height;
            }
            [[nodiscard]] std::size_t index(sim::TilePos tile) const noexcept {
                return static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(m_width) +
                       static_cast<std::size_t>(tile.x);
            }
            bool take(sim::TilePos tile, ProblemKind kind) {
                if (!contains(tile) || (m_bits[index(tile)] & bit(kind)) == 0) {
                    return false;
                }
                m_bits[index(tile)] = static_cast<std::uint8_t>(m_bits[index(tile)] & ~bit(kind));
                return true;
            }

            std::int32_t m_width;
            std::int32_t m_height;
            std::vector<std::uint8_t> m_bits;
        };

        const data::HouseTypeDefinition* houseType(const sim::World& display, std::uint8_t type) {
            const auto& types = display.houseTypes().types;
            return type < types.size() ? &types[type] : nullptr;
        }

        bool used(const content::MapLocationSetup& location) noexcept {
            return location.human || location.classicAi || location.advancedAi;
        }

        bool ownsAnything(const content::OriginalMap& map, std::uint8_t player) {
            const auto owned = [player](const auto& entity) { return entity.owner == player; };
            return std::ranges::any_of(map.houses, owned) || std::ranges::any_of(map.units, owned) ||
                   std::ranges::any_of(map.groups, owned);
        }

        void checkPlayers(const content::MapDocument& document, std::vector<Problem>& problems) {
            const std::vector<content::MapLocationSetup>& locations = document.meta.locations;
            if (std::ranges::none_of(locations, &content::MapLocationSetup::human)) {
                problems.push_back({.kind = ProblemKind::NoHumanPlayer});
            }
            for (std::size_t i = 0; i < locations.size() && i < content::kMaxPlayers; ++i) {
                if (!used(locations[i])) {
                    continue;
                }
                const auto player = static_cast<std::uint8_t>(i);
                const std::optional<sim::TilePos> start = document.map.centerScreens[i];
                // The start is where a person's camera opens; a computer player has no use for one.
                if (!start && locations[i].human) {
                    problems.push_back({.kind = ProblemKind::NoStart, .player = player});
                }
                if (!ownsAnything(document.map, player)) {
                    problems.push_back({.kind = ProblemKind::NothingOwned, .player = player, .tile = start});
                }
            }
        }

        // The walk areas a player's houses open into and their men stand in.
        struct Foothold {
            std::vector<sim::AreaId> areas;
            std::optional<sim::TilePos> tile; // the first one found

            void add(const sim::PassabilityCache& passability, sim::TilePos at) {
                if (at.x < 0 || at.y < 0 || at.x >= passability.width() || at.y >= passability.height()) {
                    return;
                }
                const sim::AreaId area = passability.walkConnectAt(at.x, at.y, sim::Passability::Walk);
                if (area == sim::kNoArea) {
                    return;
                }
                if (std::ranges::find(areas, area) == areas.end()) {
                    areas.push_back(area);
                }
                if (!tile) {
                    tile = at;
                }
            }
        };

        void checkReach(const content::MapDocument& document, const sim::World& display,
                        std::vector<Problem>& problems) {
            const content::OriginalMap& map = document.map;
            const sim::PassabilityCache& passability = display.passability();
            std::array<Foothold, content::kMaxPlayers> players;
            for (const content::MissionHouse& house : map.houses) {
                const data::HouseTypeDefinition* type = houseType(display, house.type);
                if (type != nullptr && house.owner < players.size()) {
                    const data::FootprintTile door = data::tileBelowEntrance(*type, house.x, house.y);
                    players[house.owner].add(passability, {door.x, door.y});
                }
            }
            for (const content::MissionUnit& unit : map.units) {
                if (unit.owner < players.size()) {
                    players[unit.owner].add(passability, unit.tile);
                }
            }
            for (const content::MissionGroup& group : map.groups) {
                if (group.owner < players.size()) {
                    for (const auto& member : group.members) {
                        players[group.owner].add(passability, member.tile);
                    }
                }
            }
            const auto placed = std::ranges::count_if(
                players, [](const Foothold& foothold) { return !foothold.areas.empty(); });
            if (placed < 2) {
                return;
            }
            for (std::size_t i = 0; i < players.size(); ++i) {
                const Foothold& own = players[i];
                if (own.areas.empty()) {
                    continue;
                }
                bool reaches = false;
                for (std::size_t j = 0; j < players.size(); ++j) {
                    reaches = reaches || (i != j && std::ranges::find_first_of(players[j].areas, own.areas) !=
                                                        players[j].areas.end());
                }
                if (!reaches) {
                    problems.push_back({.kind = ProblemKind::CutOff,
                                        .player = static_cast<std::uint8_t>(i),
                                        .tile = own.tile});
                }
            }
        }

        // What is left of a tile's ground without its slope and what stands or lies on it. Maps made for
        // play put houses, roads and trees on slopes, beside rock and on ground nothing can be built on, so
        // only these kinds and pictures of ground say that something was painted away from under them.
        sim::TileSurroundings bareGround(const sim::Terrain& terrain, std::int32_t x, std::int32_t y) {
            sim::TileSurroundings ground = sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
            ground.cornerHeights = {};
            ground.object = sim::Terrain::kNoObject;
            ground.overlay = sim::TileOverlay::None;
            ground.lock = {};
            return ground;
        }

        bool walkable(const sim::TileSurroundings& ground, const sim::PassabilityRules& rules) {
            return (sim::computePassability(ground, rules) & sim::passabilityBit(sim::Passability::Walk)) !=
                   0;
        }

        // Water, lava or abyss on a corner shows on the tile even while the rest of it can be walked over.
        // An imported tile without transitions shows one picture instead, whatever lies on its corners.
        bool wetCorner(const sim::TileSurroundings& ground) {
            if (ground.base && !ground.base->layered) {
                return false;
            }
            return std::ranges::any_of(ground.cornerKinds, [](std::uint8_t raw) {
                const auto kind = static_cast<sim::TerrainKind>(raw);
                return kind == sim::TerrainKind::Water || kind == sim::TerrainKind::FastWater ||
                       kind == sim::TerrainKind::Lava || kind == sim::TerrainKind::Abyss;
            });
        }

        void checkHouses(const content::MapDocument& document, const sim::World& display,
                         std::vector<bool>& covered, std::vector<Problem>& problems) {
            const sim::Terrain& terrain = document.map.terrain;
            const sim::PassabilityRules& rules = display.passabilityRules();
            for (const content::MissionHouse& house : document.map.houses) {
                const data::HouseTypeDefinition* type = houseType(display, house.type);
                if (type == nullptr) {
                    continue;
                }
                const std::uint8_t ore = type->mine == data::MineKind::Iron   ? sim::kMineSiteIron
                                         : type->mine == data::MineKind::Gold ? sim::kMineSiteGold
                                                                              : std::uint8_t{0};
                bool bad = false;
                data::forEachFootprintTile(
                    *type, house.x, house.y, [&](data::FootprintTile tile, data::HousePlanTile) {
                        if (!terrain.containsTile(tile.x, tile.y)) {
                            bad = true;
                            return;
                        }
                        covered[terrain.tileIndex(tile.x, tile.y)] = true;
                        if (ore != 0) {
                            bad = bad || (terrain.mineSiteAt(tile.x, tile.y) & ore) == 0;
                            return;
                        }
                        const sim::TileSurroundings ground = bareGround(terrain, tile.x, tile.y);
                        bad = bad || !walkable(ground, rules) || wetCorner(ground);
                    });
                if (bad) {
                    const data::FootprintTile door = data::entranceTile(*type, house.x, house.y);
                    problems.push_back({.kind = ProblemKind::House,
                                        .player = house.owner,
                                        .tile = sim::TilePos{door.x, door.y}});
                }
            }
        }

        void flagTiles(const content::MapDocument& document, const sim::World& display,
                       const std::vector<bool>& covered, Flags& flags) {
            const sim::Terrain& terrain = document.map.terrain;
            const sim::PassabilityRules& rules = display.passabilityRules();
            const sim::TreeRules& trees = display.treeRules();
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    // A house's entrance is a road, and the house is listed as a whole.
                    if (terrain.overlayAt(x, y) == sim::TileOverlay::Road &&
                        !covered[terrain.tileIndex(x, y)] && !walkable(bareGround(terrain, x, y), rules)) {
                        flags.set({x, y}, ProblemKind::Road);
                    }
                    if (trees.startAge(terrain.objectAt(x, y)) != 0) {
                        // A shore tree and a tree among rocks stand on many maps.
                        const sim::TileSurroundings ground = bareGround(terrain, x, y);
                        if (!walkable(ground, rules) && wetCorner(ground)) {
                            flags.set({x, y}, ProblemKind::Tree);
                        }
                    }
                }
            }
            for (const content::MissionField& field : document.map.fields) {
                const auto [x, y] = field.tile;
                if (terrain.containsTile(x, y) &&
                    !sim::tileIsSoil(sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain),
                                     rules)) {
                    flags.set(field.tile, ProblemKind::Field);
                }
            }
        }

        void flagUnits(const content::MapDocument& document, const sim::World& display, Flags& flags) {
            const sim::PassabilityCache& passability = display.passability();
            const auto& types = display.unitDefinitions().types.types;
            const auto check = [&](sim::UnitType type, sim::TilePos tile) {
                const auto index = static_cast<std::size_t>(type);
                if (index >= types.size() || !document.map.terrain.containsTile(tile.x, tile.y)) {
                    return;
                }
                const sim::Passability needed = passabilityOf(types[index].passability);
                // Maps lay roads along beaches where crabs already are, which harms nobody.
                const bool pavedCrab =
                    needed == sim::Passability::Crab &&
                    document.map.terrain.overlayAt(tile.x, tile.y) == sim::TileOverlay::Road;
                if (!pavedCrab && !passability.passable(tile.x, tile.y, needed)) {
                    flags.set(tile, ProblemKind::Unit);
                }
            };
            for (const content::MissionUnit& unit : document.map.units) {
                check(unit.type, unit.tile);
            }
            for (const content::MissionGroup& group : document.map.groups) {
                for (const auto& member : group.members) {
                    check(member.type, member.tile);
                }
            }
        }

    }

    std::vector<Problem> checkMap(const content::MapDocument& document, const sim::World& display) {
        const sim::Terrain& terrain = document.map.terrain;
        std::vector<Problem> problems;
        checkPlayers(document, problems);
        checkReach(document, display, problems);
        std::vector<bool> covered(
            static_cast<std::size_t>(terrain.width()) * static_cast<std::size_t>(terrain.height()), false);
        checkHouses(document, display, covered, problems);
        Flags flags(terrain);
        flagTiles(document, display, covered, flags);
        flagUnits(document, display, flags);
        flags.collect(problems);
        return problems;
    }

}
