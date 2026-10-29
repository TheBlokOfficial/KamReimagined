#pragma once

#include <kr/data/color.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/house_panel.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // The bridge between the house page and the world (combat-ui-hp-owner.md 2-3). Presentation only.

    // What the page shows for `house`, or nothing when it is not alive. The name is the text whose id is the
    // type's KaM script id (text.eng.libx 0 Sawmill .. 29 Marketplace); the bar is the health left of the
    // type's maximum (UnitDefinitions::houseMaxHealth), captioned "cur/max". `localHand` and `texts` name the
    // owner; `teamColor` is the owner's flag colour.
    [[nodiscard]] std::optional<ui::HousePanelModel>
    housePanelModel(const sim::World& world, sim::EntityId<sim::House> house, std::uint8_t localHand,
                    const data::LocalizedTexts& texts, std::optional<data::Rgb8> teamColor);

}
