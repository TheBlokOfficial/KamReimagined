#include "scenario_expect_table.hpp"

#include <kr/sim/house_cells.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/snapshot.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <variant>

namespace kr::content {

    namespace {

        const sim::Unit* livingUnit(const sim::World& world, sim::EntityId<sim::Unit> id) {
            const sim::Unit* unit = world.units().get(id);
            return unit != nullptr && !sim::isDeadOrDying(*unit) ? unit : nullptr;
        }

        // Updates the memory of one entry whose subject is a group; called at every observation.
        void trackGroup(const sim::World& world, const ScenarioIds& ids, const ScenarioExpect& entry,
                        ScenarioTrack& track) {
            if (entry.subject != ScenarioSubjectKind::Group ||
                (!entry.group.movedSince && !entry.group.projectilesMin && !entry.group.noShotsSince)) {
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
                if ((entry.group.projectilesMin || entry.group.noShotsSince) &&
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

        // Counts the hand's TroopHungry events of the last tick; called at every observation, which comes
        // after every World::tick().
        void trackHand(const sim::World& world, const ScenarioExpect& entry, ScenarioTrack& track) {
            if (entry.subject != ScenarioSubjectKind::Hand || !entry.hand.troopHungryCount) {
                return;
            }
            for (const sim::WorldEvent& event : world.lastEvents()) {
                const auto* hungry = std::get_if<sim::TroopHungry>(&event);
                track.troopHungry += hungry != nullptr && hungry->hand == entry.hand.hand ? 1 : 0;
            }
        }

        // Units or groups of one type (see ScenarioCountExpect for what a group's type and place are).
        void countUnits(ExpectContext& c) {
            const ScenarioCountExpect& want = c.entry.count;
            const bool groups = c.entry.subject == ScenarioSubjectKind::Groups;
            const auto type = static_cast<sim::UnitType>(want.typeId);
            const data::UnitRules& rules = c.world.unitDefinitions().types.rules;
            const auto matches = [&](const sim::Unit& unit) {
                return unit.type == type && (!want.owner || unit.owner == *want.owner) &&
                       (!want.in || inRect(unit.tile, *want.in)) &&
                       (!want.conditionMin || unit.condition >= *want.conditionMin) &&
                       (!want.conditionMax || unit.condition <= *want.conditionMax) &&
                       (!want.thought ||
                        sim::shownThought(unit, rules) == static_cast<sim::UnitThought>(*want.thought));
            };
            if (groups) {
                c.world.groups().forEachAlive([&](sim::EntityId<sim::Group>, const sim::Group& group) {
                    for (const sim::EntityId<sim::Unit> member : group.members) {
                        if (const sim::Unit* unit = livingUnit(c.world, member)) {
                            c.held += matches(*unit) ? 1 : 0; // the first living member stands for the group
                            return;
                        }
                    }
                });
            } else {
                c.world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
                    c.held += !sim::isDeadOrDying(unit) && matches(unit) ? 1 : 0;
                });
            }
            c.subject = std::string(groups ? "groups of " : "units of ") + want.type;
        }

        // Fills the context of a group, unit or house entry; false when the id is of another kind.
        bool resolve(ExpectContext& c, const ScenarioEntity& found) {
            const ScenarioExpect& entry = c.entry;
            if (entry.subject == ScenarioSubjectKind::Group) {
                const auto* id = std::get_if<sim::EntityId<sim::Group>>(&found);
                if (id == nullptr) {
                    return false;
                }
                c.subject = "group " + entry.id + " ";
                c.groupId = *id;
                c.group = c.world.groups().get(*id);
                if (c.group != nullptr) {
                    for (std::size_t i = 0; i < c.group->members.size(); ++i) {
                        if (const sim::Unit* unit = livingUnit(c.world, c.group->members[i])) {
                            c.living.emplace_back(i, unit);
                        }
                    }
                }
            } else if (entry.subject == ScenarioSubjectKind::Unit) {
                const auto* id = std::get_if<sim::EntityId<sim::Unit>>(&found);
                if (id == nullptr) {
                    return false;
                }
                c.subject = "unit " + entry.id + " ";
                c.unitId = *id;
                c.unit = livingUnit(c.world, *id);
            } else {
                const auto* id = std::get_if<sim::EntityId<sim::House>>(&found);
                if (id == nullptr) {
                    return false;
                }
                c.subject = "house " + entry.id + " ";
                c.houseId = *id;
                c.house = c.world.houses().get(*id);
            }
            return true;
        }

        // The failures of one entry at the world's current tick, empty when it holds.
        std::string check(const sim::World& world, const ScenarioIds& ids, const ScenarioExpect& entry,
                          const ScenarioTrack& track) {
            ExpectContext c(world, ids, entry, track);
            switch (entry.subject) {
            case ScenarioSubjectKind::Area: { // named by its rectangle, not an id
                c.subject = "area " + rectText(entry.area.rect) + " ";
                const auto width = static_cast<std::uint32_t>(world.terrain().width());
                for (const sim::TreeAge& tree : world.trees()) {
                    const auto x = static_cast<std::int32_t>(tree.tile % width);
                    const auto y = static_cast<std::int32_t>(tree.tile / width);
                    if (inRect({x, y}, entry.area.rect)) {
                        ++c.trees;
                        c.saplings += world.treeRules().isSapling(world.terrain().objectAt(x, y)) ? 1 : 0;
                    }
                }
                break;
            }
            case ScenarioSubjectKind::Tile: { // named by its position, not an id
                c.tile = {entry.tile.tile.x, entry.tile.tile.y};
                c.subject = "tile " + tileText(c.tile) + " ";
                if (!world.terrain().containsTile(c.tile.x, c.tile.y)) {
                    return c.subject + "is not on the map";
                }
                c.field = world.fieldAt(c.tile);
                c.houseId = world.houseAt(c.tile);
                c.house = world.houses().get(c.houseId);
                break;
            }
            case ScenarioSubjectKind::Hand: // named by its number, not an id
                c.subject = "hand " + std::to_string(entry.hand.hand) + " ";
                if (entry.hand.hand >= sim::kMaxPlayers) {
                    return c.subject + "is not a player slot";
                }
                break;
            case ScenarioSubjectKind::Units:
            case ScenarioSubjectKind::Groups: // named by the unit type, not an id
                countUnits(c);
                break;
            default: {
                const auto found = ids.find(entry.id);
                if (found == ids.end()) {
                    return "no scenario id '" + entry.id + "'";
                }
                if (!resolve(c, found->second)) {
                    return "scenario id '" + entry.id + "' is not of the kind the entry names";
                }
                break;
            }
            }
            const unsigned subjectBit = 1U << static_cast<unsigned>(entry.subject);
            for (const ExpectCondition& row : expectTable()) {
                if (row.check != nullptr && (row.subjects & subjectBit) != 0) {
                    row.check(c);
                }
            }
            return c.out;
        }

        std::string timeText(const ScenarioExpect& entry) {
            switch (entry.time) {
            case ScenarioTimeKind::By:
                return " (by " + std::to_string(entry.tick) + ")";
            case ScenarioTimeKind::During:
                return " (during " + std::to_string(entry.tick) + ".." + std::to_string(entry.lastTick) + ")";
            case ScenarioTimeKind::At:
                break;
            }
            return {};
        }

    }

    ScenarioEvaluator::ScenarioEvaluator(std::span<const ScenarioExpect> expect, const ScenarioIds& ids)
        : m_expect(expect), m_ids(ids), m_state(expect.size(), State::Pending), m_track(expect.size()),
          m_undecided(expect.size()) {
        for (const ScenarioExpect& entry : expect) {
            m_lastTick = std::max(m_lastTick, entry.lastTick);
        }
    }

    void ScenarioEvaluator::observe(const sim::World& world) {
        const std::uint32_t now = world.tickCount();
        for (std::size_t i = 0; i < m_expect.size(); ++i) {
            if (m_state[i] != State::Pending) {
                continue;
            }
            const ScenarioExpect& entry = m_expect[i];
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
            trackHand(world, entry, m_track[i]);
            // A deadline is watched from the start; the other kinds wait for their first tick.
            if (now < entry.tick && entry.time != ScenarioTimeKind::By) {
                continue;
            }
            if (now > entry.lastTick) {
                fail("the entry was not observed in its ticks");
                continue;
            }
            const std::string text = check(world, m_ids, entry, m_track[i]);
            switch (entry.time) {
            case ScenarioTimeKind::At:
                if (text.empty()) {
                    pass();
                } else {
                    fail(text);
                }
                break;
            case ScenarioTimeKind::By:
                if (text.empty()) {
                    pass();
                } else if (now == entry.tick) {
                    fail(text);
                }
                break;
            case ScenarioTimeKind::During:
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
