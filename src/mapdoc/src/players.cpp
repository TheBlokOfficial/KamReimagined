#include "teams.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <cassert>
#include <utility>

namespace kr::mapdoc {

    namespace {

        // Drops every rule of or about a player for whom `gone` holds.
        // Passes every road owner of the map through `change`, as undoable tile writes.
        template <typename Edit> void rewriteRoadOwners(Stroke& stroke, const Edit& change) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    if (terrain.roadOwnerAt(x, y) != sim::kRoadOwnerNone) {
                        TileState state = stroke.tile(x, y);
                        change(state.roadOwner);
                        stroke.setTile(x, y, state);
                    }
                }
            }
        }

        template <typename Gone> void dropRules(content::OriginalMap& map, const Gone& gone) {
            std::erase_if(map.alliances, [&](const content::MissionAlliance& alliance) {
                return gone(alliance.hand) || gone(alliance.other);
            });
            std::erase_if(map.goals, [&](const content::MissionGoal& goal) {
                return gone(goal.hand) || gone(goal.target);
            });
            const auto theirs = [&](const auto& rule) { return gone(rule.hand); };
            std::erase_if(map.houseLocks, theirs);
            std::erase_if(map.unitLocks, theirs);
            std::erase_if(map.tradeLocks, theirs);
            std::erase_if(map.unlockRules, theirs);
            std::erase_if(map.clearUps, theirs);
        }

        // Whether removing `player` changes anything a world built from the map holds: something of theirs,
        // or of a later player, whose number changes.
        bool reachesWorld(const content::OriginalMap& map, std::uint8_t player) {
            const auto from = [player](std::uint8_t hand) {
                return hand >= player && hand < content::kMaxPlayers;
            };
            const auto owned = [&](const auto& entity) { return from(entity.owner); };
            const auto ruled = [&](const auto& rule) { return from(rule.hand); };
            for (std::size_t hand = player; hand < content::kMaxPlayers; ++hand) {
                if (map.aiSetups[hand]) {
                    return true;
                }
            }
            return std::ranges::any_of(map.houses, owned) || std::ranges::any_of(map.units, owned) ||
                   std::ranges::any_of(map.groups, owned) || std::ranges::any_of(map.alliances, ruled) ||
                   std::ranges::any_of(map.goals, ruled) || std::ranges::any_of(map.houseLocks, ruled) ||
                   std::ranges::any_of(map.unlockRules, ruled) || std::ranges::any_of(map.clearUps, ruled) ||
                   std::ranges::any_of(map.unitLocks, ruled) || std::ranges::any_of(map.tradeLocks, ruled);
        }

        // Takes the player's value out of a per-player array of `count` players and leaves `empty` in the
        // place that falls free.
        template <typename Array, typename Value>
        void closeGap(Array& values, std::size_t player, std::size_t count, const Value& empty) {
            std::move(values.begin() + static_cast<std::ptrdiff_t>(player) + 1,
                      values.begin() + static_cast<std::ptrdiff_t>(count),
                      values.begin() + static_cast<std::ptrdiff_t>(player));
            values[count - 1] = empty;
        }

        // The first player a person may take, else `otherwise`.
        std::uint8_t firstHuman(const content::MapMeta& meta, std::uint8_t otherwise) {
            const auto found = std::ranges::find(meta.locations, true, &content::MapLocationSetup::human);
            return found == meta.locations.end() ? otherwise
                                                 : static_cast<std::uint8_t>(found - meta.locations.begin());
        }

        // Rewrites the alliances of `player`, and those among the members of their old and new team, to
        // what the team numbers say. Players are enemies unless an alliance says otherwise.
        void alignAlliances(content::OriginalMap& map, const TeamNumbers& teams, std::size_t count,
                            std::uint8_t player, std::uint8_t oldTeam) {
            std::array<bool, content::kMaxPlayers> concerned{};
            for (std::size_t i = 0; i < count; ++i) {
                concerned[i] =
                    i == player || (teams[i] != 0 && (teams[i] == oldTeam || teams[i] == teams[player]));
            }
            std::erase_if(map.alliances, [&](const content::MissionAlliance& alliance) {
                return alliance.hand == player || alliance.other == player ||
                       (alliance.hand < count && alliance.other < count && concerned[alliance.hand] &&
                        concerned[alliance.other]);
            });
            for (std::size_t hand = 0; hand < count; ++hand) {
                for (std::size_t other = 0; other < count; ++other) {
                    if (hand != other && concerned[hand] && concerned[other] && teams[hand] != 0 &&
                        teams[hand] == teams[other]) {
                        map.alliances.push_back({.hand = static_cast<std::uint8_t>(hand),
                                                 .other = static_cast<std::uint8_t>(other),
                                                 .alliance = sim::Alliance::Ally});
                    }
                }
            }
        }

    }

    TeamNumbers teamsOfAlliances(const content::MapDocument& document) {
        const std::size_t count = std::min(document.meta.locations.size(), content::kMaxPlayers);
        std::array<std::array<bool, content::kMaxPlayers>, content::kMaxPlayers> allied{};
        for (const content::MissionAlliance& alliance : document.map.alliances) {
            if (alliance.hand < count && alliance.other < count) {
                allied[alliance.hand][alliance.other] = alliance.alliance == sim::Alliance::Ally;
            }
        }

        TeamNumbers teams{};
        std::uint8_t next = 1;
        for (std::size_t first = 0; first < count; ++first) {
            if (teams[first] != 0) {
                continue;
            }
            std::vector<std::size_t> members{first};
            for (std::size_t i = 0; i < members.size(); ++i) {
                const std::size_t member = members[i];
                for (std::size_t other = first + 1; other < count; ++other) {
                    if (teams[other] == 0 && allied[member][other] && allied[other][member] &&
                        std::ranges::find(members, other) == members.end()) {
                        members.push_back(other);
                    }
                }
            }
            if (members.size() > 1) {
                for (const std::size_t member : members) {
                    teams[member] = next;
                }
                ++next;
            }
        }
        return teams;
    }

    PlayerSettings EditorDocument::player(std::uint8_t player) const noexcept {
        assert(player < playerCount());
        const content::MapLocationSetup& setup = m_data.meta.locations[player];
        return {.human = setup.human,
                .ai = setup.classicAi || setup.advancedAi,
                .color = m_data.map.playerColors[player],
                .team = m_teams[player],
                .start = m_data.map.centerScreens[player]};
    }

    std::optional<std::uint8_t> Stroke::addPlayer() {
        const std::size_t count = m_data->meta.locations.size();
        if (count >= kMaxMapPlayers) {
            return std::nullopt;
        }
        recordEntities();
        const auto player = static_cast<std::uint8_t>(count);
        content::OriginalMap& map = m_data->map;
        dropRules(map, [player](std::uint8_t hand) { return hand == player; });
        rewriteRoadOwners(*this, [player](std::uint8_t& owner) {
            if (owner == player) {
                owner = sim::kRoadOwnerNone;
            }
        });

        const auto defaults = content::defaultPlayerColors(m_rules->import);
        const std::span<const data::Rgb8> used(map.playerColors.data(), count);
        const auto free = std::ranges::find_if(
            defaults, [&](const data::Rgb8& color) { return std::ranges::find(used, color) == used.end(); });
        map.playerColors[count] = free != defaults.end() ? *free : defaults[count];
        map.centerScreens[count].reset();
        map.aiSetups[count].reset();
        (*m_teams)[count] = 0;

        content::MapMeta& meta = m_data->meta;
        const bool hadHuman = meta.defaultHuman < count && meta.locations[meta.defaultHuman].human;
        meta.locations.push_back({.human = true, .classicAi = true, .advancedAi = true});
        if (!hadHuman) {
            meta.defaultHuman = firstHuman(meta, 0);
        }
        m_change.players = true;
        return player;
    }

    bool Stroke::removePlayer(std::uint8_t player) {
        content::MapMeta& meta = m_data->meta;
        const std::size_t count = meta.locations.size();
        if (player >= count || count == 1) {
            return false;
        }
        recordEntities();
        content::OriginalMap& map = m_data->map;
        if (reachesWorld(map, player)) {
            m_edit.rebuild = true;
            m_change.rebuild = true;
        }

        // Orders name their group by index, so the indices follow the groups that stay.
        std::vector<std::optional<std::size_t>> newIndex(map.groups.size());
        std::size_t kept = 0;
        for (std::size_t i = 0; i < map.groups.size(); ++i) {
            if (map.groups[i].owner != player) {
                newIndex[i] = kept++;
            }
        }
        std::erase_if(map.groupOrders, [&](const content::MissionGroupOrder& order) {
            return order.group >= newIndex.size() || !newIndex[order.group];
        });
        for (content::MissionGroupOrder& order : map.groupOrders) {
            order.group = *newIndex[order.group];
        }

        const auto theirs = [player](const auto& entity) { return entity.owner == player; };
        std::erase_if(map.houses, theirs);
        std::erase_if(map.units, theirs);
        std::erase_if(map.groups, theirs);
        // A rule about a number no player has would come to mean a real player after the move.
        dropRules(map, [player, count](std::uint8_t hand) { return hand == player || hand >= count; });

        const auto moveDown = [player](std::uint8_t& hand) {
            if (hand > player && hand < content::kMaxPlayers) { // nature keeps its number
                --hand;
            }
        };
        rewriteRoadOwners(*this, [&](std::uint8_t& owner) {
            if (owner == player || owner >= count) {
                owner = sim::kRoadOwnerNone;
            } else {
                moveDown(owner);
            }
        });
        for (content::MissionHouse& house : map.houses) {
            moveDown(house.owner);
        }
        for (content::MissionUnit& unit : map.units) {
            moveDown(unit.owner);
        }
        for (content::MissionGroup& group : map.groups) {
            moveDown(group.owner);
        }
        for (content::MissionAlliance& alliance : map.alliances) {
            moveDown(alliance.hand);
            moveDown(alliance.other);
        }
        for (content::MissionGoal& goal : map.goals) {
            moveDown(goal.hand);
            moveDown(goal.target);
        }
        for (content::MissionHouseLock& lock : map.houseLocks) {
            moveDown(lock.hand);
        }
        for (content::MissionUnitLock& lock : map.unitLocks) {
            moveDown(lock.hand);
        }
        for (content::MissionTradeLock& lock : map.tradeLocks) {
            moveDown(lock.hand);
        }
        for (content::MissionUnlockRule& rule : map.unlockRules) {
            moveDown(rule.hand);
        }
        for (content::MissionClearUp& clearUp : map.clearUps) {
            moveDown(clearUp.hand);
        }

        const auto defaults = content::defaultPlayerColors(m_rules->import);
        closeGap(map.playerColors, player, count, defaults[count - 1]);
        closeGap(map.centerScreens, player, count, std::nullopt);
        closeGap(map.aiSetups, player, count, std::nullopt);
        closeGap(*m_teams, player, count, std::uint8_t{0});

        const bool wasDefault = meta.defaultHuman == player;
        meta.locations.erase(meta.locations.begin() + player);
        if (wasDefault) {
            meta.defaultHuman = firstHuman(meta, 0);
        } else {
            moveDown(meta.defaultHuman);
        }
        m_change.players = true;
        return true;
    }

    bool Stroke::setPlayer(std::uint8_t player, const PlayerSettings& settings) {
        content::MapMeta& meta = m_data->meta;
        content::OriginalMap& map = m_data->map;
        const std::size_t count = meta.locations.size();
        if (player >= count || settings.team > kMaxMapPlayers ||
            (settings.start && !map.terrain.containsTile(settings.start->x, settings.start->y))) {
            return false;
        }
        content::MapLocationSetup& setup = meta.locations[player];
        const PlayerSettings old{.human = setup.human,
                                 .ai = setup.classicAi || setup.advancedAi,
                                 .color = map.playerColors[player],
                                 .team = (*m_teams)[player],
                                 .start = map.centerScreens[player]};
        if (settings == old) {
            return true;
        }
        recordEntities();
        map.playerColors[player] = settings.color;
        map.centerScreens[player] = settings.start;
        if (settings.ai != old.ai) {
            setup.classicAi = settings.ai;
            setup.advancedAi = settings.ai;
            if (!settings.ai) {
                map.aiSetups[player].reset();
            }
        }
        if (settings.human != old.human) {
            setup.human = settings.human;
            if (!meta.locations[meta.defaultHuman].human) {
                meta.defaultHuman = firstHuman(meta, meta.defaultHuman);
            }
        }
        if (settings.team != old.team) {
            (*m_teams)[player] = settings.team;
            alignAlliances(map, *m_teams, count, player, old.team);
        }
        m_change.players = true;
        return true;
    }

    bool Stroke::setReveal(std::uint8_t player, sim::TilePos tile, std::int32_t radius) {
        content::OriginalMap& map = m_data->map;
        if (player >= m_data->meta.locations.size() || radius < 1 || radius > kMaxRevealRadius ||
            !map.terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const auto here = [&](const content::MissionClearUp& clearUp) {
            return !clearUp.all && clearUp.hand == player && clearUp.at == tile;
        };
        const auto found = std::ranges::find_if(map.clearUps, here);
        if (found != map.clearUps.end() && found->radius == radius &&
            std::ranges::count_if(map.clearUps, here) == 1) {
            return true;
        }
        recordEntities();
        std::erase_if(map.clearUps, here);
        map.clearUps.push_back({.hand = player, .all = false, .at = tile, .radius = radius});
        return true;
    }

    bool Stroke::removeReveal(std::uint8_t player, sim::TilePos tile) {
        content::OriginalMap& map = m_data->map;
        const auto here = [&](const content::MissionClearUp& clearUp) {
            return !clearUp.all && clearUp.hand == player && clearUp.at == tile;
        };
        if (std::ranges::none_of(map.clearUps, here)) {
            return false;
        }
        recordEntities();
        std::erase_if(map.clearUps, here);
        return true;
    }

    bool Stroke::setRevealAll(std::uint8_t player, bool all) {
        content::OriginalMap& map = m_data->map;
        if (player >= m_data->meta.locations.size()) {
            return false;
        }
        const auto whole = [player](const content::MissionClearUp& clearUp) {
            return clearUp.all && clearUp.hand == player;
        };
        if (std::ranges::any_of(map.clearUps, whole) == all) {
            return true;
        }
        recordEntities();
        if (all) {
            map.clearUps.push_back({.hand = player, .all = true, .at = {}, .radius = 0});
        } else {
            std::erase_if(map.clearUps, whole);
        }
        return true;
    }

    bool Stroke::setDefaultHuman(std::uint8_t player) {
        content::MapMeta& meta = m_data->meta;
        if (player >= meta.locations.size() || !meta.locations[player].human) {
            return false;
        }
        if (meta.defaultHuman != player) {
            recordEntities();
            meta.defaultHuman = player;
            m_change.players = true;
        }
        return true;
    }

}
