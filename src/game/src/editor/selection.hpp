#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"
#include "map_tool.hpp"

#include <kr/content/map_document.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/army_panel.hpp>
#include <kr/ui/house_panel.hpp>
#include <kr/ui/number_field.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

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

    // The page of the selected house, unit, warrior group or shoal, in the match's own panel for it, with the
    // controls that edit what the map keeps. One click, or one held button, is one undo step, which stays
    // open while a button is held: the editor calls endEdit() before anything else writes or reads the
    // history. While the flag point button is down the page has a tool: a left click on the map sets the
    // barracks' point. With a citizen, group or animal selected it otherwise has one for the right button,
    // which moves them to the pressed tile, one undo step a move; held, it chooses the facing.
    class SelectionPage final : public TablessPage {
    public:
        // `tree`, `texts` and `wares` are borrowed and must outlive the page.
        SelectionPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const data::WareTable& wares);

        // A left click on `tile` while no tool works: opens the page for what is there and makes its owner
        // the active player (an animal has none), or closes the page on empty ground.
        void select(EditorSession& session, sim::TilePos tile);
        [[nodiscard]] bool isOpen() const noexcept override { return m_target.has_value(); }
        void close() noexcept override {
            m_target.reset();
            m_flagOn = false;
        }
        [[nodiscard]] MapTool* tool() noexcept override {
            if (m_flagOn) {
                return &m_flagTool;
            }
            return m_target && m_target->kind != SelectionTarget::Kind::House ? &m_moveTool : nullptr;
        }
        bool escape() override { return std::exchange(m_flagOn, false); }
        // Closes the undo step of a held button; nothing when there is none.
        void endEdit(EditorSession& session);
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

        // Where the flag point of the selected barracks is shown on the map: its house in `world`, or null
        // when anything else or nothing is selected.
        [[nodiscard]] const sim::House* flaggedHouse(const sim::World& world) const;

    private:
        class FlagTool final : public MapTool {
        public:
            explicit FlagTool(SelectionPage& page) noexcept : m_page(&page) {}
            [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
            void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
            void drag(EditorSession&, sim::TilePos, std::int32_t) override {}
            void release(EditorSession&) override {}
            void rightClick() override { m_page->m_flagOn = false; }

        private:
            SelectionPage* m_page;
        };

        class MoveTool final : public MapTool {
        public:
            explicit MoveTool(SelectionPage& page) noexcept : m_page(&page) {}
            [[nodiscard]] bool usesLeftButton() const noexcept override { return false; }
            void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
            void drag(EditorSession&, sim::TilePos, std::int32_t) override {}
            void release(EditorSession& session) override;
            // Animals only move.
            [[nodiscard]] bool choosesDirection() const noexcept override { return m_turns; }
            void aim(std::optional<sim::Direction> direction) override { m_aim = direction; }
            void cursorMarks(const EditorSession& session, sim::TilePos tile, bool stroking,
                             std::vector<CursorMark>& out) const override;
            void cursorSprites(const EditorSession& session, sim::TilePos tile, bool stroking,
                               render::WorldSpriteLayer& sprites) const override;

        private:
            SelectionPage* m_page;
            sim::TilePos m_to;         // where the leader or unit goes
            sim::Direction m_facing{}; // as it was at the press
            std::optional<sim::Direction> m_aim;
            bool m_turns = false;
            bool m_moving = false; // the right button's press found something to move
        };

        // The controls a click or a held button works.
        void click(const ui::UiClick& click, EditorSession& session);
        void stepValues(const ui::UiUpdate& update, const platform::Input& input, EditorSession& session);
        // Writes into the open step of the held button, which it opens first.
        template <typename Write> void write(EditorSession& session, const Write& write);
        // `change` edits a copy of the selected house, unit or group, which then takes its place.
        template <typename Change> void changeHouse(EditorSession& session, const Change& change);
        template <typename Change> void changeUnit(EditorSession& session, const Change& change);
        void reshape(EditorSession& session, int turns, int columns, int count);
        // Fills the editor's controls into the model of the selected house.
        void addHouseControls(ui::HousePanelModel& model, const sim::World& world,
                              const content::MissionHouse& house);

        // The same for the selected citizen, group member or animal.
        void addUnitControls(ui::GroupPanelModel& model, const EditorSession& session, const sim::Unit& unit);

        // A ware row of the shown house: which of the document's counts its buttons change.
        struct StockRow {
            std::uint8_t ware = 0;
            bool output = false;
        };

        ui::UiTree* m_tree;
        const data::LocalizedTexts* m_texts;
        const data::WareTable* m_wares;
        ui::HousePanel m_house;
        ui::ArmyPanel m_army;
        std::optional<SelectionTarget> m_target;
        std::optional<sim::TilePos> m_centre;
        std::int64_t m_nowNs = 0;
        FlagTool m_flagTool{*this};
        MoveTool m_moveTool{*this};
        bool m_flagOn = false;
        bool m_editing = false; // a stroke of this page is open
        // The chosen cell of a store or barracks: a ware id, or none chosen yet; kRecruitCell is the
        // recruits'.
        static constexpr int kNoCell = -2;
        static constexpr int kRecruitCell = -1;
        int m_cell = kNoCell;
        std::vector<StockRow> m_rows; // by the model's line; captions hold a row too
        std::optional<ui::NumberField> m_health;
        std::vector<ui::NumberField> m_lineFields;
        std::optional<ui::NumberField> m_pickField;
        std::optional<ui::NumberField> m_condition;
        std::optional<ui::NumberField> m_amount;
    };
}
