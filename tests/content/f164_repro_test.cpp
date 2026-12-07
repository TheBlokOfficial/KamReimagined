// F-164 diagnosis harness (throwaway, not to be merged): Barbarians with the owner's seed and no player
// commands, the AI hands driven as the game drives them, the occupancy grids compared with a rebuild after
// every tick. Prints the first divergent tick and the units around the divergent tiles before and after it.
#include "scenario_support.hpp"

#include <kr/content/controller_set.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/sim/occupancy.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::sim::TilePos;

    constexpr std::uint64_t kSeed = 16615264269372111346ULL;
    constexpr std::uint32_t kMaxTicks = 60000;

    struct Run {
        kr::content::ControllerSet controllers;
        kr::content::CommandSource source;
        std::unique_ptr<kr::sim::World> world;
    };

    Run start() {
        const auto* data = kr::content::testing::scenarioData();
        REQUIRE(data != nullptr);
        kr::content::MatchRequest request;
        request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Maps" / "Barbarians" / "Barbarians.map";
        request.seed = kSeed;
        auto assembled = kr::content::assembleMatch(request, data->sim, data->import);
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        Run run;
        run.controllers = std::make_shared<std::vector<kr::ai::Assignment>>(
            kr::content::makeControllers(assembled.setup->aiSetups, data->sim.aiTactics));
        run.world = std::make_unique<kr::sim::World>(std::move(assembled.setup->world));
        run.source = kr::content::controllerSource(run.controllers);
        run.source(*run.world); // startCommandLoop
        return run;
    }

    void step(Run& run) {
        run.world->tick();
        run.source(*run.world);
    }

    struct Diff {
        std::vector<TilePos> tiles;
        std::vector<TilePos> vertices;
        bool rebuildOk = true;
    };

    Diff compare(const kr::sim::World& world) {
        Diff diff;
        const std::int32_t w = world.terrain().width();
        const std::int32_t h = world.terrain().height();
        kr::sim::UnitOccupancy tiles(w, h);
        kr::sim::VertexOccupancy vertices(w, h);
        diff.rebuildOk = tiles.rebuild(world.units()) && vertices.rebuild(world.units());
        for (std::int32_t y = 0; y < h; ++y) {
            for (std::int32_t x = 0; x < w; ++x) {
                if (tiles.occupantAt({x, y}) != world.occupancy().occupantAt({x, y})) {
                    diff.tiles.push_back({x, y});
                }
            }
        }
        using D = kr::sim::VertexOccupancy::Diagonal;
        for (std::int32_t y = 1; y < h; ++y) {
            for (std::int32_t x = 1; x < w; ++x) {
                for (const D d : {D::NwSe, D::NeSw}) {
                    if (vertices.canHold({x, y}, d) != world.vertexOccupancy().canHold({x, y}, d)) {
                        diff.vertices.push_back({x, y});
                    }
                }
            }
        }
        return diff;
    }

    void dumpUnit(const kr::sim::World& world, kr::sim::EntityId<kr::sim::Unit> id, const kr::sim::Unit& u) {
        std::printf("  unit slot %u gen %u type %u owner %u tile [%d,%d] next [%d,%d] step %u/%u dir %u "
                    "action %zu task %zu group %u inside %d insideOf %u hp %d cond %d exch %d\n",
                    id.slot, id.generation, static_cast<unsigned>(u.type), u.owner, u.tile.x, u.tile.y, u.next.x,
                    u.next.y, u.step, u.stepTotal, static_cast<unsigned>(u.direction), u.action.index(),
                    u.task.index(), u.group.slot, u.insideHouse ? 1 : 0, u.insideOf.slot, u.hitPoints,
                    u.condition, u.exchanging ? 1 : 0);
        (void)world;
    }

    void dumpAround(const kr::sim::World& world, const std::vector<TilePos>& tiles, const char* label) {
        std::printf("%s (tick %u)\n", label, world.tickCount());
        for (const TilePos t : tiles) {
            std::printf(" tile [%d,%d] grid occupant %u\n", t.x, t.y, world.occupancy().occupantAt(t));
        }
        world.units().forEach([&](kr::sim::EntityId<kr::sim::Unit> id, const kr::sim::Unit& u) {
            for (const TilePos t : tiles) {
                const auto near = [&](TilePos p) { return std::abs(p.x - t.x) <= 2 && std::abs(p.y - t.y) <= 2; };
                if (near(u.tile) || near(u.next) || world.occupancy().occupantAt(t) == id.slot + 1) {
                    dumpUnit(world, id, u);
                    return;
                }
            }
        });
    }

}

TEST_CASE("F-164: Barbarians occupancy stays in step with the units", "[content][f164][kam][slow]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    std::uint32_t firstBad = 0;
    Diff bad;
    {
        Run run = start();
        while (run.world->tickCount() < kMaxTicks) {
            // The world's own assert fires inside tick() on tick % 64 == 1; stop one tick short of it after
            // a divergence is already visible, so the dump below gets to run.
            step(run);
            Diff diff = compare(*run.world);
            if (!diff.rebuildOk || !diff.tiles.empty() || !diff.vertices.empty()) {
                firstBad = run.world->tickCount();
                bad = diff;
                break;
            }
        }
    }
    std::printf("F-164: first divergent tick %u, rebuildOk %d, tiles %zu, vertices %zu\n", firstBad,
                bad.rebuildOk ? 1 : 0, bad.tiles.size(), bad.vertices.size());
    if (firstBad == 0) {
        SUCCEED("no divergence");
        return;
    }
    std::vector<TilePos> focus = bad.tiles;
    focus.insert(focus.end(), bad.vertices.begin(), bad.vertices.end());
    Run again = start();
    while (again.world->tickCount() + 3 < firstBad) {
        step(again);
    }
    while (again.world->tickCount() < firstBad) {
        dumpAround(*again.world, focus, "before");
        step(again);
    }
    dumpAround(*again.world, focus, "after");
    CHECK(firstBad == 0);
}
