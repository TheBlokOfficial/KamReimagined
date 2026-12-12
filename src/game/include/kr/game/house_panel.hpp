#pragma once

#include <kr/data/color.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/house_panel.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::game {

    // The bridge between the house page and the world (combat-ui-hp-owner.md 2-3). Presentation only.

    // What the page shows for `house`, or nothing when it is not alive. The name is the text whose id is the
    // type's KaM script id (text.eng.libx 0 Sawmill .. 29 Marketplace); the bar is the health left of the
    // type's maximum (UnitDefinitions::houseMaxHealth), captioned "cur/max". `localHand` and `texts` name the
    // owner; `teamColor` is the owner's flag colour. The rest is the page's wares and worker (economy-house-
    // panel-layout.md): a store gets the 28 stock cells, any other house a "Needs:" and a "Delivers(xN):"
    // section of ware rows, each only when the type has such slots; `wares` gives names and icons.
    // The wares of a site delivered so far, built in or not (economy-g2-build-ui.md H2).
    struct SiteDelivered {
        std::int32_t wood = 0;
        std::int32_t stone = 0;
    };
    [[nodiscard]] SiteDelivered siteDelivered(const sim::House& house, data::HouseBuildCost cost) noexcept;

    // The unit types a house type trains, in the order of its `trains` list (the chooser's order); empty for
    // a house that trains none.
    [[nodiscard]] std::vector<sim::UnitType> schoolUnits(const sim::World& world, std::uint8_t houseType);

    // The warrior types a house type equips, in the order of its `equips` list; empty for a house that
    // equips none.
    [[nodiscard]] std::vector<sim::UnitType> barracksUnits(const sim::World& world, std::uint8_t houseType);

    // A counter's text: the number below 10000, else thousands and 'k'; '-' for none (store and barracks).
    [[nodiscard]] std::string storeCounter(std::uint32_t count);

    // A house that is not Done (Fenced, Wood, Stone) gets the site page only (`model.site`), with no lines,
    // store cells or ware rows. A complete school of `localHand` gets the chooser (`model.school`) showing
    // `chosen`, by default the hand's choice with its queued commands (pendingUnitChoice); a complete
    // barracks of `localHand` gets the arms grid and the chooser (`model.barracks`) showing `barracksChosen`,
    // by default likewise the hand's barracks choice. `queue` is the command queue the page folds in
    // (pending_view.hpp): the world's queue plus the commands not yet in it.
    [[nodiscard]] std::optional<ui::HousePanelModel>
    housePanelModel(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                    sim::EntityId<sim::House> house, std::uint8_t localHand,
                    const data::LocalizedTexts& texts, std::optional<data::Rgb8> teamColor,
                    const data::WareTable& wares, std::optional<sim::UnitType> chosen = std::nullopt,
                    std::optional<sim::UnitType> barracksChosen = std::nullopt);

}
