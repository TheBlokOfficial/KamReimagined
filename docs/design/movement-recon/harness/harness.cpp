// Headless proving ground for group (army) movement. Uses only the public kr/sim and kr/data headers.
// Scenarios are data (Scenario); runScenario(scenario, rules) -> Metrics. See results/README.md.

#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/command.hpp>
#if __has_include(<kr/sim/movement_mode.hpp>)
#include <kr/sim/movement_mode.hpp>
#define KR_HAS_MOVEMENT_MODE 1
#endif
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>
#include <string>
#include <variant>
#include <vector>

using namespace kr;
using sim::Direction;
using sim::EntityId;
using sim::TilePos;

namespace {

    // --alt-scenarios: the alternative-mode scenario families (F, R, D-*past*), the split metric and four more CSV
    // columns. Off by default, so the default matrix and CSV stay byte-identical to older runs.
    bool g_altCols = false;
    // --movement-mode flow / --flow-scenarios: the order-stop column ("stalls", ADR-0013 pkt 12) and the pkt 14
    // scenarios. Off otherwise, so the default CSV stays identical.
    bool g_flowCols = false;

    // ---------------------------------------------------------------- rules (definitions, not state)

    struct Rules {
        std::string name = "shipped";
        data::MovementRules movement;
        data::UnitTypeTable unitTypes;
        sim::PassabilityRules passability;
        std::int16_t warriorSpeed = 24; // unit.dat Speed; 24 -> 10 ticks straight, 14 diagonal
        std::uint8_t unitType = 14;     // units.json "militia" (walk passability, melee)
        std::optional<std::uint8_t> exactOverride; // --exact-max: beyond the 0..64 the movement.json parser accepts
        std::int16_t fastSpeed = 40;    // unit.dat Speed of the fast type (knight, Remake-patched 40)
        std::uint8_t fastType = 22;     // units.json "knight" (datRecord 22)
        bool alternative = false;       // --movement-mode alternative (needs the movement mode switch in sim)
        bool flow = false;              // --movement-mode flow or flow2 (ADR-0013)
        bool flow2 = false;             // --movement-mode flow2
    };

    sim::MovementMode modeOf(const Rules& rules) {
        return rules.flow ? (rules.flow2 ? sim::MovementMode::Flow2 : sim::MovementMode::Flow)
                          : (rules.alternative ? sim::MovementMode::Alternative : sim::MovementMode::Standard);
    }

    std::optional<Rules> loadRules(const std::filesystem::path& repo, const std::filesystem::path& movementPath,
                                   std::int16_t speed) {
        Rules rules;
        const auto movement = data::readMovementRules(movementPath);
        if (!movement.ok()) {
            std::fprintf(stderr, "cannot read %s\n", movementPath.string().c_str());
            return std::nullopt;
        }
        rules.movement = movement.rules;
        const auto types = data::readUnitTypes(repo / "assets_src/units/units.json");
        if (!types.ok()) {
            std::fprintf(stderr, "cannot read units.json\n");
            return std::nullopt;
        }
        rules.unitTypes = types.table;
        const auto kinds = data::readTerrainKinds(repo / "assets_src/terrain/terrain_kinds.json");
        if (!kinds.ok()) {
            std::fprintf(stderr, "cannot read terrain_kinds.json\n");
            return std::nullopt;
        }
        const std::array<data::MapElement, data::kMapElementCount> objects{};
        rules.passability = sim::PassabilityRules(kinds.table, objects);
        rules.warriorSpeed = speed;
        return rules;
    }

    sim::UnitDefinitions makeDefinitions(const Rules& rules, std::optional<std::uint8_t> exactMax) {
        // unit.dat is not in the repo (game install only): every record gets the same Speed.
        data::UnitDatFile dat;
        dat.records.resize(data::kUnitDatRecordCount);
        for (auto& record : dat.records) {
            record.stats.speed = rules.warriorSpeed;
            record.stats.hitPoints = 3;
        }
        dat.records[rules.unitTypes.types[rules.fastType].datRecord].stats.speed = rules.fastSpeed;
        sim::UnitDefinitions defs = sim::makeUnitDefinitions(rules.unitTypes, dat, rules.movement.speed);
        defs.animal = rules.movement.animal;
        defs.pathCost = rules.movement.pathCost;
        defs.walk = rules.movement.walk;
        defs.group = rules.movement.group;
        defs.interaction = rules.movement.interaction;
        defs.outOfTheWay = rules.movement.outOfTheWay;
        defs.jam = rules.movement.jam;
        // The alternative section exists only from commit 78c3d3f on; older trees build without it.
        [](auto& d, const auto& m) {
            if constexpr (requires { d.alternative = m.alternative; }) {
                d.alternative = m.alternative;
            }
        }(defs, rules.movement);
        // Likewise the flow section (ADR-0013); without it Flow would run on zeroed rules.
        [](auto& d, const auto& m) {
            if constexpr (requires { d.flow = m.flow; }) {
                d.flow = m.flow;
            }
        }(defs, rules.movement);
        if (rules.exactOverride) {
            defs.group.exactAssignmentMax = *rules.exactOverride;
        }
        if (exactMax) {
            defs.group.exactAssignmentMax = *exactMax;
        }
        return defs;
    }

    // ---------------------------------------------------------------- scenario data

    enum class ObstacleKind {
        // Tile base override "plain unwalkable tile" (non-layered, no kind flags), what an imported rock or
        // stone tile id gives: exactly the rect's tiles are unwalkable, so 1-tile gaps are possible.
        Rock,
        Water,    // vertex kind Water: the rect plus a 1-tile ring (water is the lower layer) is unwalkable
        Mountain, // vertex kind Stone (exactly the rect, like Rock) plus a height dome over it
        Cliff,    // heights only: a plateau at 255; the rim tiles are too steep, the top stays walkable
    };

    struct Obstacle {
        ObstacleKind kind = ObstacleKind::Rock;
        std::int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0; // inclusive tile rect
    };

    struct Order {
        // DisplaceLeader: World::walkUnit on the leader along `route` (a hand push; not a group order).
        enum class Kind { Walk, Formation, Halt, DisplaceLeader } kind = Kind::Walk;
        TilePos tile;                       // Walk: absolute order tile
        std::optional<Direction> direction; // Walk: none keeps the group's direction
        std::int32_t turnSteps = 0;         // Formation
        std::int32_t rowDelta = 0;          // Formation
        std::vector<Direction> route;       // DisplaceLeader
        // Issued when the previous order is done (group.order == None) and at least minWait ticks after it,
        // or maxWait ticks after it whatever its state (0: no such bound). Lets a follow-up chain waypoints.
        std::uint32_t minWait = 0;
        std::uint32_t maxWait = 0;
        // Also issued as soon as the leader's tile y is <= this (marches towards N), whatever the previous
        // order's state (strategies: restore the formation width once the leader is through a gap).
        std::optional<std::int32_t> leaderYMax;
    };

    // One group of a scenario.
    struct GroupSpec {
        std::int32_t size = 1;
        std::int32_t unitsPerRow = 1;
        TilePos origin{64, 64};
        Direction facing = Direction::N;
        std::vector<Order> orders;
        std::optional<Direction> expectedFacing; // final facing the scenario asks for
        bool mixedSpeed = false;                 // odd slots get Rules::fastType
    };

    struct Scenario {
        std::string id;
        std::string family; // A..E, H
        std::string hyp;    // logic.md section 7 hypothesis ids, e.g. "H1"
        std::string params; // human-readable, no commas
        std::string strategy; // set on strategy variants (strategies.csv); empty in the baseline
        std::int32_t mapW = 128, mapH = 128;
        std::vector<Obstacle> obstacles;
        // Group 0, flattened for the common case.
        std::int32_t size = 1;
        std::int32_t unitsPerRow = 1;
        TilePos origin{64, 64};
        Direction facing = Direction::N;
        std::vector<Order> orders;
        std::optional<Direction> expectedFacing;
        bool mixedSpeed = false;
        std::vector<GroupSpec> extraGroups; // more groups in the same world (H9)
        std::optional<std::uint8_t> exactAssignmentMax; // overrides movement.json group.exactAssignmentMax
        std::uint32_t timeout = 3000;
        std::uint32_t arriveBy = 0; // flow scenarios: the leader must stand on its tile by this tick (0: no bound)
        // Split metric (--alt-scenarios): the one blocking obstacle of a march towards N; members are classified by
        // the side (x < x0 left, x > x1 right) on which they step through its rows y0..y1.
        std::optional<Obstacle> splitRect;
        // Fields a CSV row carries for filtering.
        std::int32_t dist = 0;
        std::string bearing;
        std::int32_t turnDeg = 0;
        bool explicitDir = false;

        [[nodiscard]] std::vector<GroupSpec> groups() const {
            std::vector<GroupSpec> all{{size, unitsPerRow, origin, facing, orders, expectedFacing, mixedSpeed}};
            all.insert(all.end(), extraGroups.begin(), extraGroups.end());
            return all;
        }
    };

    // Over all groups of the run.
    struct Metrics {
        bool placed = false;
        bool accepted = false;
        std::uint32_t leaderArriveTick = 0; // last group's leader on its order tile; 0 = never
        std::uint32_t formedTick = 0;       // from then on every member idle on its slot with the final facing
        std::uint32_t orderDoneTick = 0;    // every group's order back to None; 0 never
        std::uint32_t endTick = 0;
        bool timeout = false;
        std::int32_t neverReached = 0;
        std::int32_t notInSlotEnd = 0;
        std::int32_t idleNotInSlotEnd = 0;
        std::int32_t exactOffSlotEnd = 0; // of notInSlotEnd, members whose slot was exact (reachable)
        std::int32_t inexactSlots = 0; // members whose slot was off-map/impassable/other area (closestTile)
        std::int32_t sharedTargets = 0; // inexact members whose first walk goal equals another member's
        double meanOverhead = 0, maxOverhead = 0, sumOverhead = 0; // walked / octile(start, end tile)
        double meanWalked = 0, maxExtraTiles = 0;
        std::int32_t spreadPeak = 0, formRadius = 0;
        std::uint64_t stalledTicks = 0; // member-ticks with a WalkAction but not stepping
        std::uint64_t waitingTicks = 0; // member-ticks with walk status Waiting
        std::uint32_t pushes = 0, exchanges = 0, sideSteps = 0;
        std::uint32_t pushbackCount = 0;
        std::uint32_t maxJam = 0;
        bool facingOk = false;
        bool groupDirOk = false;
        std::string worstMember;
        std::string endOrderTile; // group 0's orderTile at the end, "x;y"
        std::string endLeaderTile;
        // User invariant: the leader ends on its own slot (the order tile, front of the new formation).
        bool leaderFinalOnSlot = false;     // every group's leader idle on its orderTile at the end
        std::uint32_t leaderTicksToSlot = 0; // ticks from the last order to the leader's first arrival; 0 never
        std::uint32_t leaderDisplaced = 0;   // times a leader left its slot after having reached it
        bool leaderKept = false;             // members[0] is still the unit that led at the start
        std::int32_t splitMembers = 0;       // members whose side differs from their leader's (splitRect)
        std::int32_t splitSided = 0;         // members with a side (stepped beside the obstacle)
        double pushbackFrac = 0;             // max over groups of pushbackCount / (movement.json group limit)
        std::string groupDone;               // per group orderDoneTick, ';'-separated
        // What the player sees as jitter, counted from the per-tick tile positions only:
        // steps that undo the unit's previous step (tile delta == -previous delta)
        std::uint32_t reversals = 0;
        // steps that raise the unit's Chebyshev distance to its current slot
        std::uint32_t backSteps = 0;
        // member-ticks of an order in progress: off its slot, not stepping, no tile change
        std::uint32_t idleTicks = 0;
        // Groups whose order ended (order back to None) with a member off its slot: the stall stop of ADR-0013 pkt 12.
        std::uint32_t stalls = 0;
        bool overBudget = false; // Scenario::arriveBy missed
    };

    // ---------------------------------------------------------------- helpers

    constexpr std::array<const char*, 8> kDirNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    constexpr std::array<std::int32_t, 8> kDx{0, 1, 1, 1, 0, -1, -1, -1};
    constexpr std::array<std::int32_t, 8> kDy{-1, -1, 0, 1, 1, 1, 0, -1};

    Direction rotate(Direction d, std::int32_t steps) {
        return static_cast<Direction>(((static_cast<std::int32_t>(d) + steps) % 8 + 8) % 8);
    }
    std::int32_t cheb(TilePos a, TilePos b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }
    double octile(TilePos a, TilePos b) {
        const std::int32_t dx = std::abs(a.x - b.x), dy = std::abs(a.y - b.y);
        return std::max(dx, dy) + 0.41 * std::min(dx, dy);
    }
    std::int32_t defaultRow(std::int32_t n) {
        return std::max(1, static_cast<std::int32_t>(std::ceil(std::sqrt(static_cast<double>(n)))));
    }
    TilePos slotOf(const sim::Group& g, std::size_t i) {
        const TilePos off = sim::groupOffset(g.direction, static_cast<std::int32_t>(i), g.unitsPerRow);
        return {g.orderTile.x + off.x, g.orderTile.y + off.y};
    }

    sim::Terrain buildTerrain(const Scenario& s) {
        sim::Terrain t(s.mapW, s.mapH);
        for (const Obstacle& o : s.obstacles) {
            switch (o.kind) {
            case ObstacleKind::Rock:
                for (std::int32_t y = o.y0; y <= o.y1; ++y) {
                    for (std::int32_t x = o.x0; x <= o.x1; ++x) {
                        if (t.containsTile(x, y)) {
                            t.setTileBase(x, y, sim::encodeTileBase({.layered = false, .flags = 0}));
                        }
                    }
                }
                break;
            case ObstacleKind::Water:
            case ObstacleKind::Mountain: {
                // Vertex kinds: a rect of Stone vertices x0..x1+1 blocks exactly tiles x0..x1 (edge tiles
                // with 2 Stone corners keep the grass base), Water (lower layer) blocks one ring more.
                const auto kind = o.kind == ObstacleKind::Water ? sim::TerrainKind::Water : sim::TerrainKind::Stone;
                for (std::int32_t y = o.y0; y <= o.y1 + 1; ++y) {
                    for (std::int32_t x = o.x0; x <= o.x1 + 1; ++x) {
                        if (t.containsVertex(x, y)) {
                            t.setVertexKind(x, y, kind);
                        }
                    }
                }
                if (o.kind == ObstacleKind::Mountain) {
                    const double cx = (o.x0 + o.x1 + 1) / 2.0, cy = (o.y0 + o.y1 + 1) / 2.0;
                    const double r = std::max(o.x1 + 1 - o.x0, o.y1 + 1 - o.y0) / 2.0;
                    for (std::int32_t y = o.y0 + 1; y <= o.y1; ++y) {
                        for (std::int32_t x = o.x0 + 1; x <= o.x1; ++x) {
                            const double d = std::max(std::abs(x - cx), std::abs(y - cy)) / r;
                            t.setVertexHeight(x, y, static_cast<std::uint8_t>(std::clamp(255.0 * (1 - d), 0.0, 255.0)));
                        }
                    }
                }
                break;
            }
            case ObstacleKind::Cliff:
                for (std::int32_t y = o.y0; y <= o.y1 + 1; ++y) {
                    for (std::int32_t x = o.x0; x <= o.x1 + 1; ++x) {
                        if (t.containsVertex(x, y) && x > o.x0 && x <= o.x1 && y > o.y0 && y <= o.y1) {
                            t.setVertexHeight(x, y, 255);
                        }
                    }
                }
                break;
            }
        }
        return t;
    }

    // ---------------------------------------------------------------- frames

    struct FrameSink {
        std::ostringstream out;
        std::int32_t bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
    };

    void drawFrame(FrameSink& sink, const sim::World& world, const std::vector<EntityId<sim::Group>>& gids,
                   const std::string& label) {
        const auto& pass = world.passability();
        std::map<std::pair<int, int>, char> slotChar;
        std::map<std::pair<int, int>, char> unitChar;
        sink.out << "--- " << label << " tick " << world.tickCount();
        for (std::size_t gi = 0; gi < gids.size(); ++gi) {
            const sim::Group* g = world.groups().get(gids[gi]);
            for (std::size_t i = 0; i < g->members.size(); ++i) {
                const TilePos slot = slotOf(*g, i);
                const bool ok = world.terrain().containsTile(slot.x, slot.y) &&
                                pass.passable(slot.x, slot.y, sim::Passability::Walk);
                slotChar[{slot.x, slot.y}] = ok ? 'o' : 'X';
                const sim::Unit* u = world.units().get(g->members[i]);
                char c = gi == 0 ? 'u' : 'v';
                if (i == 0) {
                    c = gi == 0 ? '@' : '&';
                } else if (u->tile == slot && !u->isStepping()) {
                    c = gi == 0 ? 'U' : 'V';
                } else if (const auto* w = std::get_if<sim::WalkAction>(&u->action)) {
                    if (w->status == sim::InteractionStatus::Pushed) {
                        c = 'p';
                    } else if (!u->isStepping()) {
                        c = 'w';
                    }
                } else if (!u->isStepping()) {
                    c = 's'; // standing (Stay) off its slot
                }
                unitChar[{u->next.x, u->next.y}] = c;
            }
            const sim::Unit* leader = world.units().get(g->members[0]);
            sink.out << " | group" << gi << " order " << (g->order == sim::GroupOrder::None ? "None" : "WalkTo")
                     << " dir " << kDirNames[static_cast<int>(g->direction)] << " upr " << int(g->unitsPerRow)
                     << " orderTile (" << g->orderTile.x << "," << g->orderTile.y << ") leader (" << leader->tile.x
                     << "," << leader->tile.y << ") pushbacks " << g->pushbackCount;
        }
        sink.out << "\n     x " << sink.bx0 << ".." << sink.bx1 << ", y " << sink.by0 << ".." << sink.by1 << "\n";
        for (std::int32_t y = sink.by0; y <= sink.by1; ++y) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "%4d ", y);
            sink.out << buf;
            for (std::int32_t x = sink.bx0; x <= sink.bx1; ++x) {
                char c = ' ';
                if (auto it = unitChar.find({x, y}); it != unitChar.end()) {
                    c = it->second;
                } else if (auto st = slotChar.find({x, y}); st != slotChar.end()) {
                    c = st->second;
                } else if (world.terrain().containsTile(x, y)) {
                    c = pass.passable(x, y, sim::Passability::Walk) ? '.' : '#';
                }
                sink.out << c;
            }
            sink.out << "\n";
        }
    }

    // ---------------------------------------------------------------- the run

    struct MemberTrack {
        TilePos start;
        TilePos prev;
        double walked = 0;
        bool reached = false;
        bool wasPushed = false;
        bool wasExchanging = false;
        std::int32_t lastSideStep = sim::WalkAction::kNoSideStep;
        std::optional<TilePos> firstTarget; // first walk goal after the last order
        std::int32_t stepsLeft = 0, stepsRight = 0; // steps into tiles beside splitRect
        bool exact = true;                   // MemberOrderTask.exact of the last order
        TilePos lastStep{0, 0};              // tile delta of the unit's latest step; {0,0} = none yet
    };

    struct GroupRun {
        GroupSpec spec;
        EntityId<sim::Group> id;
        std::size_t nextOrder = 0;
        std::uint32_t lastIssue = 0;
        std::uint32_t doneTick = 0;
        std::uint32_t leaderArrive = 0;
        bool inexactCounted = false;
        bool leaderOnSlot = false;
        EntityId<sim::Unit> originalLeader;
        std::uint32_t leaderDisplaced = 0;
        [[nodiscard]] bool onLastOrder() const { return nextOrder == spec.orders.size(); }
    };

    Metrics runScenario(const Scenario& s, const Rules& rules, FrameSink* frames = nullptr) {
        Metrics m;
#ifdef KR_HAS_MOVEMENT_MODE
        const sim::MovementMode mode = modeOf(rules);
        sim::World world(buildTerrain(s), 1, {}, makeDefinitions(rules, s.exactAssignmentMax), rules.passability, mode);
#else
        sim::World world(buildTerrain(s), 1, {}, makeDefinitions(rules, s.exactAssignmentMax), rules.passability);
#endif
        std::vector<GroupRun> runs;
        std::map<std::uint64_t, MemberTrack> tracks;
        auto key = [](EntityId<sim::Unit> id) { return (std::uint64_t{id.slot} << 32) | id.generation; };
        std::int32_t x0 = s.origin.x, y0 = s.origin.y, x1 = s.origin.x, y1 = s.origin.y;
        auto grow = [&](TilePos p) {
            x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y);
        };
        for (const GroupSpec& spec : s.groups()) {
            std::vector<sim::World::MemberPlacement> placement;
            for (std::int32_t i = 0; i < spec.size; ++i) {
                const TilePos off = sim::groupOffset(spec.facing, i, spec.unitsPerRow);
                const std::uint8_t type = spec.mixedSpeed && i % 2 == 1 ? rules.fastType : rules.unitType;
                placement.push_back({.type = sim::UnitType{type}, .tile = {spec.origin.x + off.x, spec.origin.y + off.y},
                                     .condition = 2700});
                grow(placement.back().tile);
            }
            for (const Order& o : spec.orders) {
                if (o.kind == Order::Kind::Walk) {
                    const Direction d = o.direction.value_or(spec.facing);
                    for (std::int32_t i = 0; i < spec.size; ++i) {
                        const TilePos off = sim::groupOffset(d, i, spec.unitsPerRow);
                        grow({o.tile.x + off.x, o.tile.y + off.y});
                    }
                }
            }
            GroupRun run{.spec = spec};
            run.id = world.insertGroup(0, spec.facing, static_cast<std::uint8_t>(spec.unitsPerRow), placement);
            if (run.id.empty()) {
                return m;
            }
            run.originalLeader = world.groups().get(run.id)->members[0];
            for (const auto id : world.groups().get(run.id)->members) {
                const sim::Unit* u = world.units().get(id);
                tracks[key(id)] = {.start = u->tile, .prev = u->tile};
            }
            runs.push_back(run);
        }
        m.placed = true;
        if (s.splitRect && g_altCols) {
            grow({s.splitRect->x0 - 1, s.splitRect->y0});
            grow({s.splitRect->x1 + 1, s.splitRect->y1});
        }
        std::vector<EntityId<sim::Group>> gids;
        for (const auto& r : runs) gids.push_back(r.id);
        if (frames != nullptr) {
            const std::int32_t margin = 5;
            frames->bx0 = std::max(0, x0 - margin); frames->by0 = std::max(0, y0 - margin);
            frames->bx1 = std::min(s.mapW - 1, x1 + margin); frames->by1 = std::min(s.mapH - 1, y1 + margin);
            drawFrame(*frames, world, gids, "start");
        }

        bool anyAccepted = false;
        auto issue = [&](GroupRun& run) {
            const Order& o = run.spec.orders[run.nextOrder++];
            bool ok = false;
            switch (o.kind) {
            case Order::Kind::Walk:
                ok = world.orderGroupWalk(run.id, o.tile, o.direction, sim::OrderSource::Player);
                break;
            case Order::Kind::Formation:
                ok = world.orderGroupFormation(run.id, o.turnSteps, o.rowDelta);
                break;
            case Order::Kind::Halt:
                ok = world.orderGroupHalt(run.id);
                break;
            case Order::Kind::DisplaceLeader:
                ok = world.walkUnit(world.groups().get(run.id)->members[0], o.route);
                break;
            }
            anyAccepted = anyAccepted || ok;
            run.lastIssue = world.tickCount();
            run.doneTick = 0;
            run.leaderArrive = 0;
            run.leaderOnSlot = false;
        };
        for (auto& run : runs) issue(run);
        const std::set<std::uint32_t> frameTicks{10, 30, 60, 100, 160, 250, 400, 700, 1000, 1500, 2200, 3000};

        while (world.tickCount() < s.timeout) {
            world.tick();
            const std::uint32_t t = world.tickCount();
            bool allFormed = true;
            bool allDone = true;
            for (GroupRun& run : runs) {
                const sim::Group* g = world.groups().get(run.id);
                const bool lastOrder = run.onLastOrder();
                if (!run.inexactCounted && lastOrder) {
                    // MemberOrderTask.exact is set when the order is given; read it once for the last order.
                    for (const auto id : g->members) {
                        if (const auto* task = std::get_if<sim::MemberOrderTask>(&world.units().get(id)->task)) {
                            m.inexactSlots += task->exact ? 0 : 1;
                            tracks[key(id)].exact = task->exact;
                        }
                    }
                    run.inexactCounted = true;
                }
                const sim::Unit* leader = world.units().get(g->members[0]);
                std::int32_t spread = 0;
                std::uint32_t idleThisTick = 0;
                const Direction want = run.spec.expectedFacing.value_or(g->direction);
                for (std::size_t i = 0; i < g->members.size(); ++i) {
                    const auto id = g->members[i];
                    const sim::Unit* u = world.units().get(id);
                    MemberTrack& tr = tracks[key(id)];
                    {
                        const TilePos slotNow = slotOf(*g, i);
                        if (u->tile != tr.prev) {
                            const TilePos delta{u->tile.x - tr.prev.x, u->tile.y - tr.prev.y};
                            if (delta.x == -tr.lastStep.x && delta.y == -tr.lastStep.y &&
                                (tr.lastStep.x != 0 || tr.lastStep.y != 0)) {
                                ++m.reversals;
                            }
                            if (cheb(u->tile, slotNow) > cheb(tr.prev, slotNow))
                                ++m.backSteps;
                            tr.lastStep = delta;
                        } else if (u->tile != slotNow && !u->isStepping()) {
                            ++idleThisTick;
                        }
                    }
                    if (u->tile != tr.prev && s.splitRect && lastOrder && u->tile.y >= s.splitRect->y0 &&
                        u->tile.y <= s.splitRect->y1) {
                        if (u->tile.x < s.splitRect->x0) ++tr.stepsLeft;
                        if (u->tile.x > s.splitRect->x1) ++tr.stepsRight;
                    }
                    if (u->tile != tr.prev) {
                        tr.walked += (u->tile.x != tr.prev.x && u->tile.y != tr.prev.y) ? 1.41 : 1.0;
                        tr.prev = u->tile;
                    }
                    const TilePos slot = slotOf(*g, i);
                    const bool onSlot = u->tile == slot && !u->isStepping();
                    if (onSlot && lastOrder) tr.reached = true;
                    const auto* stay = std::get_if<sim::StayAction>(&u->action);
                    allFormed = allFormed && lastOrder && onSlot && stay != nullptr && u->direction == want;
                    spread = std::max(spread, cheb(u->tile, leader->tile));
                    const auto* w = std::get_if<sim::WalkAction>(&u->action);
                    if (w != nullptr) {
                        if (lastOrder && !tr.firstTarget && w->distance100 != sim::WalkAction::kNoGoal) {
                            tr.firstTarget = w->target;
                        }
                        if (!u->isStepping()) ++m.stalledTicks;
                        if (w->status == sim::InteractionStatus::Waiting) ++m.waitingTicks;
                        const bool pushed = w->status == sim::InteractionStatus::Pushed;
                        if (pushed && !tr.wasPushed) ++m.pushes;
                        tr.wasPushed = pushed;
                        if (w->lastSideStep != tr.lastSideStep && w->lastSideStep != sim::WalkAction::kNoSideStep) {
                            ++m.sideSteps;
                        }
                        tr.lastSideStep = w->lastSideStep;
                    } else {
                        tr.wasPushed = false;
                        tr.lastSideStep = sim::WalkAction::kNoSideStep;
                    }
                    if (u->exchanging && !tr.wasExchanging) ++m.exchanges;
                    tr.wasExchanging = u->exchanging;
                    m.maxJam = std::max<std::uint32_t>(m.maxJam, world.jamAt(u->tile));
                }
                m.spreadPeak = std::max(m.spreadPeak, spread);
                // Only while the group's order runs: once it is None (orderDoneTick) a standing unit is not waiting.
                if (g->order != sim::GroupOrder::None)
                    m.idleTicks += idleThisTick;
                const bool leaderOn = leader->tile == g->orderTile && !leader->isStepping();
                if (lastOrder && run.leaderArrive == 0 && leaderOn) {
                    run.leaderArrive = t;
                }
                if (lastOrder && run.leaderArrive != 0 && run.leaderOnSlot && !leaderOn) {
                    ++run.leaderDisplaced;
                }
                run.leaderOnSlot = lastOrder && leaderOn;
                if (!lastOrder) {
                    allDone = false;
                    const Order& o = run.spec.orders[run.nextOrder];
                    const bool ready = g->order == sim::GroupOrder::None && t - run.lastIssue >= o.minWait;
                    const bool gate = o.leaderYMax && leader->tile.y <= *o.leaderYMax;
                    if (ready || gate || (o.maxWait != 0 && t - run.lastIssue >= o.maxWait)) {
                        issue(run);
                    }
                    continue;
                }
                if (g->order == sim::GroupOrder::None) {
                    if (run.doneTick == 0) {
                        run.doneTick = t;
                        for (std::size_t i = 0; i < g->members.size(); ++i) {
                            const sim::Unit* u = world.units().get(g->members[i]);
                            if (u->tile != slotOf(*g, i) || u->isStepping()) {
                                ++m.stalls;
                                break;
                            }
                        }
                    }
                } else {
                    allDone = false;
                }
            }
            if (allFormed) {
                if (m.formedTick == 0) m.formedTick = t;
            } else {
                m.formedTick = 0; // must hold to the end
            }
            if (frames != nullptr && frameTicks.contains(t)) {
                drawFrame(*frames, world, gids, "t");
            }
            if (allDone) {
                std::uint32_t done = 0;
                for (const auto& run : runs) done = std::max(done, run.doneTick);
                m.orderDoneTick = done;
                // Wait a little after done so the final turn and Stay settle, then stop.
                if (allFormed || t - done >= 60) break;
            }
        }
        m.accepted = anyAccepted;
        m.endTick = world.tickCount();
        m.facingOk = true;
        m.groupDirOk = true;
        m.leaderFinalOnSlot = true;
        m.leaderKept = true;
        std::int32_t counted = 0;
        std::int32_t members = 0;
        double worst = 0, sumW = 0, sumS = 0;
        std::map<std::pair<int, int>, int> targetUse;
        std::vector<TilePos> inexactTargets;
        for (std::size_t gi = 0; gi < runs.size(); ++gi) {
            const GroupRun& run = runs[gi];
            const sim::Group* g = world.groups().get(run.id);
            m.timeout = m.timeout || g->order != sim::GroupOrder::None;
            m.pushbackCount += g->pushbackCount;
            {
                const auto& gr = rules.movement.group;
                const double limit = gr.pushbackPerMember100 / 100.0 *
                                     std::pow(static_cast<double>(g->members.size()), gr.pushbackExponent100 / 100.0);
                m.pushbackFrac = std::max(m.pushbackFrac, limit > 0 ? g->pushbackCount / limit : 0.0);
                m.groupDone += (gi == 0 ? "" : ";") + std::to_string(run.doneTick);
            }
            m.leaderArriveTick = run.leaderArrive == 0 ? 0 : std::max(m.leaderArriveTick, run.leaderArrive);
            m.overBudget = m.overBudget || (s.arriveBy != 0 && (run.leaderArrive == 0 || run.leaderArrive > s.arriveBy));
            const Direction want = run.spec.expectedFacing.value_or(g->direction);
            m.groupDirOk = m.groupDirOk && g->direction == want;
            {
                const sim::Unit* leader = world.units().get(g->members[0]);
                m.leaderFinalOnSlot = m.leaderFinalOnSlot && leader->tile == g->orderTile && !leader->isStepping();
                m.leaderDisplaced += run.leaderDisplaced;
                m.leaderKept = m.leaderKept && g->members[0] == run.originalLeader;
                if (run.leaderArrive != 0) {
                    m.leaderTicksToSlot = std::max(m.leaderTicksToSlot, run.leaderArrive - run.lastIssue);
                }
            }
            if (gi == 0) {
                const sim::Unit* leader = world.units().get(g->members[0]);
                m.endOrderTile = std::to_string(g->orderTile.x) + ";" + std::to_string(g->orderTile.y);
                m.endLeaderTile = std::to_string(leader->tile.x) + ";" + std::to_string(leader->tile.y);
            }
            auto sideOf = [](const MemberTrack& t) {
                return t.stepsLeft == 0 && t.stepsRight == 0 ? 0 : (t.stepsLeft >= t.stepsRight ? -1 : 1);
            };
            const std::int32_t leaderSide = sideOf(tracks[key(g->members[0])]);
            for (std::size_t i = 0; i < g->members.size(); ++i) {
                const auto id = g->members[i];
                const sim::Unit* u = world.units().get(id);
                const MemberTrack& tr = tracks[key(id)];
                const TilePos slot = slotOf(*g, i);
                if (const std::int32_t side = sideOf(tr); side != 0) {
                    ++m.splitSided;
                    m.splitMembers += leaderSide != 0 && side != leaderSide ? 1 : 0;
                }
                const bool onSlot = u->tile == slot && !u->isStepping();
                ++members;
                m.neverReached += tr.reached ? 0 : 1;
                if (!onSlot) {
                    ++m.notInSlotEnd;
                    m.exactOffSlotEnd += tr.exact ? 1 : 0;
                    if (std::holds_alternative<sim::StayAction>(u->action) && !u->isStepping()) ++m.idleNotInSlotEnd;
                    if (tr.firstTarget) inexactTargets.push_back(*tr.firstTarget);
                }
                if (tr.firstTarget) ++targetUse[{tr.firstTarget->x, tr.firstTarget->y}];
                m.facingOk = m.facingOk && u->direction == want;
                m.formRadius = std::max(m.formRadius, cheb(slot, g->orderTile));
                m.meanWalked += tr.walked;
                const double straight = octile(tr.start, u->tile);
                sumW += tr.walked;
                sumS += straight;
                m.maxExtraTiles = std::max(m.maxExtraTiles, tr.walked - straight);
                if (straight >= 1.0) {
                    const double ratio = tr.walked / straight;
                    m.meanOverhead += ratio;
                    ++counted;
                    if (ratio > worst) {
                        worst = ratio;
                        std::ostringstream os;
                        os << "g" << gi << "slot" << i << " " << tr.walked << "/" << straight;
                        m.worstMember = os.str();
                    }
                    m.maxOverhead = std::max(m.maxOverhead, ratio);
                }
            }
        }
        for (const TilePos p : inexactTargets) {
            m.sharedTargets += targetUse[{p.x, p.y}] > 1 ? 1 : 0;
        }
        m.sumOverhead = sumS > 0 ? sumW / sumS : 0;
        m.meanOverhead = counted > 0 ? m.meanOverhead / counted : 0;
        m.meanWalked /= static_cast<double>(members);
        if (frames != nullptr) {
            drawFrame(*frames, world, gids, "end");
        }
        return m;
    }

    // ---------------------------------------------------------------- matrix

    std::vector<Scenario> buildMatrix() {
        std::vector<Scenario> all;
        const std::vector<std::int32_t> sizes{1, 4, 9, 10, 16, 20, 25, 36, 60, 100};
        const TilePos center{64, 64};
        auto base = [&](const std::string& family, std::int32_t size, std::int32_t upr) {
            Scenario s;
            s.family = family;
            s.size = size;
            s.unitsPerRow = std::clamp(upr, 1, size);
            s.origin = center;
            return s;
        };
        auto tag = [](const Scenario& s) {
            return "n" + std::to_string(s.size) + "r" + std::to_string(s.unitsPerRow);
        };

        // A. straight march, 8 bearings x 3 distances x {keep facing, face the march}
        for (const std::int32_t n : sizes) {
            std::vector<std::int32_t> rows{defaultRow(n)};
            if (n == 16 || n == 25 || n == 36 || n == 60) {
                for (const std::int32_t r : {3, 4, 5, 6, 8, 10}) {
                    if (r < n && r != defaultRow(n)) rows.push_back(r);
                }
            }
            for (const std::int32_t r : rows) {
                const bool variant = r != defaultRow(n);
                for (const std::int32_t dist : {5, 15, 40}) {
                    if (variant && dist != 15) continue; // row variants: one distance
                    for (std::int32_t b = 0; b < 8; ++b) {
                        for (const bool withDir : {false, true}) {
                            if (variant && withDir) continue;
                            Scenario s = base("A", n, r);
                            const Direction bd = static_cast<Direction>(b);
                            s.orders.push_back({.tile = {center.x + kDx[b] * dist, center.y + kDy[b] * dist},
                                                .direction = withDir ? std::optional{bd} : std::nullopt});
                            s.expectedFacing = withDir ? bd : Direction::N;
                            s.dist = dist;
                            s.bearing = kDirNames[b];
                            s.explicitDir = withDir;
                            s.turnDeg = withDir ? 45 * std::min(b, 8 - b) : 0;
                            s.id = "A-" + tag(s) + "-d" + std::to_string(dist) + "-" + kDirNames[b] + (withDir ? "-face" : "-keep");
                            s.params = std::string("march ") + kDirNames[b] + " " + std::to_string(dist) +
                                       (withDir ? " facing march" : " keep facing N");
                            all.push_back(s);
                        }
                    }
                }
            }
        }

        // B. turn in place: OrderGroupFormation turnSteps 1..4, and a walk to the own order tile with a new direction
        for (const std::int32_t n : sizes) {
            for (std::int32_t k = 1; k <= 4; ++k) {
                for (const bool viaWalk : {false, true}) {
                    Scenario s = base("B", n, defaultRow(n));
                    if (viaWalk) {
                        s.orders.push_back({.tile = center, .direction = rotate(Direction::N, k)});
                    } else {
                        s.orders.push_back({.kind = Order::Kind::Formation, .turnSteps = k});
                    }
                    s.expectedFacing = rotate(Direction::N, k);
                    s.turnDeg = 45 * k;
                    s.explicitDir = true;
                    s.id = "B-" + tag(s) + "-turn" + std::to_string(45 * k) + (viaWalk ? "-walk" : "-formation");
                    s.params = "turn in place " + std::to_string(45 * k) + (viaWalk ? " via walk to own tile" : " via OrderGroupFormation");
                    all.push_back(s);
                }
            }
        }

        // C. reposition with a turn: forward / backward / sideways(E), 3/8/20 tiles, final dir 0..180 clockwise
        for (const std::int32_t n : sizes) {
            for (const auto& [bname, b] : std::vector<std::pair<std::string, std::int32_t>>{{"fwd", 0}, {"back", 4}, {"side", 2}}) {
                for (const std::int32_t dist : {3, 8, 20}) {
                    for (std::int32_t k = 0; k <= 4; ++k) {
                        Scenario s = base("C", n, defaultRow(n));
                        const Direction d = rotate(Direction::N, k);
                        s.orders.push_back({.tile = {center.x + kDx[b] * dist, center.y + kDy[b] * dist}, .direction = d});
                        s.expectedFacing = d;
                        s.dist = dist;
                        s.bearing = bname;
                        s.turnDeg = 45 * k;
                        s.explicitDir = true;
                        s.id = "C-" + tag(s) + "-" + bname + std::to_string(dist) + "-turn" + std::to_string(45 * k);
                        s.params = "reposition " + bname + " " + std::to_string(dist) + " then face " + kDirNames[k];
                        all.push_back(s);
                    }
                }
            }
        }

        // D. obstacles: start (64,100) facing N, order to (64,64) facing N (36 tiles). Walls span the whole map.
        const TilePos dStart{64, 100}, dGoal{64, 64};
        struct DCase {
            std::string name, desc;
            std::vector<Obstacle> obs;
            TilePos goal;
        };
        std::vector<DCase> cases;
        cases.push_back({"rock1", "1x1 rock 10 tiles ahead", {{ObstacleKind::Rock, 64, 90, 64, 90}}, dGoal});
        cases.push_back({"rock3", "3x3 rock 10 tiles ahead", {{ObstacleKind::Rock, 63, 88, 65, 90}}, dGoal});
        for (const std::int32_t gap : {1, 2, 3, 5}) {
            const std::int32_t gx0 = 64 - (gap - 1) / 2, gx1 = gx0 + gap - 1;
            cases.push_back({"wallgap" + std::to_string(gap), "full-width wall at y82 with a " + std::to_string(gap) + "-tile gap",
                             {{ObstacleKind::Rock, 0, 82, gx0 - 1, 82}, {ObstacleKind::Rock, gx1 + 1, 82, 127, 82}}, dGoal});
        }
        cases.push_back({"wallend", "31-tile wall without gap at y82 (detour round an end)", {{ObstacleKind::Rock, 49, 82, 79, 82}}, dGoal});
        cases.push_back({"mountain15", "15x15 mountain (Stone+heights) centred on the path", {{ObstacleKind::Mountain, 57, 75, 71, 89}}, dGoal});
        for (const std::int32_t w : {1, 2}) {
            // A 15-row band across the map with a corridor of width w on the path.
            const std::int32_t cx0 = 64 - (w - 1) / 2, cx1 = cx0 + w - 1;
            cases.push_back({"corridor" + std::to_string(w), "15-long corridor " + std::to_string(w) + " wide through a full-width band y75..89",
                             {{ObstacleKind::Rock, 0, 75, cx0 - 1, 89}, {ObstacleKind::Rock, cx1 + 1, 75, 127, 89}}, dGoal});
        }
        cases.push_back({"slotsblocked", "rock 6x8 covering the right half of the destination formation",
                         {{ObstacleKind::Rock, 65, 60, 70, 67}}, dGoal});
        cases.push_back({"lakefar", "lake 31x12 between start and goal; goal 2 tiles past its far shore",
                         {{ObstacleKind::Water, 49, 70, 79, 81}}, {64, 66}});
        cases.push_back({"mountainfar", "mountain 21x15 between start and goal; goal 2 tiles past it",
                         {{ObstacleKind::Mountain, 54, 70, 74, 84}}, {64, 66}});
        cases.push_back({"cliffslots", "goal formation half on a 9x9 cliff plateau (height-only obstacle)",
                         {{ObstacleKind::Cliff, 65, 58, 73, 66}}, dGoal});
        for (const auto& c : cases) {
            for (const std::int32_t n : {1, 9, 16, 25, 36, 60, 100}) {
                std::vector<std::int32_t> rows{defaultRow(n)};
                if (c.name.starts_with("corridor") || c.name == "wallgap1") {
                    if (n >= 9 && n != 100)
                        rows.push_back(n >= 25 ? 10 : 2); // n=100 is already 10 wide
                }
                for (const std::int32_t r : rows) {
                    Scenario s = base("D", n, r);
                    s.origin = dStart;
                    s.obstacles = c.obs;
                    s.orders.push_back({.tile = c.goal, .direction = std::nullopt});
                    s.expectedFacing = Direction::N;
                    s.dist = cheb(dStart, c.goal);
                    s.bearing = "N";
                    s.id = "D-" + tag(s) + "-" + c.name;
                    if (c.obs.size() == 1 && c.name != "slotsblocked" && c.name != "cliffslots") {
                        s.splitRect = c.obs[0];
                    }
                    s.params = c.desc;
                    all.push_back(s);
                }
            }
        }
        // H. Hypotheses of notes/logic.md section 7 (tagged in `hyp`).
        auto hypBase = [&](const std::string& h, std::int32_t n, std::int32_t r, TilePos origin) {
            Scenario s = base("H", n, r);
            s.hyp = h;
            s.origin = origin;
            s.expectedFacing = Direction::N;
            s.bearing = "N";
            return s;
        };
        auto turn = [&](const std::string& h, std::int32_t n, std::int32_t r, std::int32_t k,
                        std::optional<std::uint8_t> exactMax, const std::string& suffix) {
            Scenario s = hypBase(h, n, r, center);
            s.orders.push_back({.kind = Order::Kind::Formation, .turnSteps = k});
            s.expectedFacing = rotate(Direction::N, k);
            s.turnDeg = 45 * k;
            s.explicitDir = true;
            s.exactAssignmentMax = exactMax;
            s.id = "H-" + tag(s) + "-turn" + std::to_string(45 * k) + suffix;
            s.params = "turn in place " + std::to_string(45 * k) + " via OrderGroupFormation" +
                       (exactMax ? " exactAssignmentMax " + std::to_string(*exactMax) : "");
            all.push_back(s);
        };
        turn("H2", 20, 1, 4, std::nullopt, "");
        turn("H6", 30, 10, 4, std::nullopt, "");
        turn("H6", 24, 10, 4, std::nullopt, "");
        turn("H6", 30, 10, 4, std::uint8_t{64}, "-exact64");
        turn("H6", 36, 6, 4, std::uint8_t{64}, "-exact64");
        {
            Scenario s = hypBase("H5", 20, 5, center);
            s.orders.push_back({.tile = {center.x + 1, center.y}, .direction = Direction::N});
            s.dist = 1;
            s.bearing = "side";
            s.explicitDir = true;
            s.id = "H-" + tag(s) + "-side1";
            s.params = "step 1 tile sideways (E) keeping facing N";
            all.push_back(s);
        }
        // H7: lake x44..84 y72..84 (Water: tiles y71..85 unwalkable); goal rows run into it.
        for (const std::int32_t gy : {69, 70}) {
            Scenario s = hypBase("H7", 30, 10, dStart);
            s.obstacles = {{ObstacleKind::Water, 44, 72, 84, 84}};
            s.orders.push_back({.tile = {64, gy}, .direction = std::nullopt});
            s.origin = {64, 100};
            // Start south of the lake, goal on its north shore with the rear rows in the water.
            s.obstacles = {{ObstacleKind::Water, 44, gy + 2, 84, 84}};
            s.dist = cheb(s.origin, {64, gy});
            s.id = "H-" + tag(s) + "-lakeslots-y" + std::to_string(gy);
            s.params = "goal on the far shore of a lake; rear rows of the formation fall in the water";
            all.push_back(s);
        }
        {
            Scenario s = hypBase("H8", 30, 10, dStart);
            s.obstacles = {{ObstacleKind::Rock, 0, 82, 63, 82}, {ObstacleKind::Rock, 65, 82, 127, 82}};
            s.orders.push_back({.tile = dGoal, .direction = std::nullopt});
            s.dist = 36;
            s.id = "H-" + tag(s) + "-wallgap1";
            s.params = "30 in rows of 10 through a 1-tile gap in a full-width wall";
            all.push_back(s);
        }
        for (const auto& [n, r] : std::vector<std::pair<std::int32_t, std::int32_t>>{{9, 3}, {16, 4}, {30, 10}}) {
            Scenario s = hypBase("H9", n, r, {64, 100});
            s.obstacles = {{ObstacleKind::Rock, 0, 82, 63, 82}, {ObstacleKind::Rock, 65, 82, 127, 82}};
            s.orders.push_back({.tile = {64, 60}, .direction = std::nullopt});
            GroupSpec other{.size = n, .unitsPerRow = r, .origin = {64, 64}, .facing = Direction::S,
                            .orders = {{.tile = {64, 104}, .direction = std::nullopt}}, .expectedFacing = Direction::S};
            s.extraGroups.push_back(other);
            s.dist = 40;
            s.id = "H-" + tag(s) + "-twogroups-gap1";
            s.params = "two groups march head-on through the same 1-tile gap";
            all.push_back(s);
        }
        {
            Scenario s = hypBase("H11", 20, 5, center);
            s.orders.push_back({.tile = {64, 54}, .direction = std::nullopt});
            s.orders.push_back({.kind = Order::Kind::DisplaceLeader,
                                .route = {Direction::E, Direction::E, Direction::E, Direction::E, Direction::SE, Direction::SE}});
            s.orders.push_back({.kind = Order::Kind::Formation, .rowDelta = 1, .minWait = 80});
            s.orders.push_back({.kind = Order::Kind::Formation, .rowDelta = -1});
            s.orders.push_back({.kind = Order::Kind::Formation, .rowDelta = 1});
            s.dist = 10;
            s.id = "H-" + tag(s) + "-displaced-leader-formation";
            s.params = "march 10 N; leader walked 6 tiles away by hand; then 3x OrderGroupFormation(rowDelta +1 -1 +1)";
            all.push_back(s);
        }
        for (const bool mixed : {false, true}) {
            Scenario s = hypBase("H12", 20, 5, {64, 110});
            s.mixedSpeed = mixed;
            s.orders.push_back({.tile = {64, 50}, .direction = std::nullopt});
            s.dist = 60;
            s.id = "H-" + tag(s) + "-march60" + (mixed ? "-mixed" : "-uniform");
            s.params = std::string("march 60 N; ") + (mixed ? "odd slots knights (Speed 40) the rest militia (24)" : "all militia");
            all.push_back(s);
        }
        {
            Scenario s = hypBase("H10", 20, 5, dStart);
            s.obstacles = {{ObstacleKind::Rock, 60, 60, 68, 68}};
            s.orders.push_back({.tile = dGoal, .direction = std::nullopt});
            s.dist = 36;
            s.id = "H-" + tag(s) + "-goalonrock";
            s.params = "order tile inside a 9x9 rock (bypassing the UI check)";
            all.push_back(s);
        }
        // Tags on matrix rows that already cover a hypothesis.
        for (Scenario& s : all) {
            if (s.id.starts_with("B-n20r5-turn180")) s.hyp = "H1";
            if (s.id.starts_with("B-n20r5-turn90")) s.hyp = "H3";
            if (s.id.starts_with("B-n20r5-turn45")) s.hyp = "H4";
            if (s.id.starts_with("B-n20r1-turn180")) s.hyp = "H2";
        }

        // E. The sim has one walk mode (every member paths to its own slot); see README. Waypoint chains
        // are the follow-up hook: one example, the corridor taken via a waypoint in front of it.
        for (const std::int32_t n : {9, 25, 36}) {
            Scenario s = base("E", n, defaultRow(n));
            s.origin = dStart;
            const std::int32_t cx0 = 64;
            s.obstacles = {{ObstacleKind::Rock, 0, 75, cx0 - 1, 89}, {ObstacleKind::Rock, cx0 + 1, 75, 127, 89}};
            s.orders.push_back({.tile = {64, 92}, .direction = std::nullopt});
            s.orders.push_back({.tile = dGoal, .direction = std::nullopt});
            s.expectedFacing = Direction::N;
            s.dist = 36;
            s.bearing = "N";
            s.id = "E-" + tag(s) + "-corridor1-waypoint";
            s.params = "corridor1 with a waypoint at (64 92) first";
            all.push_back(s);
        }
        return all;
    }


    // ---------------------------------------------------------------- alternative-mode scenarios (--alt-scenarios)

    // F: a lone-order foreign slot. Group A walks to T and its leader stands on T; group B (group 0 of the scenario)
    // is ordered so that its slot k falls on T. `early`: A arrives first and B walks into a standing leader; late: B
    // stands first and A's leader walks to a tile held by a member of B. Both orders are asked to end.
    // R: standing n=60 formation turned by the button (orderGroupFormation) in rows of 6/8/10; the rowDepartGap sweep
    // runs this family (and the B family) with several movement.json variants.
    // D past: lake / mountain between start and goal, the goal k tiles past the obstacle (k=1: first free tile), so
    // the rear rows of the formation fall into it and the leader has to finish on its own (ADR-0012 pkt 11).
    std::vector<Scenario> buildAltScenarios() {
        std::vector<Scenario> all;
        const TilePos target{64, 64};
        for (const bool early : {true, false}) {
            for (const std::int32_t nA : {1, 9}) {
                for (const auto& [nB, rB] : std::vector<std::pair<std::int32_t, std::int32_t>>{{16, 4}, {36, 6}}) {
                    for (const std::int32_t k : {0, nB / 2, nB - 1}) {
                        Scenario s;
                        s.family = "F";
                        s.size = nB;
                        s.unitsPerRow = rB;
                        const TilePos off = sim::groupOffset(Direction::N, k, rB);
                        const TilePos bTile{target.x - off.x, target.y - off.y};
                        s.origin = early ? TilePos{64, 104} : TilePos{64, 80};
                        s.orders.push_back({.tile = bTile, .direction = Direction::N});
                        s.expectedFacing = Direction::N;
                        GroupSpec a{.size = nA, .unitsPerRow = nA == 1 ? 1 : 3, .origin = early ? TilePos{64, 72} : TilePos{64, 108},
                                    .facing = Direction::N, .orders = {{.tile = target, .direction = Direction::N}},
                                    .expectedFacing = Direction::N};
                        s.extraGroups.push_back(a);
                        s.dist = cheb(s.origin, bTile);
                        s.bearing = "N";
                        s.id = "F-n" + std::to_string(nB) + "r" + std::to_string(rB) + "-a" + std::to_string(nA) + "-k" +
                               std::to_string(k) + (early ? "-early" : "-late");
                        s.params = std::string("group A (") + std::to_string(nA) + ") leader on (64 64); slot " + std::to_string(k) +
                                   " of group B on that tile; A arrives " + (early ? "first" : "last");
                        all.push_back(s);
                    }
                }
            }
        }
        for (const std::int32_t r : {6, 8, 10}) {
            for (const std::int32_t k : {2, 3, 4}) {
                Scenario s;
                s.family = "R";
                s.size = 60;
                s.unitsPerRow = r;
                s.origin = target;
                s.orders.push_back({.kind = Order::Kind::Formation, .turnSteps = k});
                s.expectedFacing = rotate(Direction::N, k);
                s.turnDeg = 45 * k;
                s.explicitDir = true;
                s.id = "R-n60r" + std::to_string(r) + "-turn" + std::to_string(45 * k);
                s.params = "turn in place " + std::to_string(45 * k) + " of 60 via OrderGroupFormation";
                all.push_back(s);
            }
        }
        const TilePos dStart{64, 100};
        for (const bool lake : {true, false}) {
            const Obstacle obs = lake ? Obstacle{ObstacleKind::Water, 49, 70, 79, 81} : Obstacle{ObstacleKind::Mountain, 54, 70, 74, 84};
            const std::int32_t firstFree = lake ? 68 : 69;
            for (const std::int32_t k : {1, 2, 3, 5}) {
                for (const auto& [n, rs] : std::vector<std::pair<std::int32_t, std::vector<std::int32_t>>>{
                         {16, {4, 8}}, {36, {6, 10}}, {60, {8, 12}}}) {
                    for (const std::int32_t r : rs) {
                        Scenario s;
                        s.family = "D";
                        s.size = n;
                        s.unitsPerRow = r;
                        s.origin = dStart;
                        s.obstacles = {obs};
                        s.splitRect = obs;
                        const TilePos goal{64, firstFree - (k - 1)};
                        s.orders.push_back({.tile = goal, .direction = std::nullopt});
                        s.expectedFacing = Direction::N;
                        s.dist = cheb(dStart, goal);
                        s.bearing = "N";
                        s.id = "D-n" + std::to_string(n) + "r" + std::to_string(r) + "-" + (lake ? "lake" : "mount") + "past" +
                               std::to_string(k);
                        s.params = std::string(lake ? "lake 31x12" : "mountain 21x15") + "; goal " + std::to_string(k) +
                                   " tile(s) past it (k=1 first free tile)";
                        all.push_back(s);
                    }
                }
            }
        }
        return all;
    }


    // ---------------------------------------------------------------- flow scenarios (--flow-scenarios, ADR-0013 pkt 14)

    // X: a lone member 10 tiles straight (the leader must stand there by tick 100); two Flow groups head on in a
    // corridor one tile wide; a 2 tile gap on the route; the 10x10 block turned 90 and 180 degrees in place.
    std::vector<Scenario> buildFlowScenarios() {
        std::vector<Scenario> all;
        auto make = [&](const std::string& id, const std::string& params, std::int32_t size, std::int32_t upr, TilePos origin) {
            Scenario s;
            s.family = "X";
            s.id = "X-" + id;
            s.params = params;
            s.size = size;
            s.unitsPerRow = upr;
            s.origin = origin;
            return s;
        };
        Scenario lone = make("lone10", "one member 10 tiles straight north", 1, 1, {64, 64});
        lone.orders.push_back({.tile = {64, 54}});
        lone.expectedFacing = Direction::N;
        // 10 steps of 10 ticks end at tick 100; the harness sees the leader standing one tick later (standard: 101 too).
        lone.arriveBy = 101;
        all.push_back(lone);

        Scenario head = make("headon", "two groups of 4 head on in a corridor 1 tile wide", 4, 1, {35, 64});
        head.facing = Direction::E;
        head.obstacles = {{ObstacleKind::Rock, 45, 56, 75, 63}, {ObstacleKind::Rock, 45, 65, 75, 72}};
        head.orders.push_back({.tile = {82, 64}, .direction = Direction::E});
        head.expectedFacing = Direction::E;
        head.extraGroups.push_back({.size = 4, .unitsPerRow = 1, .origin = {88, 64}, .facing = Direction::W,
                                    .orders = {{.tile = {38, 64}, .direction = Direction::W}},
                                    .expectedFacing = Direction::W});
        all.push_back(head);

        Scenario narrow = make("narrow", "36 members north through a gap 2 tiles wide", 36, 6, {64, 100});
        narrow.obstacles = {{ObstacleKind::Rock, 30, 68, 62, 75}, {ObstacleKind::Rock, 65, 68, 100, 75}};
        narrow.orders.push_back({.tile = {64, 50}});
        narrow.expectedFacing = Direction::N;
        all.push_back(narrow);

        for (const std::int32_t k : {2, 4}) {
            Scenario turn = make("rot" + std::to_string(45 * k) + "-n100", "10x10 block turned in place", 100, 10, {64, 64});
            turn.orders.push_back({.kind = Order::Kind::Formation, .turnSteps = k});
            turn.expectedFacing = rotate(Direction::N, k);
            turn.turnDeg = 45 * k;
            turn.explicitDir = true;
            all.push_back(turn);
        }
        return all;
    }

    // Save in the middle of a march, a house standing in the corridor, load into a fresh world: the hash after the
    // run must equal that of the run that never saved.
    bool runSaveCheck(const Rules& rules) {
        Scenario s;
        s.obstacles = {{ObstacleKind::Rock, 40, 55, 60, 85}, {ObstacleKind::Rock, 69, 55, 90, 85}};
        data::HouseTypeTable houses; // type 0: a wall x-2..x on row y of its position
        data::HousePlan plan{};
        for (std::size_t c = 0; c < 3; ++c) plan[3][c] = data::HousePlanTile::House;
        houses.types.push_back({.id = 0, .key = "wall", .scriptId = 0, .plan = plan, .mine = data::MineKind::None});
        auto build = [&]() {
            auto w = std::make_unique<sim::World>(buildTerrain(s), 1, houses, makeDefinitions(rules, std::nullopt),
                                                  rules.passability, modeOf(rules));
            std::vector<sim::World::MemberPlacement> placement;
            for (std::int32_t i = 0; i < 16; ++i) {
                const TilePos off = sim::groupOffset(Direction::N, i, 4);
                placement.push_back({.type = sim::UnitType{rules.unitType}, .tile = {64 + off.x, 100 + off.y}, .condition = 2700});
            }
            const auto id = w->insertGroup(0, Direction::N, 4, placement);
            return std::pair{std::move(w), id};
        };
        auto hashOf = [](const sim::World& w) {
            core::StateHasher hasher;
            w.hashState(hasher);
            return hasher.value();
        };
        constexpr std::uint32_t kHouse = 100, kSave = 150, kEnd = 700;
        auto [plain, plainId] = build();
        auto [saved, savedId] = build();
        bool ok = plain->orderGroupWalk(plainId, {64, 40}, std::nullopt, sim::OrderSource::Player) &&
                  saved->orderGroupWalk(savedId, {64, 40}, std::nullopt, sim::OrderSource::Player);
        std::unique_ptr<sim::World> loaded;
        for (std::uint32_t t = 1; t <= kEnd && ok; ++t) {
            plain->tick();
            (loaded ? *loaded : *saved).tick();
            if (t == kHouse) {
                ok = !plain->insertBuiltHouse(0, 0, 65, 70).empty() && !saved->insertBuiltHouse(0, 0, 65, 70).empty();
            }
            if (t == kSave) {
                loaded = build().first;
                ok = ok && sim::loadWorld(sim::saveWorld(*saved), *loaded) == core::ReadError::None &&
                     hashOf(*loaded) == hashOf(*saved);
            }
        }
        const bool same = ok && hashOf(*plain) == hashOf(*loaded);
        std::fprintf(stderr, "save check (house at tick %u, save at %u, end %u): %s\n", kHouse, kSave, kEnd,
                     same ? "hash equal" : "HASH DIFFERS or setup failed");
        return same;
    }

    // ---------------------------------------------------------------- strategies (order-level variants)

    // The leader tile T (for direction newDir) whose formation best covers the footprint of the formation
    // (refTile, refDir): most shared tiles, then nearest centroids, then the shortest leader walk.
    TilePos alignTile(TilePos refTile, Direction refDir, Direction newDir, std::int32_t n, std::int32_t upr) {
        std::set<std::pair<int, int>> ref;
        std::int64_t sx = 0, sy = 0;
        for (std::int32_t i = 0; i < n; ++i) {
            const TilePos o = sim::groupOffset(refDir, i, upr);
            ref.insert({refTile.x + o.x, refTile.y + o.y});
            sx += refTile.x + o.x;
            sy += refTile.y + o.y;
        }
        const std::int32_t rad = std::max(upr, (n + upr - 1) / upr) + 2;
        std::tuple<int, std::int64_t, int> bestKey{1 << 30, 0, 0};
        TilePos best = refTile;
        for (std::int32_t dy = -rad; dy <= rad; ++dy) {
            for (std::int32_t dx = -rad; dx <= rad; ++dx) {
                const TilePos t{refTile.x + dx, refTile.y + dy};
                int overlap = 0;
                std::int64_t nx = 0, ny = 0;
                for (std::int32_t i = 0; i < n; ++i) {
                    const TilePos o = sim::groupOffset(newDir, i, upr);
                    overlap += ref.contains({t.x + o.x, t.y + o.y}) ? 1 : 0;
                    nx += t.x + o.x;
                    ny += t.y + o.y;
                }
                const std::int64_t c2 = (nx - sx) * (nx - sx) + (ny - sy) * (ny - sy);
                const std::tuple<int, std::int64_t, int> key{-overlap, c2, dx * dx + dy * dy};
                if (key < bestKey) {
                    bestKey = key;
                    best = t;
                }
            }
        }
        return best;
    }

    std::vector<Scenario> buildStrategies(const std::vector<Scenario>& matrix) {
        std::vector<Scenario> out;
        auto walk = [](TilePos t, std::optional<Direction> d) {
            Order o;
            o.tile = t;
            o.direction = d;
            return o;
        };
        auto form = [](std::int32_t turn, std::int32_t row) {
            Order o;
            o.kind = Order::Kind::Formation;
            o.turnSteps = turn;
            o.rowDelta = row;
            return o;
        };
        auto add = [&](const Scenario& s, const std::string& name, std::vector<Order> orders) {
            Scenario v = s;
            v.strategy = name;
            v.orders = std::move(orders);
            out.push_back(std::move(v));
        };
        for (const Scenario& s : matrix) {
            if (s.size < 2 || !s.extraGroups.empty()) continue;
            const Direction face0 = s.facing;
            // 2. In-place turns (B formation, H turns): turn about the formation centre instead of the leader.
            const bool isFormationTurn = s.orders.size() == 1 && s.orders[0].kind == Order::Kind::Formation &&
                                         s.orders[0].turnSteps != 0 && s.orders[0].rowDelta == 0;
            if (isFormationTurn) {
                const Direction nd = rotate(face0, s.orders[0].turnSteps);
                add(s, "centre-turn", {walk(alignTile(s.origin, face0, nd, s.size, s.unitsPerRow), nd)});
                continue;
            }
            // 3. Family C (reposition with a turn) and 5. backward marches with a turn: two-phase variants.
            const bool oneWalk = s.orders.size() == 1 && s.orders[0].kind == Order::Kind::Walk && s.orders[0].direction;
            const bool famC = s.family == "C" && oneWalk && s.turnDeg > 0;
            const bool famA = s.family == "A" && oneWalk && s.explicitDir && s.turnDeg >= 90 && s.dist <= 15;
            if (famC || famA) {
                const TilePos q = s.orders[0].tile;
                const Direction nd = *s.orders[0].direction;
                const std::int32_t k = ((static_cast<int>(nd) - static_cast<int>(face0)) % 8 + 8) % 8;
                // (a) turn in place first, then march (new facing is kept on the march).
                add(s, "turn-then-march-leader", {form(k, 0), walk(q, nd)});
                add(s, "turn-then-march-centre", {walk(alignTile(s.origin, face0, nd, s.size, s.unitsPerRow), nd), walk(q, nd)});
                // (b) march with the old facing so the formation covers the target footprint, then turn into it.
                add(s, "march-then-turn-leader", {walk(q, std::nullopt), form(k, 0)});
                add(s, "march-then-turn-centre",
                    {walk(alignTile(q, nd, face0, s.size, s.unitsPerRow), std::nullopt), walk(q, nd)});
                continue;
            }
        }
        // 4. Chokepoints: wall gaps 1..3, corridors 1..2 and H8, narrowed to the gap width.
        for (const Scenario& s : matrix) {
            std::int32_t gap = 0;
            std::int32_t wpY = 0, passY = 0;
            if (s.id.find("-wallgap") != std::string::npos) {
                gap = s.id.back() - '0';
                wpY = 86;
                passY = 78;
                if (gap == 5) continue;
            } else if (s.id.find("-corridor") != std::string::npos && s.family == "D") {
                gap = s.id.back() - '0';
                wpY = 92;
                passY = 71;
            } else {
                continue;
            }
            if (s.size < 9 || s.orders.size() != 1) continue;
            Scenario m = s;
            m.mapH = 256; // a 1-wide column of 60 is 60 deep: room behind the start
            const TilePos goal = s.orders[0].tile;
            const std::int32_t narrow = gap - s.unitsPerRow; // rowDelta to the gap width (negative)
            const std::int32_t wide = -narrow;
            add(m, "direct", s.orders);
            add(m, "waypoint-only", {walk({64, wpY}, std::nullopt), walk(goal, std::nullopt)});
            if (narrow >= 0) continue;
            add(m, "narrow-start-restore-arrive", {form(0, narrow), walk(goal, std::nullopt), form(0, wide)});
            Order restore = form(0, wide);
            restore.leaderYMax = passY;
            add(m, "narrow-start-restore-pass", {form(0, narrow), walk(goal, std::nullopt), restore});
            add(m, "waypoint-narrow-restore-pass",
                {walk({64, wpY}, std::nullopt), form(0, narrow), walk(goal, std::nullopt), restore});
            // Same without waiting for the narrow formation to settle first (the next order follows after a tick),
            // for a few column widths; the width comes back once the leader is through.
            for (const std::int32_t w : {gap, 2, 3, 4}) {
                if (w < gap || w >= s.unitsPerRow || (w != gap && w == 1)) continue;
                const std::int32_t nd = w - s.unitsPerRow;
                Order go = walk(goal, std::nullopt);
                go.maxWait = 1;
                Order back = form(0, -nd);
                back.leaderYMax = passY;
                const std::string tag = "-w" + std::to_string(w);
                add(m, "narrow-nowait" + tag, {form(0, nd), go, back});
                add(m, "waypoint-narrow-nowait" + tag, {walk({64, wpY}, std::nullopt), form(0, nd), go, back});
            }
        }
        return out;
    }

    bool g_strategyCol = false; // strategies.csv: one more column

    std::string csvHeader() {
        return std::string(g_strategyCol ? "" : "") + "id,family,hyp,params,size,unitsPerRow,dist,bearing,turnDeg,explicitDir,accepted,leaderArriveTick,"
               "formedTick,orderDoneTick,endTick,timeout,neverReached,notInSlotEnd,exactOffSlotEnd,idleNotInSlotEnd,inexactSlots,"
               "sharedTargets,meanOverhead,maxOverhead,sumOverhead,meanWalked,maxExtraTiles,worstMember,spreadPeak,"
               "formRadius,stalledTicks,waitingTicks,pushes,exchanges,sideSteps,pushbackCount,maxJam,facingOk,"
               "groupDirOk,leaderFinalOnSlot,leaderTicksToSlot,leaderDisplaced,leaderKept,endOrderTile,"
               "endLeaderTile,fail,rules" + (g_altCols ? ",splitMembers,splitSided,pushbackFrac,groupDone" : "") +
               (g_strategyCol ? ",strategy" : "") + ",reversals,backSteps,idleTicks" + (g_flowCols ? ",stalls" : "");
    }

    // fail: the user's leader invariant broken, or the run did not end formed (timeout, a member off its
    // slot, wrong facing).
    std::string failReason(const Metrics& m) {
        std::string r;
        if (!m.leaderFinalOnSlot || !m.leaderKept) r += "leader;";
        if (m.timeout) r += "timeout;";
        if (g_flowCols && m.stalls > 0) r += "stall;";
        if (m.overBudget) r += "slow;";
        if (m.exactOffSlotEnd > 0) r += "offslot;";
        if (!m.facingOk) r += "facing;";
        return r;
    }

    std::string csvRow(const Scenario& s, const Metrics& m, const Rules& r) {
        std::ostringstream o;
        char d[64];
        auto f3 = [&](double v) { std::snprintf(d, sizeof d, "%.3f", v); return std::string(d); };
        o << s.id << ',' << s.family << ',' << s.hyp << ',' << s.params << ',' << s.size << ',' << s.unitsPerRow
          << ',' << s.dist << ',' << s.bearing << ',' << s.turnDeg << ',' << s.explicitDir << ',' << m.accepted
          << ',' << m.leaderArriveTick << ',' << m.formedTick << ',' << m.orderDoneTick << ',' << m.endTick << ','
          << m.timeout << ',' << m.neverReached << ',' << m.notInSlotEnd << ',' << m.exactOffSlotEnd << ','
          << m.idleNotInSlotEnd << ','
          << m.inexactSlots << ',' << m.sharedTargets << ',' << f3(m.meanOverhead) << ',' << f3(m.maxOverhead)
          << ',' << f3(m.sumOverhead) << ',' << f3(m.meanWalked) << ',' << f3(m.maxExtraTiles) << ','
          << m.worstMember << ',' << m.spreadPeak << ',' << m.formRadius << ',' << m.stalledTicks << ','
          << m.waitingTicks << ',' << m.pushes << ',' << m.exchanges << ',' << m.sideSteps << ','
          << m.pushbackCount << ',' << m.maxJam << ',' << m.facingOk << ',' << m.groupDirOk << ','
          << m.leaderFinalOnSlot << ',' << m.leaderTicksToSlot << ',' << m.leaderDisplaced << ',' << m.leaderKept
          << ',' << m.endOrderTile << ',' << m.endLeaderTile << ',' << failReason(m) << ',' << r.name;
        if (g_altCols) o << ',' << m.splitMembers << ',' << m.splitSided << ',' << f3(m.pushbackFrac) << ',' << m.groupDone;
        if (g_strategyCol) o << ',' << s.strategy;
        // Always last, after the alt and strategy columns.
        o << ',' << m.reversals << ',' << m.backSteps << ',' << m.idleTicks;
        if (g_flowCols) o << ',' << m.stalls;
        return o.str();
    }

}

int main(int argc, char** argv) {
    std::filesystem::path repo = "/home/user/KamReimagined";
    std::filesystem::path out = "results";
    std::filesystem::path movement;
    std::string filter;
    std::string rulesName = "shipped";
    std::int16_t speed = 24;
    std::string movementMode = "standard";
    std::vector<std::string> frameIds;
    bool autoFrames = true;
    bool strategies = false;
    bool flowScenarios = false;
    std::optional<std::uint8_t> exactMaxFlag;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() { return std::string(i + 1 < argc ? argv[++i] : ""); };
        if (a == "--repo") repo = next();
        else if (a == "--out") out = next();
        else if (a == "--movement") movement = next();
        else if (a == "--filter") filter = next();
        else if (a == "--speed") speed = static_cast<std::int16_t>(std::stoi(next()));
        else if (a == "--rules-name") rulesName = next();
        else if (a == "--movement-mode") movementMode = next();
        else if (a == "--frames") frameIds.push_back(next());
        else if (a == "--no-auto-frames") autoFrames = false;
        else if (a == "--strategies") strategies = true;
        else if (a == "--alt-scenarios") g_altCols = true;
        else if (a == "--flow-scenarios") flowScenarios = true;
        else if (a == "--exact-max") exactMaxFlag = static_cast<std::uint8_t>(std::stoi(next()));
        else {
            std::fprintf(stderr, "usage: harness [--repo DIR] [--out DIR] [--movement movement.json] [--speed S] "
                                 "[--rules-name NAME] [--movement-mode standard|alternative|flow] [--alt-scenarios] [--flow-scenarios] [--filter SUBSTR] [--frames ID]... [--no-auto-frames]\n");
            return 2;
        }
    }
    if (movement.empty()) movement = repo / "assets_src/units/movement.json";
    auto rules = loadRules(repo, movement, speed);
    if (!rules) return 1;
    if (movementMode != "standard" && movementMode != "alternative" && movementMode != "flow" &&
        movementMode != "flow2") {
        std::fprintf(stderr, "--movement-mode must be standard, alternative, flow or flow2\n");
        return 2;
    }
    rules->alternative = movementMode == "alternative";
    rules->flow2 = movementMode == "flow2";
    rules->flow = movementMode == "flow" || rules->flow2;
    g_flowCols = rules->flow || flowScenarios;
#ifndef KR_HAS_MOVEMENT_MODE
    if (rules->alternative) {
        std::fprintf(stderr, "this source tree has no movement mode (kr/sim/movement_mode.hpp)\n");
        return 2;
    }
#endif
    // The mode goes into the `rules` column only for Alternative, so Standard rows stay identical to older CSVs.
    rules->name = rules->alternative ? rulesName + "+alternative" : (rules->flow ? rulesName + "+" + movementMode : rulesName);
    rules->exactOverride = exactMaxFlag;
    g_strategyCol = strategies;
    std::filesystem::create_directories(out / "frames");

    std::vector<Scenario> matrix = strategies ? buildStrategies(buildMatrix()) : buildMatrix();
    if (g_altCols && !strategies) {
        const std::vector<Scenario> more = buildAltScenarios();
        matrix.insert(matrix.end(), more.begin(), more.end());
    }
    if (flowScenarios && !strategies) {
        const std::vector<Scenario> more = buildFlowScenarios();
        matrix.insert(matrix.end(), more.begin(), more.end());
    }
    std::ofstream csv(out / (strategies ? "strategies.csv" : "baseline.csv"));
    csv << csvHeader() << "\n";
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::pair<Scenario, Metrics>> results;
    for (const Scenario& s : matrix) {
        if (!filter.empty() && s.id.find(filter) == std::string::npos) continue;
        const Metrics m = runScenario(s, *rules);
        csv << csvRow(s, m, *rules) << "\n";
        results.emplace_back(s, m);
    }
    csv.close();
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::fprintf(stderr, "%zu runs in %.1f s\n", results.size(), secs);
    if (g_flowCols) {
        int timeouts = 0, stalls = 0;
        for (const auto& [sc, m] : results) {
            timeouts += m.timeout ? 1 : 0;
            stalls += m.stalls > 0 ? 1 : 0;
        }
        std::fprintf(stderr, "timeouts %d, order stops (stalls) %d\n", timeouts, stalls);
        if (flowScenarios && rules->flow && (filter.empty() || filter == "save")) {
            runSaveCheck(*rules);
        }
    }
    if (strategies) {
        std::map<std::string, int> leaderFail;
        for (const auto& [sc, m] : results) {
            if (failReason(m).find("leader") != std::string::npos) ++leaderFail[sc.strategy];
        }
        for (const auto& [name, n] : leaderFail) std::fprintf(stderr, "leader rule broken: %s %d\n", name.c_str(), n);
        return 0;
    }
    {
        // Failure summary; the leader invariant first (user requirement).
        std::ofstream sum(out / "failures.txt");
        std::map<std::string, int> byReason;
        int leaderFails = 0;
        for (const auto& [sc, m] : results) {
            const std::string why = failReason(m);
            if (why.empty()) continue;
            byReason[why]++;
            if (why.find("leader") != std::string::npos) ++leaderFails;
        }
        sum << "runs " << results.size() << ", leader not on its slot at the end: " << leaderFails << "\n";
        for (const auto& [why, n] : byReason) sum << why << " " << n << "\n";
        sum << "\n# leader failures\n";
        for (const auto& [sc, m] : results) {
            if (failReason(m).find("leader") != std::string::npos) {
                sum << sc.id << " leader end " << m.endLeaderTile << " orderTile " << m.endOrderTile
                    << " displaced " << m.leaderDisplaced << " ticksToSlot " << m.leaderTicksToSlot << "\n";
            }
        }
        sum << "\n# other failures\n";
        for (const auto& [sc, m] : results) {
            const std::string why = failReason(m);
            if (!why.empty() && why.find("leader") == std::string::npos) sum << sc.id << " " << why << "\n";
        }
    }

    // Frames: named ids plus the worst runs, re-run deterministically (the re-run must match pass 1).
    std::vector<std::string> picks = frameIds;
    auto add = [&](const std::string& id) {
        if (std::find(picks.begin(), picks.end(), id) == picks.end() && picks.size() < 16) picks.push_back(id);
    };
    if (autoFrames) {
        for (const char* id : {"D-n25r5-wallgap1", "D-n36r6-mountain15", "C-n25r5-back8-turn180", "D-n36r6-corridor1",
                               "D-n25r5-slotsblocked", "D-n36r6-lakefar",
                               "H-n16r4-twogroups-gap1", "H-n30r10-lakeslots-y69", "H-n20r5-displaced-leader-formation",
                               "H-n20r1-turn180"}) {
            add(id);
        }
        auto byKey = results;
        std::sort(byKey.begin(), byKey.end(), [](const auto& a, const auto& b) { return a.second.timeout > b.second.timeout; });
        for (std::size_t i = 0, k = 0; i < byKey.size() && k < 2 && byKey[i].second.timeout; ++i, ++k) add(byKey[i].first.id);
        std::sort(byKey.begin(), byKey.end(), [](const auto& a, const auto& b) { return a.second.neverReached > b.second.neverReached; });
        for (std::size_t i = 0, k = 0; i < byKey.size() && k < 1 && byKey[i].second.neverReached > 0; ++i, ++k) add(byKey[i].first.id);
        std::sort(byKey.begin(), byKey.end(), [](const auto& a, const auto& b) {
            return a.second.sumOverhead > b.second.sumOverhead;
        });
        for (std::size_t i = 0, k = 0; i < byKey.size() && k < 2; ++i) {
            if (byKey[i].first.size > 1) { add(byKey[i].first.id); ++k; }
        }
    }
    for (const std::string& id : picks) {
        const auto it = std::find_if(matrix.begin(), matrix.end(), [&](const Scenario& s) { return s.id == id; });
        if (it == matrix.end()) {
            std::fprintf(stderr, "no scenario %s\n", id.c_str());
            continue;
        }
        FrameSink sink;
        const Metrics m = runScenario(*it, *rules, &sink);
        const auto first = std::find_if(results.begin(), results.end(), [&](const auto& r) { return r.first.id == id; });
        const std::string row = csvRow(*it, m, *rules);
        if (first != results.end() && csvRow(first->first, first->second, *rules) != row) {
            std::fprintf(stderr, "NONDETERMINISTIC: %s\n", id.c_str());
        }
        std::ofstream f(out / "frames" / (id + ".txt"));
        f << "# " << id << ": " << it->params << "\n# legend: @ leader, U member idle on its slot, u member "
             "moving, w walker not stepping (blocked), p pushed aside, s standing off its slot, o free slot, X slot "
             "on an unwalkable tile, # unwalkable, . walkable\n# " << csvHeader() << "\n# " << row << "\n";
        f << sink.out.str();
    }
    return 0;
}
