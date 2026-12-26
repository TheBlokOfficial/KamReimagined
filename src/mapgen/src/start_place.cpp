#include "start_place.hpp"

#include <kr/core/logger.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/place.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/placement.hpp>

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>

namespace kr::mapgen {

    namespace {

        // Puts the storehouse nearest to `start`, with a row of road across its front that is centred on the
        // entrance; the entrance it got, or none.
        std::optional<sim::TilePos> layStore(mapdoc::Stroke& map, const sim::World& display,
                                             std::uint8_t player, std::uint8_t store, sim::TilePos start,
                                             std::int32_t roadTiles) {
            const sim::Terrain& terrain = map.data().map.terrain;
            const auto road = [roadTiles](sim::TilePos entrance, std::int32_t i) {
                return sim::TilePos{entrance.x - roadTiles / 2 + i, entrance.y + 1};
            };
            const auto fits = [&](sim::TilePos entrance) {
                if (!mapdoc::canPlaceHouse(map.data(), display, player, store, entrance)) {
                    return false;
                }
                for (std::int32_t i = 0; i < roadTiles; ++i) {
                    if (!sim::canPlanField(display, sim::BuildQueryInputs{}, player, road(entrance, i),
                                           sim::PlanKind::Road)) {
                        return false;
                    }
                }
                return true;
            };
            const std::optional<sim::TilePos> entrance =
                sim::findPlace(start, terrain.width(), terrain.height(), fits);
            if (!entrance || !mapdoc::placeHouse(map, display, player, store, *entrance)) {
                return std::nullopt;
            }
            for (std::int32_t i = 0; i < roadTiles; ++i) {
                (void)mapdoc::placeRoad(map, display, player, road(*entrance, i));
            }
            return entrance;
        }

        // Stands `count` citizens of `type` on the free tiles nearest to `middle`, off the roads.
        void layCrew(mapdoc::Stroke& map, const sim::World& display, std::uint8_t player, sim::UnitType type,
                     std::int32_t count, sim::TilePos middle) {
            const sim::Terrain& terrain = map.data().map.terrain;
            const auto free = [&](sim::TilePos tile) {
                return terrain.overlayAt(tile.x, tile.y) != sim::TileOverlay::Road &&
                       mapdoc::canPlaceUnit(map.data(), display, type, tile);
            };
            for (std::int32_t i = 0; i < count; ++i) {
                const std::optional<sim::TilePos> tile =
                    sim::findPlace(middle, terrain.width(), terrain.height(), free);
                if (!tile) {
                    return;
                }
                (void)mapdoc::placeCitizen(map, display, player, type, *tile);
            }
        }

        void stockStores(const StartPlaceNumbers& numbers, mapdoc::Stroke& map) {
            const data::WareTable& wares = map.rules().sim.wares;
            const std::pair<std::string_view, std::int32_t> stock[] = {
                {"stone", numbers.stone}, {"timber", numbers.timber}, {"gold", numbers.gold},
                {"wine", numbers.wine},   {"bread", numbers.bread},   {"sausage", numbers.sausage},
                {"fish", numbers.fish}};
            for (std::size_t i = 0; i < map.data().map.houses.size(); ++i) {
                content::MissionHouse house = map.data().map.houses[i];
                for (const auto& [key, count] : stock) {
                    if (const std::optional<std::size_t> ware = wares.idOfKey(key)) {
                        house.stock[*ware] = static_cast<std::uint16_t>(count);
                    }
                }
                map.replace(mapdoc::EntityKind::House, i, house);
            }
        }

    }

    void layStartPlace(const ElementInput& in, mapdoc::Stroke& map) {
        const content::SimData& sim = map.rules().sim;
        const auto& houses = sim.houseTypes.types;
        const auto found = std::ranges::find(houses, "store", &data::HouseTypeDefinition::key);
        const std::optional<std::size_t> serf = sim.unitDefinitions.types.idOfKey("serf");
        const std::optional<std::size_t> builder = sim.unitDefinitions.types.idOfKey("builder");
        if (found == houses.end() || !serf || !builder) {
            return;
        }
        const auto store = static_cast<std::uint8_t>(found - houses.begin());
        const StartPlaceNumbers& numbers = in.numbers.startPlace;

        core::Logger log(core::LogLevel::Error, {});
        (void)map.takeChange(); // the display world is built of what is on the map already
        mapdoc::DisplayWorld display(map.data(), sim, log);
        const auto refresh = [&] {
            display.mirror(map.data(), map.takeChange());
            display.settle();
        };
        for (std::size_t p = 0; p < in.starts.size(); ++p) {
            const auto player = static_cast<std::uint8_t>(p);
            const std::optional<sim::TilePos> entrance =
                layStore(map, display.world(), player, store, in.starts[p], numbers.roadTiles);
            if (!entrance) {
                continue;
            }
            refresh();
            const sim::TilePos middle{entrance->x, entrance->y + 2}; // just past the road
            layCrew(map, display.world(), player, static_cast<sim::UnitType>(*serf), numbers.serfs, middle);
            layCrew(map, display.world(), player, static_cast<sim::UnitType>(*builder), numbers.builders,
                    middle);
            refresh();
        }
        // Last, as no placement looks at the stock and the display world need not follow it.
        stockStores(numbers, map);
    }

}
