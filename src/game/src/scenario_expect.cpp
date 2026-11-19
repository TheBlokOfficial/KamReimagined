#include <kr/game/scenario_expect.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/snapshot.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        std::string tileText(sim::TilePos tile) {
            return "(" + std::to_string(tile.x) + "," + std::to_string(tile.y) + ")";
        }

        bool inRect(sim::TilePos tile, const data::ScenarioRect& rect) {
            return tile.x >= rect.x0 && tile.x <= rect.x1 && tile.y >= rect.y0 && tile.y <= rect.y1;
        }

        std::string rectText(const data::ScenarioRect& rect) {
            return "[" + std::to_string(rect.x0) + "," + std::to_string(rect.y0) + "," +
                   std::to_string(rect.x1) + "," + std::to_string(rect.y1) + "]";
        }

        // The failures of one entry are joined with "; ".
        void add(std::string& out, const std::string& text) {
            if (!out.empty()) {
                out += "; ";
            }
            out += text;
        }

        const sim::Unit* livingUnit(const sim::World& world, sim::EntityId<sim::Unit> id) {
            const sim::Unit* unit = world.units().get(id);
            return unit != nullptr && !sim::isDeadOrDying(*unit) ? unit : nullptr;
        }

        // Squared distance from `tile` to the target of `distance`, or -1 when its house is gone.
        std::int64_t distance2(const sim::World& world, const ScenarioIds& ids,
                               const data::ScenarioDistance& distance, sim::TilePos tile) {
            if (distance.house.empty()) {
                const std::int64_t dx = tile.x - distance.tile.x;
                const std::int64_t dy = tile.y - distance.tile.y;
                return dx * dx + dy * dy;
            }
            const auto found = ids.find(distance.house);
            const auto* id =
                found == ids.end() ? nullptr : std::get_if<sim::EntityId<sim::House>>(&found->second);
            const sim::House* house = id != nullptr ? world.houses().get(*id) : nullptr;
            if (house == nullptr) {
                return -1;
            }
            return sim::nearestCellDistance2(
                tile, sim::houseCells(world.houseTypes().types[house->type].plan, {house->x, house->y}));
        }

        // Updates the memory of one entry whose subject is a group; called at every observation.
        void trackGroup(const sim::World& world, const ScenarioIds& ids, const data::ScenarioExpect& entry,
                        ScenarioTrack& track) {
            if (entry.subject != data::ScenarioSubjectKind::Group ||
                (!entry.group.movedSince && !entry.group.projectilesMin)) {
                return;
            }
            const auto found = ids.find(entry.id);
            const auto* id =
                found == ids.end() ? nullptr : std::get_if<sim::EntityId<sim::Group>>(&found->second);
            const sim::Group* group = id != nullptr ? world.groups().get(*id) : nullptr;
            if (group == nullptr) {
                return;
            }
            const bool moves = entry.group.movedSince && world.tickCount() >= *entry.group.movedSince;
            for (const sim::EntityId<sim::Unit> member : group->members) {
                if (entry.group.projectilesMin &&
                    std::ranges::find(track.shooters, member) == track.shooters.end()) {
                    track.shooters.push_back(member);
                }
                const sim::Unit* unit = moves ? livingUnit(world, member) : nullptr;
                if (unit == nullptr) {
                    continue;
                }
                const auto mover = std::ranges::find(track.movers, member, &ScenarioTrack::Mover::unit);
                if (mover == track.movers.end()) {
                    track.movers.push_back({member, unit->tile, false});
                } else if (unit->tile != mover->start) {
                    mover->moved = true;
                }
            }
        }

        // The failures of a group's conditions, empty when they hold.
        std::string checkGroup(const sim::World& world, const ScenarioIds& ids, const std::string& name,
                               sim::EntityId<sim::Group> id, const data::ScenarioGroupExpect& want,
                               const ScenarioTrack& track) {
            std::string out;
            const std::string subject = "group " + name + " ";
            const sim::Group* group = world.groups().get(id);
            std::vector<std::pair<std::size_t, const sim::Unit*>> living; // slot, unit
            if (group != nullptr) {
                for (std::size_t i = 0; i < group->members.size(); ++i) {
                    if (const sim::Unit* unit = livingUnit(world, group->members[i])) {
                        living.emplace_back(i, unit);
                    }
                }
            }
            const std::size_t alive = living.size();
            const auto count = [&](const char* what, std::size_t expected) {
                add(out, subject + "alive = " + std::to_string(alive) + ", expected " + what +
                             std::to_string(expected));
            };
            if (want.alive && alive != *want.alive) {
                count("", *want.alive);
            }
            if (want.aliveMin && alive < *want.aliveMin) {
                count("at least ", *want.aliveMin);
            }
            if (want.aliveMax && alive > *want.aliveMax) {
                count("at most ", *want.aliveMax);
            }
            if (want.orderDone) {
                const bool done = group == nullptr || group->order == sim::GroupOrder::None;
                if (done != *want.orderDone) {
                    add(out, subject + "orderDone = " + (done ? "true" : "false") + ", expected " +
                                 (*want.orderDone ? "true" : "false"));
                }
            }
            if (want.onSlots && group != nullptr) {
                for (const auto& [slot, unit] : living) {
                    const sim::TilePos offset = sim::groupOffset(
                        group->direction, static_cast<std::int32_t>(slot), group->unitsPerRow);
                    const sim::TilePos slotTile{group->orderTile.x + offset.x, group->orderTile.y + offset.y};
                    const bool on = unit->tile == slotTile && !unit->isStepping() &&
                                    std::holds_alternative<sim::NoTask>(unit->task) &&
                                    unit->direction == group->direction;
                    if (on != *want.onSlots) {
                        add(out, subject + "member " + std::to_string(slot) + " at " + tileText(unit->tile) +
                                     (unit->isStepping() ? " (stepping)" : "") + ", slot " +
                                     tileText(slotTile) + ", onSlots expected " +
                                     (*want.onSlots ? "true" : "false"));
                    }
                }
            }
            if (want.inside) {
                for (const auto& [slot, unit] : living) {
                    if (!inRect(unit->tile, *want.inside)) {
                        add(out, subject + "member " + std::to_string(slot) + " at " + tileText(unit->tile) +
                                     ", expected inside " + rectText(*want.inside));
                    }
                }
            }
            if (want.distance) {
                const data::ScenarioDistance& d = *want.distance;
                for (const auto& [slot, unit] : living) {
                    const std::int64_t d2 = distance2(world, ids, d, unit->tile);
                    if (d2 < 0) {
                        add(out, subject + "distance: house " + d.house + " is gone");
                        break;
                    }
                    // Exact, in squares, like the sim's houseGoalReached.
                    const std::uint64_t scaled = 10000 * static_cast<std::uint64_t>(d2);
                    const bool tooFar = d.max100 && scaled > std::uint64_t{*d.max100} * *d.max100;
                    const bool tooNear = d.min100 && scaled < std::uint64_t{*d.min100} * *d.min100;
                    if (tooFar || tooNear) {
                        add(out, subject + "member " + std::to_string(slot) + " at " + tileText(unit->tile) +
                                     " distance^2 x10000 = " + std::to_string(scaled) +
                                     ", expected between " + (d.min100 ? std::to_string(*d.min100) : "0") +
                                     " and " + (d.max100 ? std::to_string(*d.max100) : "any") + " (x100)");
                    }
                }
            }
            if (want.movedSince) {
                const std::string since = "movedSince " + std::to_string(*want.movedSince);
                if (world.tickCount() < *want.movedSince) {
                    add(out, subject + since + ": tracking starts at that tick");
                }
                for (const auto& [slot, unit] : living) {
                    if (world.tickCount() < *want.movedSince) {
                        break;
                    }
                    const auto mover =
                        std::ranges::find(track.movers, group->members[slot], &ScenarioTrack::Mover::unit);
                    if (mover != track.movers.end() && mover->moved) {
                        continue;
                    }
                    add(out, subject + "member " + std::to_string(slot) + " at " + tileText(unit->tile) +
                                 " has not changed tile since tick " + std::to_string(*want.movedSince));
                }
            }
            for (const auto& [slot, unit] : living) {
                if ((want.conditionMin && unit->condition < *want.conditionMin) ||
                    (want.conditionMax && unit->condition > *want.conditionMax)) {
                    add(out, subject + "member " + std::to_string(slot) +
                                 " condition = " + std::to_string(unit->condition) + ", expected between " +
                                 (want.conditionMin ? std::to_string(*want.conditionMin) : "0") + " and " +
                                 (want.conditionMax ? std::to_string(*want.conditionMax) : "any"));
                }
                if (want.foodRequested && unit->foodRequested != *want.foodRequested) {
                    add(out, subject + "member " + std::to_string(slot) +
                                 " foodRequested = " + (unit->foodRequested ? "true" : "false") +
                                 ", expected " + (*want.foodRequested ? "true" : "false"));
                }
            }
            if (want.projectilesMin) {
                std::size_t flying = 0;
                world.projectiles().forEachAlive(
                    [&](sim::EntityId<sim::Projectile>, const sim::Projectile& projectile) {
                        if (std::ranges::find(track.shooters, projectile.shooter) != track.shooters.end()) {
                            ++flying;
                        }
                    });
                if (flying < *want.projectilesMin) {
                    add(out, subject + "projectiles in flight = " + std::to_string(flying) +
                                 ", expected at least " + std::to_string(*want.projectilesMin));
                }
            }
            return out;
        }

        // The names of data::ScenarioThought, which lists sim::UnitThought in the same order.
        static_assert(static_cast<int>(sim::UnitThought::Death) ==
                      static_cast<int>(data::ScenarioThought::Death));
        constexpr std::array<const char*, 8> kThoughtNames{"none",  "quest", "home", "build",
                                                           "stone", "wood",  "eat",  "death"};

        std::string checkUnit(const sim::World& world, const ScenarioIds& ids, const std::string& name,
                              sim::EntityId<sim::Unit> id, const data::ScenarioUnitExpect& want) {
            std::string out;
            const std::string subject = "unit " + name + " ";
            const sim::Unit* unit = livingUnit(world, id);
            if (want.alive && (unit != nullptr) != *want.alive) {
                add(out, subject + "alive = " + (unit != nullptr ? "true" : "false") + ", expected " +
                             (*want.alive ? "true" : "false"));
            }
            if (unit == nullptr) {
                if (want.onTile || want.inside) {
                    add(out, subject + "is not alive, so it is on no tile");
                }
                if (want.insideHouse) {
                    add(out, subject + "is not alive, so it is in no house");
                }
                if (want.hasHome) {
                    add(out, subject + "is not alive, so it has no home");
                }
                if (want.fishCount) {
                    add(out, subject + "is not alive, so it has no fish");
                }
                if (want.condition || want.conditionMin || want.conditionMax) {
                    add(out, subject + "is not alive, so it has no condition");
                }
                if (want.thought) {
                    add(out, subject + "is not alive, so it shows no thought");
                }
                if (want.eatingIn) {
                    add(out, subject + "is not alive, so it eats nowhere");
                }
                if (want.carrying) {
                    add(out, subject + "is not alive, so it carries nothing");
                }
                return out;
            }
            if (want.carrying) {
                const auto held = sim::carriedWareOf(*unit, world.deliveries());
                if (held != (want.carryingId == 0xFF ? std::nullopt : std::optional(want.carryingId))) {
                    add(out, subject + "carrying " + (held ? "ware " + std::to_string(*held) : "nothing") +
                                 ", expected " + *want.carrying);
                }
            }
            if ((want.condition && unit->condition != *want.condition) ||
                (want.conditionMin && unit->condition < *want.conditionMin) ||
                (want.conditionMax && unit->condition > *want.conditionMax)) {
                const auto text = [](const std::optional<std::int32_t>& bound, const char* fallback) {
                    return bound ? std::to_string(*bound) : std::string(fallback);
                };
                add(out, subject + "condition = " + std::to_string(unit->condition) + ", expected " +
                             (want.condition ? std::to_string(*want.condition)
                                             : "between " + text(want.conditionMin, "0") + " and " +
                                                   text(want.conditionMax, "any")));
            }
            if (want.thought) {
                const auto shown = static_cast<data::ScenarioThought>(
                    sim::shownThought(*unit, world.unitDefinitions().types.rules));
                if (shown != *want.thought) {
                    add(out, subject + "thought = " + kThoughtNames[static_cast<std::size_t>(shown)] +
                                 ", expected " + kThoughtNames[static_cast<std::size_t>(*want.thought)]);
                }
            }
            if (want.fishCount && unit->fishCount != *want.fishCount) {
                add(out, subject + "fishCount = " + std::to_string(unit->fishCount) + ", expected " +
                             std::to_string(*want.fishCount));
            }
            if (want.insideHouse && unit->insideHouse != *want.insideHouse) {
                add(out, subject + "insideHouse = " + (unit->insideHouse ? "true" : "false") + ", expected " +
                             (*want.insideHouse ? "true" : "false"));
            }
            if (want.hasHome && !unit->home.empty() != *want.hasHome) {
                add(out, subject + "hasHome = " + (unit->home.empty() ? "false" : "true") + ", expected " +
                             (*want.hasHome ? "true" : "false"));
            }
            if (want.eatingIn) {
                const auto found = ids.find(*want.eatingIn);
                const auto* houseId =
                    found == ids.end() ? nullptr : std::get_if<sim::EntityId<sim::House>>(&found->second);
                const sim::House* inn = houseId != nullptr ? world.houses().get(*houseId) : nullptr;
                const bool seated =
                    inn != nullptr && std::ranges::any_of(inn->eaters, [id](const sim::InnEater& eater) {
                        return eater.unit == id;
                    });
                if (!seated) {
                    add(out, subject + "has no seat in " + *want.eatingIn);
                }
            }
            if (want.onTile && unit->tile != sim::TilePos{want.onTile->x, want.onTile->y}) {
                add(out, subject + "at " + tileText(unit->tile) + ", expected " +
                             tileText({want.onTile->x, want.onTile->y}));
            }
            if (want.inside && !inRect(unit->tile, *want.inside)) {
                add(out,
                    subject + "at " + tileText(unit->tile) + ", expected inside " + rectText(*want.inside));
            }
            return out;
        }

        // The count a house holds of `ware`: its stock for a store or a barracks, else the slot that holds
        // the ware.
        std::optional<std::uint16_t> wareCount(const sim::World& world, const sim::House& house,
                                               std::uint8_t ware, bool output) {
            if (world.houseTypes().types[house.type].accepts != data::HouseAccepts::None) {
                return house.stock[ware];
            }
            if (house.type >= world.houseEconomy().size()) {
                return std::nullopt;
            }
            const data::HouseEconomy& economy = world.houseEconomy()[house.type];
            const std::vector<std::uint8_t>& slots = output ? economy.outputs : economy.inputs;
            const auto found = std::ranges::find(slots, ware);
            if (found == slots.end()) {
                return std::nullopt;
            }
            const auto slot = static_cast<std::size_t>(found - slots.begin());
            return output ? house.wareOut[slot] : house.wareIn[slot];
        }

        // `key` is the condition's name; `atLeast` says Min (count >= n) against Max (count <= n).
        void checkWares(std::string& out, const std::string& subject, const sim::World& world,
                        const sim::House* house, std::string_view key,
                        const std::vector<data::ScenarioWareCount>& wants, bool output, bool atLeast) {
            for (const data::ScenarioWareCount& want : wants) {
                const std::string what = subject + std::string(key) + " " + want.ware;
                if (house == nullptr) {
                    add(out, what + ": the house is destroyed, wares unknown");
                    continue;
                }
                const std::optional<std::uint16_t> held = wareCount(world, *house, want.id, output);
                if (!held) {
                    add(out, what + ": the house has no such slot");
                } else if (atLeast ? *held < want.count : *held > want.count) {
                    add(out, what + " = " + std::to_string(*held) + ", expected " +
                                 (atLeast ? "at least " : "at most ") + std::to_string(want.count));
                }
            }
        }

        // The data enum lists the sim one's values in the same order, so a cast maps them.
        static_assert(static_cast<int>(sim::HouseExhaustion::CannotCatch) ==
                      static_cast<int>(data::ScenarioExhaustion::CannotCatch));
        constexpr std::array<const char*, 8> kExhaustionNames{"none", "noTrees", "stone",      "coal",
                                                              "iron", "gold",    "fishTooFar", "cannotCatch"};
        static_assert(static_cast<int>(sim::DeliveryMode::Closed) ==
                          static_cast<int>(data::ScenarioDeliveryMode::Closed) &&
                      static_cast<int>(sim::DeliveryMode::TakeOut) ==
                          static_cast<int>(data::ScenarioDeliveryMode::TakeOut));
        constexpr std::array<const char*, 3> kDeliveryModeNames{"delivery", "closed", "takeOut"};
        static_assert(static_cast<int>(sim::WoodcutterMode::FellOnly) ==
                          static_cast<int>(data::ScenarioWoodcutterMode::FellOnly) &&
                      static_cast<int>(sim::WoodcutterMode::PlantOnly) ==
                          static_cast<int>(data::ScenarioWoodcutterMode::PlantOnly));
        constexpr std::array<const char*, 3> kWoodcutterModeNames{"plantAndFell", "fellOnly", "plantOnly"};
        static_assert(static_cast<int>(sim::HouseWorkState::Work) ==
                      static_cast<int>(data::ScenarioWorkState::Work));
        constexpr std::array<const char*, 3> kWorkStateNames{"empty", "idle", "work"};

        std::string checkHouse(const sim::World& world, const std::string& name, sim::EntityId<sim::House> id,
                               const data::ScenarioHouseExpect& want) {
            std::string out;
            const std::string subject = "house " + name + " ";
            const sim::House* house = world.houses().get(id);
            if (want.destroyed && (house == nullptr) != *want.destroyed) {
                add(out, subject + "destroyed = " + (house == nullptr ? "true" : "false") + ", expected " +
                             (*want.destroyed ? "true" : "false"));
            }
            if (house == nullptr && (want.closedForWorker || want.hasWorker || want.workState)) {
                add(out, subject + "is destroyed, closedForWorker, hasWorker and workState unknown");
            } else if (house != nullptr) {
                const auto flag = [&](const char* key, const std::optional<bool>& wanted, bool held) {
                    if (wanted && held != *wanted) {
                        add(out, subject + key + " = " + (held ? "true" : "false") + ", expected " +
                                     (*wanted ? "true" : "false"));
                    }
                };
                flag("closedForWorker", want.closedForWorker, house->closedForWorker);
                flag("hasWorker", want.hasWorker, !house->worker.empty());
                if (want.workState &&
                    static_cast<std::size_t>(house->workState) != static_cast<std::size_t>(*want.workState)) {
                    add(out, subject + "workState = " +
                                 kWorkStateNames[static_cast<std::size_t>(house->workState)] + ", expected " +
                                 kWorkStateNames[static_cast<std::size_t>(*want.workState)]);
                }
            }
            if (want.noTakeOut) {
                if (house == nullptr) {
                    add(out, subject + "is destroyed, noTakeOut unknown");
                } else {
                    std::vector<std::uint8_t> wanted = want.noTakeOutIds;
                    std::ranges::sort(wanted);
                    std::vector<std::uint8_t> held;
                    for (std::size_t ware = 0; ware < house->notTakeOut.size(); ++ware) {
                        if (house->notTakeOut[ware]) {
                            held.push_back(static_cast<std::uint8_t>(ware));
                        }
                    }
                    if (held != wanted) {
                        const auto text = [&](const std::vector<std::uint8_t>& ids) {
                            std::string list;
                            for (const std::uint8_t ware : ids) {
                                list += (list.empty() ? "[" : ", ") + world.wares().types[ware].key;
                            }
                            return list.empty() ? std::string("[]") : list + "]";
                        };
                        add(out, subject + "noTakeOut = " + text(held) + ", expected " + text(wanted));
                    }
                }
            }
            if (want.exhausted) {
                const auto held = house != nullptr ? static_cast<std::size_t>(house->exhausted) : 0;
                if (house == nullptr) {
                    add(out, subject + "is destroyed, exhausted unknown");
                } else if (held != static_cast<std::size_t>(*want.exhausted)) {
                    add(out, subject + "exhausted = " + kExhaustionNames[held] + ", expected " +
                                 kExhaustionNames[static_cast<std::size_t>(*want.exhausted)]);
                }
            }
            const auto damage = [&](const char* what, std::int32_t bound, bool broken) {
                if (house == nullptr) {
                    add(out,
                        subject + "is destroyed, damage unknown, expected " + what + std::to_string(bound));
                } else if (broken) {
                    add(out, subject + "damage = " + std::to_string(house->damage) + ", expected " + what +
                                 std::to_string(bound));
                }
            };
            if (want.damageAtLeast) {
                damage("at least ", *want.damageAtLeast,
                       house != nullptr && house->damage < *want.damageAtLeast);
            }
            if (want.damageAtMost) {
                damage("at most ", *want.damageAtMost,
                       house != nullptr && house->damage > *want.damageAtMost);
            }
            checkWares(out, subject, world, house, "outputMin", want.outputMin, true, true);
            checkWares(out, subject, world, house, "outputMax", want.outputMax, true, false);
            checkWares(out, subject, world, house, "inputMin", want.inputMin, false, true);
            checkWares(out, subject, world, house, "inputMax", want.inputMax, false, false);
            // A market's In is its stock, its Out a list of its own; the load checked the type.
            for (const bool marketOut : {false, true}) {
                const std::string key = marketOut ? "marketOut" : "marketIn";
                for (const data::ScenarioWareCount& ware : marketOut ? want.marketOut : want.marketIn) {
                    if (house == nullptr) {
                        add(out, subject + key + " " + ware.ware + ": the house is destroyed, wares unknown");
                        continue;
                    }
                    const std::uint16_t held = marketOut ? house->marketOut[ware.id] : house->stock[ware.id];
                    if (held != ware.count) {
                        add(out, subject + key + " " + ware.ware + " = " + std::to_string(held) +
                                     ", expected " + std::to_string(ware.count));
                    }
                }
            }
            for (const bool pending : {false, true}) {
                const auto& wanted = pending ? want.pendingMode : want.deliveryMode;
                if (!wanted) {
                    continue;
                }
                const std::string key = pending ? "pendingMode" : "deliveryMode";
                if (house == nullptr) {
                    add(out, subject + "is destroyed, " + key + " unknown");
                    continue;
                }
                const auto held =
                    static_cast<std::size_t>(pending ? house->pendingMode : house->deliveryMode);
                if (held != static_cast<std::size_t>(*wanted)) {
                    add(out, subject + key + " = " + kDeliveryModeNames[held] + ", expected " +
                                 kDeliveryModeNames[static_cast<std::size_t>(*wanted)]);
                }
            }
            if (want.woodcutterMode) {
                if (house == nullptr) {
                    add(out, subject + "is destroyed, woodcutterMode unknown");
                } else if (const auto held = static_cast<std::size_t>(house->woodcutterMode);
                           held != static_cast<std::size_t>(*want.woodcutterMode)) {
                    add(out, subject + "woodcutterMode = " + kWoodcutterModeNames[held] + ", expected " +
                                 kWoodcutterModeNames[static_cast<std::size_t>(*want.woodcutterMode)]);
                }
            }
            if (want.beastAges) {
                const auto text = [](const data::ScenarioBeastAges& ages) {
                    std::string list;
                    for (const std::uint8_t age : ages) {
                        list += (list.empty() ? "[" : ", ") + std::to_string(age);
                    }
                    return list + "]";
                };
                const std::vector<data::HouseEconomy>& economy = world.houseEconomy();
                if (house == nullptr) {
                    add(out, subject + "is destroyed, beastAges unknown");
                } else if (house->type >= economy.size() || !economy[house->type].beasts) {
                    add(out, subject + "breeds no beasts, expected beastAges " + text(*want.beastAges));
                } else if (house->beastAge != *want.beastAges) {
                    add(out, subject + "beastAges = " + text(house->beastAge) + ", expected " +
                                 text(*want.beastAges));
                }
            }
            if (want.recruits) {
                if (house == nullptr) {
                    add(out, subject + "is destroyed, recruits unknown");
                } else if (house->recruits.size() != *want.recruits) {
                    add(out, subject + "recruits = " + std::to_string(house->recruits.size()) +
                                 ", expected " + std::to_string(*want.recruits));
                }
            }
            if (want.eaters) {
                const auto seats = house == nullptr
                                       ? 0
                                       : std::ranges::count_if(house->eaters, [](const sim::InnEater& eater) {
                                             return !eater.unit.empty();
                                         });
                if (house == nullptr) {
                    add(out, subject + "is destroyed, eaters unknown");
                } else if (seats != *want.eaters) {
                    add(out, subject + "eaters = " + std::to_string(seats) + ", expected " +
                                 std::to_string(*want.eaters));
                }
            }
            if (want.schoolQueue || want.training) {
                const auto traineeName = [&](std::uint8_t typeId) -> std::string {
                    if (typeId == sim::kNoTrainee) {
                        return "none";
                    }
                    const auto& types = world.unitDefinitions().types.types;
                    const auto found = std::ranges::find_if(
                        types, [typeId](const data::UnitTypeDefinition& type) { return type.id == typeId; });
                    return found != types.end() ? found->key : "#" + std::to_string(typeId);
                };
                if (house == nullptr) {
                    add(out, subject + "is destroyed, school queue unknown");
                } else {
                    if (want.training) {
                        const std::uint8_t held = house->schoolQueue[0];
                        if (held != want.trainingId) {
                            add(out, subject + "training = " + traineeName(held) + ", expected " +
                                         traineeName(want.trainingId));
                        }
                    }
                    if (want.schoolQueue) {
                        std::string held;
                        for (std::size_t slot = 1; slot < house->schoolQueue.size(); ++slot) {
                            if (house->schoolQueue[slot] != sim::kNoTrainee) {
                                held += (held.empty() ? "[" : ", ") + traineeName(house->schoolQueue[slot]);
                            }
                        }
                        std::string wanted;
                        for (const std::string& type : *want.schoolQueue) {
                            wanted += (wanted.empty() ? "[" : ", ") + type;
                        }
                        held += held.empty() ? "[]" : "]";
                        wanted += wanted.empty() ? "[]" : "]";
                        if (held != wanted) {
                            add(out, subject + "schoolQueue = " + held + ", expected " + wanted);
                        }
                    }
                }
            }
            return out;
        }

        std::string checkArea(const sim::World& world, const data::ScenarioAreaExpect& want) {
            std::string out;
            const std::string subject = "area " + rectText(want.rect) + " ";
            const auto width = static_cast<std::uint32_t>(world.terrain().width());
            std::uint32_t trees = 0;
            std::uint32_t saplings = 0;
            for (const sim::TreeAge& tree : world.trees()) {
                const auto x = static_cast<std::int32_t>(tree.tile % width);
                const auto y = static_cast<std::int32_t>(tree.tile / width);
                if (!inRect({x, y}, want.rect)) {
                    continue;
                }
                ++trees;
                if (world.treeRules().isSapling(world.terrain().objectAt(x, y))) {
                    ++saplings;
                }
            }
            const auto count = [&](const char* what, std::uint32_t held,
                                   const std::optional<std::uint32_t>& min,
                                   const std::optional<std::uint32_t>& max) {
                if (min && held < *min) {
                    add(out, subject + what + " = " + std::to_string(held) + ", expected at least " +
                                 std::to_string(*min));
                }
                if (max && held > *max) {
                    add(out, subject + what + " = " + std::to_string(held) + ", expected at most " +
                                 std::to_string(*max));
                }
            };
            count("trees", trees, want.treesMin, want.treesMax);
            count("saplings", saplings, want.saplingsMin, want.saplingsMax);
            return out;
        }

        // Units or groups of one type (see ScenarioCountExpect for what a group's type and place are).
        std::string checkCount(const sim::World& world, const data::ScenarioExpect& entry) {
            const data::ScenarioCountExpect& want = entry.count;
            const bool groups = entry.subject == data::ScenarioSubjectKind::Groups;
            const auto type = static_cast<sim::UnitType>(want.typeId);
            const data::UnitRules& rules = world.unitDefinitions().types.rules;
            const auto matches = [&](const sim::Unit& unit) {
                return unit.type == type && (!want.owner || unit.owner == *want.owner) &&
                       (!want.in || inRect(unit.tile, *want.in)) &&
                       (!want.conditionMin || unit.condition >= *want.conditionMin) &&
                       (!want.conditionMax || unit.condition <= *want.conditionMax) &&
                       (!want.thought ||
                        sim::shownThought(unit, rules) == static_cast<sim::UnitThought>(*want.thought));
            };
            std::uint32_t held = 0;
            if (groups) {
                world.groups().forEachAlive([&](sim::EntityId<sim::Group>, const sim::Group& group) {
                    for (const sim::EntityId<sim::Unit> member : group.members) {
                        if (const sim::Unit* unit = livingUnit(world, member)) {
                            held += matches(*unit) ? 1 : 0; // the first living member stands for the group
                            return;
                        }
                    }
                });
            } else {
                world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
                    held += !sim::isDeadOrDying(unit) && matches(unit) ? 1 : 0;
                });
            }
            const std::string subject = std::string(groups ? "groups of " : "units of ") + want.type + " ";
            std::string out;
            if (want.min && held < *want.min) {
                add(out, subject + "= " + std::to_string(held) + ", expected at least " +
                             std::to_string(*want.min));
            }
            if (want.max && held > *want.max) {
                add(out, subject + "= " + std::to_string(held) + ", expected at most " +
                             std::to_string(*want.max));
            }
            return out;
        }

        // The hand's statistics counters (economy-g5-market-panel.md ST1-ST3), exact values.
        std::string checkHand(const sim::World& world, const data::ScenarioHandExpect& want) {
            const std::string subject = "hand " + std::to_string(want.hand) + " ";
            if (want.hand >= sim::kMaxPlayers) {
                return subject + "is not a player slot";
            }
            const sim::HandStats& stats = world.handStats(want.hand);
            std::string out;
            const auto counter = [&](const std::string& what, std::uint16_t held,
                                     const std::optional<std::uint16_t>& expected) {
                if (expected && held != *expected) {
                    add(out, subject + what + " = " + std::to_string(held) + ", expected " +
                                 std::to_string(*expected));
                }
            };
            for (const data::ScenarioStatCount& stat : want.houses) {
                const sim::HouseStats& held = stats.houses[stat.typeId];
                const std::string what = "house " + stat.type + " ";
                counter(what + "quantity", held.quantity, stat.quantity);
                counter(what + "wip", held.wip, stat.wip);
                counter(what + "open", held.open, stat.open);
            }
            for (const data::ScenarioStatCount& stat : want.units) {
                const sim::UnitStats& held = stats.units[stat.typeId];
                const std::string what = "unit " + stat.type + " ";
                counter(what + "quantity", held.quantity, stat.quantity);
                counter(what + "training", held.training, stat.training);
            }
            return out;
        }

        // The data enums list the same values in the same order as the sim ones, so a cast maps them.
        static_assert(static_cast<int>(sim::TileOverlay::WineSoil) ==
                      static_cast<int>(data::ScenarioOverlay::WineSoil));
        static_assert(static_cast<int>(sim::TileLock::FieldWork) ==
                      static_cast<int>(data::ScenarioLock::FieldWork));
        static_assert(static_cast<int>(sim::FieldKind::Wine) + 1 ==
                      static_cast<int>(data::ScenarioField::Wine));
        static_assert(static_cast<int>(sim::BuildState::Done) + 1 ==
                      static_cast<int>(data::ScenarioHouseState::Done));
        static_assert(static_cast<int>(sim::PlanKind::Wine) + 1 ==
                      static_cast<int>(data::ScenarioPlan::Wine));

        constexpr std::array<const char*, 7> kOverlayNames{"none", "dig1", "dig2",    "dig3",
                                                           "dig4", "road", "wineSoil"};
        constexpr std::array<const char*, 6> kLockNames{"none",   "house",    "fenced",
                                                        "digged", "roadWork", "fieldWork"};
        constexpr std::array<const char*, 4> kDepositNames{"stone", "coal", "iron", "gold"};
        constexpr std::array<const char*, 3> kFieldNames{"none", "corn", "wine"};
        constexpr std::array<const char*, 5> kHouseStateNames{"none", "fenced", "wood", "stone", "done"};
        constexpr std::array<const char*, 5> kPlanNames{"none", "house", "road", "corn", "wine"};

        std::string checkTile(const sim::World& world, const data::ScenarioTileExpect& want) {
            std::string out;
            const sim::TilePos tile{want.tile.x, want.tile.y};
            const std::string subject = "tile " + tileText(tile) + " ";
            const sim::Terrain& terrain = world.terrain();
            if (!terrain.containsTile(tile.x, tile.y)) {
                return subject + "is not on the map";
            }
            const auto differs = [&](const char* what, const char* held, const char* expected) {
                add(out, subject + what + " = " + held + ", expected " + expected);
            };
            if (want.deposit) {
                const std::optional<data::Deposit> held =
                    sim::decodeDeposit(terrain.depositAt(tile.x, tile.y));
                const data::Deposit& wanted = want.deposit->deposit;
                if (held != (want.deposit->none ? std::optional<data::Deposit>{}
                                                : std::optional<data::Deposit>{wanted})) {
                    const auto text = [](const std::optional<data::Deposit>& deposit) {
                        if (!deposit) {
                            return std::string("none");
                        }
                        return std::string(kDepositNames[static_cast<std::size_t>(deposit->resource)]) + ":" +
                               (deposit->exhausted ? "exhausted" : std::to_string(deposit->stage));
                    };
                    add(out, subject + "deposit = " + text(held) + ", expected " +
                                 text(want.deposit->none ? std::optional<data::Deposit>{} : wanted));
                }
            }
            if (want.kind) {
                const auto held = static_cast<std::uint8_t>(terrain.kindAt(tile.x, tile.y));
                if (held != want.kindId) {
                    add(out, subject + "kind = " + std::to_string(held) + ", expected " + *want.kind);
                }
            }
            if (want.overlay) {
                const auto held = static_cast<std::size_t>(terrain.overlayAt(tile.x, tile.y));
                if (held != static_cast<std::size_t>(*want.overlay)) {
                    differs("overlay", kOverlayNames[held],
                            kOverlayNames[static_cast<std::size_t>(*want.overlay)]);
                }
            }
            if (want.lock) {
                const auto held = static_cast<std::size_t>(terrain.lockAt(tile.x, tile.y));
                if (held != static_cast<std::size_t>(*want.lock)) {
                    differs("lock", kLockNames[held], kLockNames[static_cast<std::size_t>(*want.lock)]);
                }
            }
            const std::optional<sim::FieldEntry> field = world.fieldAt(tile);
            if (want.field) {
                const std::size_t held = field ? static_cast<std::size_t>(field->kind) + 1 : 0;
                if (held != static_cast<std::size_t>(*want.field)) {
                    differs("field", kFieldNames[held], kFieldNames[static_cast<std::size_t>(*want.field)]);
                }
            }
            if (want.fieldStage) {
                if (!field) {
                    add(out, subject + "has no field, fieldStage unknown");
                } else {
                    // The visual stage the field's age and stubble show.
                    const data::FieldStages& stages = world.fieldStages();
                    const std::optional<std::size_t> stage =
                        data::fieldStageIndex(field->kind == sim::FieldKind::Corn ? stages.corn : stages.wine,
                                              field->age, field->stubble);
                    if (stage != static_cast<std::size_t>(*want.fieldStage)) {
                        add(out, subject + "fieldStage = " + (stage ? std::to_string(*stage) : "none") +
                                     ", expected " + std::to_string(*want.fieldStage));
                    }
                }
            }
            if (want.fieldAge) {
                if (!field) {
                    add(out, subject + "has no field, fieldAge unknown");
                } else if (field->age != *want.fieldAge) {
                    add(out, subject + "fieldAge = " + std::to_string(field->age) + ", expected " +
                                 std::to_string(*want.fieldAge));
                }
            }
            if (want.object) {
                const std::uint8_t held = terrain.objectAt(tile.x, tile.y);
                if (held != *want.object) {
                    add(out, subject + "object = " + std::to_string(held) + ", expected " +
                                 std::to_string(*want.object));
                }
            }
            if (want.plan) {
                const std::span<const sim::PlanOnTile> plans = world.plansAt(tile);
                const auto wanted = static_cast<std::size_t>(*want.plan);
                const bool holds = wanted == 0 ? plans.empty()
                                               : std::ranges::any_of(plans, [&](const sim::PlanOnTile& plan) {
                                                     return static_cast<std::size_t>(plan.kind) + 1 == wanted;
                                                 });
                if (!holds) {
                    add(out,
                        subject + "plan: expected " + kPlanNames[wanted] + ", the tile has " +
                            (plans.empty() ? "none"
                                           : kPlanNames[static_cast<std::size_t>(plans.front().kind) + 1]));
                }
            }
            const sim::EntityId<sim::House> houseId = world.houseAt(tile);
            const sim::House* house = world.houses().get(houseId);
            if (want.houseState) {
                const std::size_t held =
                    house != nullptr ? static_cast<std::size_t>(house->buildState) + 1 : 0;
                if (held != static_cast<std::size_t>(*want.houseState)) {
                    differs("houseState", kHouseStateNames[held],
                            kHouseStateNames[static_cast<std::size_t>(*want.houseState)]);
                }
            }
            const auto bound = [&](const char* what, std::int32_t held,
                                   const std::optional<std::int32_t>& min,
                                   const std::optional<std::int32_t>& max) {
                if (min && held < *min) {
                    add(out, subject + what + " = " + std::to_string(held) + ", expected at least " +
                                 std::to_string(*min));
                }
                if (max && held > *max) {
                    add(out, subject + what + " = " + std::to_string(held) + ", expected at most " +
                                 std::to_string(*max));
                }
            };
            if (want.progressMin || want.progressMax || want.healthMin || want.healthMax) {
                if (house == nullptr) {
                    add(out, subject + "has no house, progress and health unknown");
                } else {
                    bound("progress", house->progress, want.progressMin, want.progressMax);
                    bound("health", world.houseHealth(houseId), want.healthMin, want.healthMax);
                }
            }
            return out;
        }

        // The failures of one entry at the world's current tick, empty when it holds.
        std::string check(const sim::World& world, const ScenarioIds& ids, const data::ScenarioExpect& entry,
                          const ScenarioTrack& track) {
            if (entry.subject == data::ScenarioSubjectKind::Area) {
                return checkArea(world, entry.area); // named by its rectangle, not an id
            }
            if (entry.subject == data::ScenarioSubjectKind::Tile) {
                return checkTile(world, entry.tile); // named by its position, not an id
            }
            if (entry.subject == data::ScenarioSubjectKind::Hand) {
                return checkHand(world, entry.hand); // named by its number, not an id
            }
            if (entry.subject == data::ScenarioSubjectKind::Units ||
                entry.subject == data::ScenarioSubjectKind::Groups) {
                return checkCount(world, entry); // named by the unit type, not an id
            }
            const auto found = ids.find(entry.id);
            if (found == ids.end()) {
                return "no scenario id '" + entry.id + "'";
            }
            switch (entry.subject) {
            case data::ScenarioSubjectKind::Group:
                if (const auto* id = std::get_if<sim::EntityId<sim::Group>>(&found->second)) {
                    return checkGroup(world, ids, entry.id, *id, entry.group, track);
                }
                break;
            case data::ScenarioSubjectKind::Unit:
                if (const auto* id = std::get_if<sim::EntityId<sim::Unit>>(&found->second)) {
                    return checkUnit(world, ids, entry.id, *id, entry.unit);
                }
                break;
            case data::ScenarioSubjectKind::House:
                if (const auto* id = std::get_if<sim::EntityId<sim::House>>(&found->second)) {
                    return checkHouse(world, entry.id, *id, entry.house);
                }
                break;
            case data::ScenarioSubjectKind::Area:
            case data::ScenarioSubjectKind::Tile:
            case data::ScenarioSubjectKind::Units:
            case data::ScenarioSubjectKind::Groups:
            case data::ScenarioSubjectKind::Hand:
                break; // handled above
            }
            return "scenario id '" + entry.id + "' is not of the kind the entry names";
        }

        std::string timeText(const data::ScenarioExpect& entry) {
            switch (entry.time) {
            case data::ScenarioTimeKind::By:
                return " (by " + std::to_string(entry.tick) + ")";
            case data::ScenarioTimeKind::During:
                return " (during " + std::to_string(entry.tick) + ".." + std::to_string(entry.lastTick) + ")";
            case data::ScenarioTimeKind::At:
                break;
            }
            return {};
        }

    }

    ScenarioEvaluator::ScenarioEvaluator(std::span<const data::ScenarioExpect> expect, const ScenarioIds& ids)
        : m_expect(expect), m_ids(ids), m_state(expect.size(), State::Pending), m_track(expect.size()),
          m_undecided(expect.size()) {
        for (const data::ScenarioExpect& entry : expect) {
            m_lastTick = std::max(m_lastTick, entry.lastTick);
        }
    }

    void ScenarioEvaluator::observe(const sim::World& world) {
        const std::uint32_t now = world.tickCount();
        for (std::size_t i = 0; i < m_expect.size(); ++i) {
            if (m_state[i] != State::Pending) {
                continue;
            }
            const data::ScenarioExpect& entry = m_expect[i];
            const auto fail = [&](const std::string& text) {
                m_state[i] = State::Failed;
                --m_undecided;
                m_failures.push_back(ScenarioFailure{i, now,
                                                     "expect[" + std::to_string(i) + "] at " +
                                                         std::to_string(now) + timeText(entry) + ": " +
                                                         text});
            };
            const auto pass = [&] {
                m_state[i] = State::Satisfied;
                --m_undecided;
            };
            trackGroup(world, m_ids, entry, m_track[i]);
            // A deadline is watched from the start; the other kinds wait for their first tick.
            if (now < entry.tick && entry.time != data::ScenarioTimeKind::By) {
                continue;
            }
            if (now > entry.lastTick) {
                fail("the entry was not observed in its ticks");
                continue;
            }
            const std::string text = check(world, m_ids, entry, m_track[i]);
            switch (entry.time) {
            case data::ScenarioTimeKind::At:
                if (text.empty()) {
                    pass();
                } else {
                    fail(text);
                }
                break;
            case data::ScenarioTimeKind::By:
                if (text.empty()) {
                    pass();
                } else if (now == entry.tick) {
                    fail(text);
                }
                break;
            case data::ScenarioTimeKind::During:
                if (!text.empty()) {
                    fail(text);
                } else if (now == entry.lastTick) {
                    pass();
                }
                break;
            }
        }
    }

}
