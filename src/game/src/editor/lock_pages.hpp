#pragma once

#include "editor_units.hpp"
#include "map_tool.hpp"
#include "picture_field.hpp"

#include <kr/data/build_menu.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // The game data the lock grids are built from. Read only while the pages are made.
    struct LockData {
        const data::HouseTypeTable& houses;
        const data::BuildMenu& buildMenu;
        const data::UnitTypeTable& units;
        const data::WareTable& wares;
    };

    enum class LockKind : std::uint8_t { Houses, Units, Trade };

    // The three grids of what the map locks for the active player: houses, units and trade. A click writes
    // the document, one undo step; the marks are read from the document.
    class LockPages {
    public:
        // Adds the hidden grids under `parent`, at its top left corner.
        LockPages(ui::UiTree& tree, const LockData& data, const data::LocalizedTexts& texts,
                  ui::ControlId parent);

        // Shows the grid of `kind`; none hides all.
        void show(ui::UiTree& tree, std::optional<LockKind> kind) const;
        void handle(const ui::UiUpdate& update, EditorSession& session) const;
        void refresh(ui::UiTree& tree, const EditorSession& session) const;

    private:
        struct Item {
            LockKind kind = LockKind::Houses;
            PictureField field;
            std::uint8_t id = 0; // house type, unit type or ware
            std::string name;
        };

        std::array<ui::ControlId, 3> m_bodies{}; // in LockKind's order
        std::vector<Item> m_items;

        std::string m_locked;
        std::string m_fromStart;
        std::string m_afterRequired;
        std::string m_allowed;
    };

}
