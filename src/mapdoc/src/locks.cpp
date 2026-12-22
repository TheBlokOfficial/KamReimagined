#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/locks.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace kr::mapdoc {

    sim::HouseLock houseLock(const content::MapDocument& document, std::uint8_t player,
                             std::uint8_t type) noexcept {
        sim::HouseLock mode = sim::HouseLock::Default;
        for (const content::MissionHouseLock& lock : document.map.houseLocks) {
            if (lock.hand == player && (lock.all || lock.type == type)) {
                mode = lock.all ? sim::HouseLock::Granted : lock.mode;
            }
        }
        return mode;
    }

    bool unitLocked(const content::MapDocument& document, std::uint8_t player, std::uint8_t type) noexcept {
        return std::ranges::any_of(document.map.unitLocks, [&](const content::MissionUnitLock& lock) {
            return lock.hand == player && lock.type == type && !lock.townHall;
        });
    }

    bool tradeLocked(const content::MapDocument& document, std::uint8_t player, std::uint8_t ware) noexcept {
        return std::ranges::find(document.map.tradeLocks,
                                 content::MissionTradeLock{.hand = player, .ware = ware}) !=
               document.map.tradeLocks.end();
    }

    bool Stroke::setHouseLock(std::uint8_t player, std::uint8_t type, sim::HouseLock mode) {
        const std::size_t types = m_rules->sim.houseTypes.types.size();
        if (player >= m_data->meta.locations.size() || type >= types || mode > sim::HouseLock::Granted) {
            return false;
        }
        if (houseLock(*m_data, player, type) == mode) {
            return true;
        }
        // One entry per type that is not Default takes the place of the player's entries, so a release of all
        // houses does not override the new mode.
        std::vector<content::MissionHouseLock> own;
        for (std::size_t other = 0; other < types; ++other) {
            const auto id = static_cast<std::uint8_t>(other);
            const sim::HouseLock kept = id == type ? mode : houseLock(*m_data, player, id);
            if (kept != sim::HouseLock::Default) {
                own.push_back({.hand = player, .type = id, .mode = kept});
            }
        }
        recordEntities();
        std::vector<content::MissionHouseLock>& locks = m_data->map.houseLocks;
        std::erase_if(locks, [player](const content::MissionHouseLock& lock) { return lock.hand == player; });
        locks.insert(locks.end(), own.begin(), own.end());
        m_change.players = true;
        return true;
    }

    bool Stroke::setUnitLock(std::uint8_t player, std::uint8_t type, bool locked) {
        const std::vector<data::UnitTypeDefinition>& types = m_rules->sim.unitDefinitions.types.types;
        if (player >= m_data->meta.locations.size() || type >= types.size() ||
            types[type].kind == data::UnitKind::Animal) {
            return false;
        }
        const auto theirs = [&](const content::MissionUnitLock& lock) {
            return lock.hand == player && lock.type == type;
        };
        std::vector<content::MissionUnitLock>& locks = m_data->map.unitLocks;
        const bool unchanged =
            locked ? unitLocked(*m_data, player, type) : std::ranges::none_of(locks, theirs);
        if (unchanged) {
            return true;
        }
        recordEntities();
        if (locked) {
            locks.push_back({.hand = player, .type = type});
        } else {
            std::erase_if(locks, theirs);
        }
        m_change.players = true;
        return true;
    }

    bool Stroke::setTradeLock(std::uint8_t player, std::uint8_t ware, bool locked) {
        if (player >= m_data->meta.locations.size() || ware >= sim::kWareCount) {
            return false;
        }
        if (tradeLocked(*m_data, player, ware) == locked) {
            return true;
        }
        recordEntities();
        const content::MissionTradeLock entry{.hand = player, .ware = ware};
        if (locked) {
            m_data->map.tradeLocks.push_back(entry);
        } else {
            std::erase(m_data->map.tradeLocks, entry);
        }
        m_change.players = true;
        return true;
    }

}
