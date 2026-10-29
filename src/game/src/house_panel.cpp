#include <kr/game/hand_name.hpp>
#include <kr/game/house_panel.hpp>

#include <algorithm>
#include <cstddef>
#include <string>

namespace kr::game {

    std::optional<ui::HousePanelModel>
    housePanelModel(const sim::World& world, sim::EntityId<sim::House> house, std::uint8_t localHand,
                    const data::LocalizedTexts& texts, std::optional<data::Rgb8> teamColor) {
        const sim::House* placed = world.houses().get(house);
        const auto& types = world.houseTypes().types;
        const auto& maxHealth = world.unitDefinitions().houseMaxHealth;
        if (placed == nullptr || !world.houses().isAlive(house) || placed->type >= types.size()) {
            return std::nullopt;
        }
        ui::HousePanelModel model;
        model.name = texts.text(types[placed->type].scriptId);
        model.teamColor = teamColor;
        model.ownerName = handOwnerName(placed->owner, localHand, texts);
        const std::int32_t max = placed->type < maxHealth.size() ? maxHealth[placed->type] : 0;
        const std::int32_t current = std::max(max - placed->damage, 0);
        model.health = max > 0 ? static_cast<float>(current) / static_cast<float>(max) : 0.0F;
        model.healthCaption = std::to_string(current) + "/" + std::to_string(max);
        return model;
    }

}
