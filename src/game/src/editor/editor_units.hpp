#pragma once

#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // The people of the editor's unit grids, as unit type ids in the order they stand in: the citizens of
    // the school, the warriors of the barracks and those of the town hall.
    struct EditorUnitGroups {
        std::vector<std::uint8_t> citizens;
        std::vector<std::uint8_t> barracks;
        std::vector<std::uint8_t> townHall;
    };

    // Keys that name no unit of `units` are left out.
    [[nodiscard]] inline EditorUnitGroups editorUnitGroups(const data::UnitTypeTable& units,
                                                           const data::HouseTypeTable& houses) {
        EditorUnitGroups groups;
        const auto add = [&units](std::vector<std::uint8_t>& group, std::string_view key) {
            const auto found = std::ranges::find(units.types, key, &data::UnitTypeDefinition::key);
            if (found != units.types.end()) {
                group.push_back(static_cast<std::uint8_t>(found->id));
            }
        };
        for (const data::HouseTypeDefinition& house : houses.types) {
            for (const std::string& key : house.trains) {
                add(groups.citizens, key);
            }
            for (const std::string& key : house.equips) {
                add(groups.barracks, key);
            }
        }
        // The town hall's hires are not in the house data.
        constexpr std::array<std::string_view, 5> kTownHall{"rebel", "rogue", "vagabond", "barbarian",
                                                            "warrior"};
        for (const std::string_view key : kTownHall) {
            add(groups.townHall, key);
        }
        return groups;
    }

    // The GUI.rxx picture of the button of a citizen or warrior type id.
    [[nodiscard]] constexpr std::int32_t editorUnitPicture(std::uint8_t type) noexcept {
        constexpr std::uint8_t kFirstWarrior = 14;
        constexpr std::uint8_t kLastOfFirstRun = 23; // the barbarian; later warriors' pictures lie apart
        if (type < kFirstWarrior) {
            return 141 + type;
        }
        return type <= kLastOfFirstRun ? 47 + type : 55 + type;
    }

}
