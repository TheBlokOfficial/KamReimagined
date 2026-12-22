#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/content/map_document.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/army_panel.hpp>
#include <kr/ui/house_panel.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace kr::game {

    // What is selected, as its place in the document. It holds no id and no index, which undo, redo and
    // erasing shift: a house is its type and position, a citizen or animal its type and tile, a warrior
    // group the type and tile of its leader.
    struct SelectionTarget {
        enum class Kind : std::uint8_t { House, Unit, Group };
        Kind kind = Kind::House;
        std::uint8_t type = 0; // a house type, or the unit type of the citizen, animal or leader
        sim::TilePos tile;

        friend bool operator==(const SelectionTarget&, const SelectionTarget&) = default;
    };

    // The house whose plan covers `tile`, or else the citizen, animal or warrior group (by any member)
    // standing there; none on empty ground.
    [[nodiscard]] std::optional<SelectionTarget>
    selectionAt(const content::MapDocument& document, const data::HouseTypeTable& houses, sim::TilePos tile);
    // Where `target` is now, as an index into the document's houses, units or groups by its kind; none when
    // the document no longer holds it.
    [[nodiscard]] std::optional<std::size_t> resolveSelection(const content::MapDocument& document,
                                                              const SelectionTarget& target);

    // The page of the selected house, unit or warrior group, in the match's own panel for it. It shows the
    // values the map keeps and changes none.
    class SelectionPage final : public TablessPage {
    public:
        // `texts` and `wares` are borrowed and must outlive the page.
        SelectionPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const data::WareTable& wares);

        // A left click on `tile` while no tool works: opens the page for what is there and makes its owner
        // the active player (an animal has none), or closes the page on empty ground.
        void select(EditorSession& session, sim::TilePos tile);
        [[nodiscard]] bool isOpen() const noexcept override { return m_target.has_value(); }
        void close() noexcept override { m_target.reset(); }
        // Closes the page when the document no longer holds what is selected.
        void follow(const content::MapDocument& document);

        // The panels carry their own name line, which stands where the other pages have their title.
        [[nodiscard]] int contentStep() const noexcept override;
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        // The time the owner's flag waves by.
        void animate(std::int64_t nowNs) noexcept { m_nowNs = nowNs; }

        // The tile to centre the camera on after a click on the selected thing's picture; once per click.
        [[nodiscard]] std::optional<sim::TilePos> takeCentre() noexcept {
            return std::exchange(m_centre, std::nullopt);
        }
        // The flag of the selected group, drawn highlighted on the map; selects nothing for anything else.
        // `playerColors` are those the team colours were uploaded from.
        [[nodiscard]] SelectedFlag selectedFlag(const sim::World& world,
                                                std::span<const data::Rgb8> playerColors) const;

    private:
        const data::LocalizedTexts* m_texts;
        const data::WareTable* m_wares;
        ui::HousePanel m_house;
        ui::ArmyPanel m_army;
        std::optional<SelectionTarget> m_target;
        std::optional<sim::TilePos> m_centre;
        std::int64_t m_nowNs = 0;
    };

}
