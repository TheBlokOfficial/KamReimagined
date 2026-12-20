#include <kr/menu/lobby_setup.hpp>

#include <algorithm>
#include <cstdint>
#include <ranges>

namespace kr::menu {

    namespace {

        bool isDigit(char c) {
            return c >= '0' && c <= '9';
        }

        char lowerAscii(char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        }

        // The digits of a run without its leading zeros.
        std::string_view significant(std::string_view digits) {
            const std::size_t first = digits.find_first_not_of('0');
            return first == std::string_view::npos ? std::string_view() : digits.substr(first);
        }

    }

    bool mapMatchesType(const content::MapEntry& entry, int type) {
        const content::MapTextInfo& texts = entry.texts;
        switch (static_cast<LobbyMapType>(type)) {
        case LobbyMapType::Building:
            return !entry.fightMode && !texts.coop && !texts.special;
        case LobbyMapType::Fighting:
            return entry.fightMode && !texts.coop && !texts.special;
        case LobbyMapType::Coop:
            return texts.coop;
        case LobbyMapType::Special:
            return texts.special;
        case LobbyMapType::Random:
        case LobbyMapType::Saved:
            break;
        }
        return false;
    }

    LobbyMapChoice lobbyMapChoice(std::span<const content::MapEntry> maps, std::string_view name,
                                  int currentType) {
        const auto found =
            name.empty() ? maps.end() : std::ranges::find(maps, name, &content::MapEntry::name);
        if (found == maps.end()) {
            return {.mapType = currentType, .mapIndex = -1};
        }
        int type = currentType;
        if (!mapMatchesType(*found, type)) {
            for (int candidate = 0; candidate < kLobbyMapTypeCount; ++candidate) {
                if (mapMatchesType(*found, candidate)) {
                    type = candidate;
                    break;
                }
            }
        }
        return {.mapType = type, .mapIndex = static_cast<int>(found - maps.begin())};
    }

    std::string lobbySpeedText(int step) {
        const int tenths = 10 + std::clamp(step, 0, kLobbySpeedSteps);
        return "x" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    }

    bool canStartMatch(const LobbyPlayers& players, const content::MapEntry* map) {
        if (map == nullptr) {
            return false;
        }
        if (!players.saveName.empty()) {
            const auto isHuman = [](const LobbySlot& slot) { return slot.kind == LobbySlotKind::Human; };
            auto humans = players.slots | std::views::filter(isHuman);
            return !humans.empty() && std::ranges::all_of(humans, [](const LobbySlot& slot) {
                return slot.ready && slot.hasMap && slot.location > 0;
            }) && std::ranges::all_of(players.requiredSavedHands, [&](int hand) {
                return std::ranges::find(humans, hand, &LobbySlot::location) != humans.end();
            });
        }
        bool anyPlayer = false;
        for (const LobbySlot& slot : players.slots) {
            if (slot.kind == LobbySlotKind::Human && !(slot.ready && slot.hasMap)) {
                return false;
            }
            anyPlayer = anyPlayer ||
                        ((slot.kind == LobbySlotKind::Human && !slot.spectator) ||
                         slot.kind == LobbySlotKind::ClassicAi || slot.kind == LobbySlotKind::AdvancedAi);
        }
        if (anyPlayer) {
            return true;
        }
        return std::ranges::any_of(map->locations.locations, [](const content::LocationInfo& location) {
            return !location.canBeHuman && (location.canBeClassicAI || location.canBeAdvancedAI);
        });
    }

    int humanLocationCount(const content::MapEntry& entry) {
        int count = 0;
        for (const content::LocationInfo& location : entry.locations.locations) {
            count += location.canBeHuman ? 1 : 0;
        }
        return std::min(count, kLobbyMaxHumans);
    }

    bool naturalLess(std::string_view a, std::string_view b) {
        std::size_t i = 0;
        std::size_t j = 0;
        while (i < a.size() && j < b.size()) {
            if (isDigit(a[i]) && isDigit(b[j])) {
                const std::size_t startA = i;
                const std::size_t startB = j;
                while (i < a.size() && isDigit(a[i])) {
                    ++i;
                }
                while (j < b.size() && isDigit(b[j])) {
                    ++j;
                }
                const std::string_view numberA = significant(a.substr(startA, i - startA));
                const std::string_view numberB = significant(b.substr(startB, j - startB));
                if (numberA.size() != numberB.size()) {
                    return numberA.size() < numberB.size();
                }
                if (numberA != numberB) {
                    return numberA < numberB;
                }
                continue;
            }
            const char left = lowerAscii(a[i]);
            const char right = lowerAscii(b[j]);
            if (left != right) {
                return left < right;
            }
            ++i;
            ++j;
        }
        if (i != a.size() || j != b.size()) {
            return i == a.size();
        }
        return a < b;
    }

    std::vector<int> lobbyMapOrder(std::span<const content::MapEntry> maps, int type, int column,
                                   bool descending) {
        std::vector<int> order;
        for (std::size_t i = 0; i < maps.size(); ++i) {
            if (mapMatchesType(maps[i], type)) {
                order.push_back(static_cast<int>(i));
            }
        }
        const auto entry = [&maps](int index) -> const content::MapEntry& {
            return maps[static_cast<std::size_t>(index)];
        };
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return naturalLess(entry(a).name, entry(b).name); });
        const auto value = [&](int index) -> std::int64_t {
            const content::MapEntry& map = entry(index);
            switch (static_cast<LobbySortColumn>(column)) {
            case LobbySortColumn::Humans:
                return humanLocationCount(map);
            case LobbySortColumn::Size:
                return static_cast<std::int64_t>(map.sizeX) * map.sizeY;
            default:
                return 0;
            }
        };
        const bool byName = column != static_cast<int>(LobbySortColumn::Humans) &&
                            column != static_cast<int>(LobbySortColumn::Size);
        if (byName) {
            if (descending) {
                std::reverse(order.begin(), order.end());
            }
        } else {
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
                return descending ? value(a) > value(b) : value(a) < value(b);
            });
        }
        return order;
    }

}
