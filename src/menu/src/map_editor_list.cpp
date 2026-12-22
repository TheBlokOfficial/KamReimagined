#include <kr/menu/lobby_setup.hpp>
#include <kr/menu/map_editor_list.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>

namespace kr::menu {

    int editorHumanLocations(const content::MapEntry& map) {
        return static_cast<int>(std::ranges::count_if(
            map.locations.locations, [](const content::LocationInfo& info) { return info.canBeHuman; }));
    }

    bool passesEditorFilter(const content::MapEntry& map, const MapEditorFilter& filter) {
        if (filter.mode >= 0 && map.fightMode != (filter.mode == 1)) {
            return false;
        }
        if ((filter.tag == 0 && !map.texts.special) || (filter.tag == 1 && !map.texts.coop)) {
            return false;
        }
        if (filter.players && editorHumanLocations(map) != *filter.players) {
            return false;
        }
        constexpr std::array<std::string_view, 6> kClasses{"XS", "S", "M", "L", "XL", "XXL"};
        const std::string size = content::mapSizeText(map.sizeX, map.sizeY);
        const auto found = std::ranges::find(kClasses, size);
        return found == kClasses.end() || filter.sizes[static_cast<std::size_t>(found - kClasses.begin())];
    }

    void sortEditorMaps(std::vector<int>& order, std::span<const content::MapEntry> maps,
                        const std::vector<bool>& favourite, int column, bool reversed) {
        const auto less = [&](int a, int b) {
            const content::MapEntry& left = maps[static_cast<std::size_t>(a)];
            const content::MapEntry& right = maps[static_cast<std::size_t>(b)];
            const bool leftFavourite = favourite[static_cast<std::size_t>(a)];
            const bool rightFavourite = favourite[static_cast<std::size_t>(b)];
            switch (column) {
            case kEditorColumnFavourite:
                return leftFavourite && !rightFavourite;
            case kEditorColumnType:
                return !left.fightMode && right.fightMode;
            case kEditorColumnHumans:
                return editorHumanLocations(left) < editorHumanLocations(right);
            case kEditorColumnLocations:
                return left.locCount < right.locCount;
            case kEditorColumnSize:
                return static_cast<std::int64_t>(left.sizeX) * left.sizeY <
                       static_cast<std::int64_t>(right.sizeX) * right.sizeY;
            default:
                return naturalLess(left.name, right.name);
            }
        };
        std::ranges::stable_sort(order, [&](int a, int b) {
            if (column != kEditorColumnFavourite) {
                const bool leftFavourite = favourite[static_cast<std::size_t>(a)];
                if (leftFavourite != favourite[static_cast<std::size_t>(b)]) {
                    return leftFavourite;
                }
            }
            return reversed ? less(b, a) : less(a, b);
        });
    }

    int typedMapSide(std::string_view text) {
        int side = 0;
        for (const char digit : text) {
            side = std::min(side * 10 + (digit - '0'), kMaxMapSide);
        }
        return side;
    }

    int clampMapSide(int side) {
        return std::clamp(side, kMinMapSide, kMaxMapSide);
    }

    int mapSideRadio(int side) {
        const bool offered = side >= kMinMapSide && side <= kMaxMapSide && side % kMapSideStep == 0;
        return offered ? side / kMapSideStep - 1 : -1;
    }

}
