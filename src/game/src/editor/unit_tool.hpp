#pragma once

#include "map_tool.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/sim/unit.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // A unit the Units page offers.
    struct UnitField {
        enum class Group : std::uint8_t { Citizens, Barracks, TownHall, Animals };

        sim::UnitType type{};
        data::UnitKind kind = data::UnitKind::Citizen;
        Group group = Group::Citizens;
        bool shoal = false;         // carries a number of fish
        std::int32_t icon = 0;      // GUI.rxx sprite
        std::uint32_t nameText = 0; // the unit's name
    };

    // The units of the page: citizens in the school's order, the barracks' warriors, the other warriors,
    // which the town hall trains, and the animals.
    [[nodiscard]] std::vector<UnitField> editorUnitFields(const content::SimData& sim);
    // Draws `units` as ghosts over everything on the map: where a press would put them, standing on the
    // heights of `terrain`.
    void addUnitGhosts(std::span<const StandingUnit> units, const sim::World& world,
                       const sim::TerrainView& terrain, const data::UnitDatFile& unitDat,
                       render::WorldSpriteLayer& sprites);
    // The text of the name of the animal `type`; animals have no name among the units' names.
    [[nodiscard]] std::uint32_t animalNameText(const data::UnitTypeTable& table, sim::UnitType type);

    // What the Units page puts on the map for the active player. The left button places the chosen unit:
    // citizens and animals along a drag, a warrior group once a press; while erasing it takes units away
    // along the drag. A right click turns a warrior group before it is placed and lets go of any other
    // choice.
    class UnitTool final : public MapTool {
    public:
        // `unitDat` must outlive the tool.
        explicit UnitTool(const data::UnitDatFile& unitDat) noexcept : m_unitDat(&unitDat) {}

        [[nodiscard]] const std::optional<UnitField>& unit() const noexcept { return m_unit; }
        [[nodiscard]] bool erasing() const noexcept { return m_erase; }
        [[nodiscard]] bool warrior() const noexcept {
            return m_unit && m_unit->kind == data::UnitKind::Warrior;
        }
        void choose(const UnitField& unit) noexcept {
            m_unit = unit;
            m_erase = false;
        }
        void chooseErase() noexcept {
            m_unit.reset();
            m_erase = true;
        }
        void letGo() noexcept {
            m_unit.reset();
            m_erase = false;
        }

        // The members and columns of the next group, and the fish of the next shoal. The setters cut to the
        // range a map takes.
        [[nodiscard]] std::int32_t count() const noexcept { return m_count; }
        [[nodiscard]] std::int32_t columns() const noexcept { return m_columns; }
        [[nodiscard]] std::int32_t fish() const noexcept { return m_fish; }
        void setCount(std::int32_t count) noexcept;
        void setColumns(std::int32_t columns) noexcept;
        void setFish(std::int32_t fish) noexcept;
        void setDirection(sim::Direction direction) noexcept { m_direction = direction; }
        // Whether the next right click turns the group anticlockwise.
        void setTurnBack(bool back) noexcept { m_turnBack = back; }

        [[nodiscard]] bool usesLeftButton() const noexcept override { return m_erase || m_unit.has_value(); }
        [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
        void rightClick() override;
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_last.reset(); }
        void release(EditorSession&) override {}
        void cursorMarks(const EditorSession& session, sim::TilePos tile, bool stroking,
                         std::vector<CursorMark>& out) const override;
        void cursorSprites(const EditorSession& session, sim::TilePos tile, bool stroking,
                           render::WorldSpriteLayer& sprites) const override;

    private:
        const data::UnitDatFile* m_unitDat;
        std::optional<UnitField> m_unit;
        bool m_erase = false;
        std::int32_t m_count = 1;
        std::int32_t m_columns = 1;
        std::int32_t m_fish = 10;
        sim::Direction m_direction = sim::Direction::S;
        bool m_turnBack = false;
        bool m_strokeErases = false;
        std::optional<sim::TilePos> m_last;
        bool m_groupTried = false;
    };

}
