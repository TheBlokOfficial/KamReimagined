#include <kr/content/map_catalog.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/menu/map_editor_page.hpp>
#include <kr/menu/single_map_page.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

using kr::content::MapCatalog;
using kr::data::MenuMemory;
using kr::menu::MapEditorAction;
using kr::menu::MapEditorPage;
using kr::menu::SingleMapAction;
using kr::menu::SingleMapPage;

namespace {

    namespace fs = std::filesystem;

    // The header of the .map and a .dat are all a catalogue reads: "alpha" is a small building map, "beta"
    // a medium one, "gamma" a fight map.
    MapCatalog testMaps() {
        const fs::path root = fs::temp_directory_path() / "kr_map_selection_test";
        fs::remove_all(root);
        const auto add = [&](const std::string& name, std::int32_t side, const std::string& extra) {
            fs::create_directories(root / name);
            std::ofstream(root / name / (name + ".dat"))
                << "!SET_MAX_PLAYER 2\n!SET_HUMAN_PLAYER 0\n" + extra;
            std::ofstream map(root / name / (name + ".map"), std::ios::binary);
            map.write(reinterpret_cast<const char*>(&side), sizeof side);
            map.write(reinterpret_cast<const char*>(&side), sizeof side);
        };
        add("alpha", 64, "");
        add("beta", 128, "");
        add("gamma", 128, "!SET_TACTIC\n");
        return MapCatalog::scan(root, {});
    }

    struct Fixture {
        kr::data::LocalizedTexts texts;
        kr::ui::UiTree tree{kr::ui::UiAssets{}};
        kr::core::Logger log{kr::core::LogLevel::Error, {}};
        kr::ui::ControlId root = tree.addPanel({0, 0, 1024, 768}, kr::ui::kNoControl);

        SingleMapPage single(const MapCatalog& maps, const MenuMemory& memory) {
            return {tree,  root, texts, maps, kr::content::ImportData{}, kr::content::MapPreviewRules{},
                    memory};
        }

        MapEditorPage editor(const MapCatalog& maps, const MenuMemory& memory) {
            return {tree,
                    root,
                    texts,
                    maps,
                    MapCatalog{},
                    kr::content::ImportData{},
                    kr::content::MapPreviewRules{},
                    memory,
                    log};
        }

        std::string editorSelection(const MapEditorPage& page) {
            const kr::ui::ColumnListState& list = tree.columnList(page.list());
            return list.selectedRow() < 0
                       ? std::string{}
                       : list.rows()[static_cast<std::size_t>(list.selectedRow())].cells[2];
        }

        MapEditorAction activate(MapEditorPage& page) {
            kr::ui::UiUpdate update;
            update.activations.push_back({page.list(), tree.columnList(page.list()).selectedKey()});
            return page.update(tree, kr::platform::Input{}, update);
        }

        // The checkbox of a size class, found by its caption.
        void toggleSize(MapEditorPage& page, const std::string& caption) {
            for (kr::ui::ControlId id = 0; id < page.list(); ++id) {
                if (tree.control(id).text == caption) {
                    tree.control(id).value = tree.control(id).value == 0 ? 1 : 0;
                }
            }
            (void)page.update(tree, kr::platform::Input{}, kr::ui::UiUpdate{});
        }
    };

}

TEST_CASE("Map pages with nothing remembered, or a map that is gone, select the first one",
          "[menu][selection]") {
    const MapCatalog maps = testMaps();
    for (const std::string remembered : {"", "removed"}) {
        MenuMemory memory;
        memory.mapPerRadio[0] = remembered;
        memory.editorMaps[0] = remembered;
        Fixture f;

        SingleMapPage single = f.single(maps, memory);
        CHECK(single.selectedMapPath().stem() == "alpha");
        CHECK(single.selectedHand().has_value());
        CHECK(single.memory().mapPerRadio[0] == remembered);

        MapEditorPage editor = f.editor(maps, memory);
        CHECK(f.editorSelection(editor) == "alpha");
        MenuMemory stored;
        editor.store(stored);
        CHECK(stored.editorMaps[0] == remembered);
        CHECK(f.activate(editor) == MapEditorAction::Load);
        CHECK(editor.source(MapEditorAction::Load).mapPath.stem() == "alpha");
    }
}

TEST_CASE("A filter that hides the selected map moves the selection and keeps the remembered one",
          "[menu][selection]") {
    const MapCatalog maps = testMaps();
    MenuMemory memory;
    memory.editorMaps[0] = "alpha";
    Fixture f;
    MapEditorPage editor = f.editor(maps, memory);

    f.toggleSize(editor, "S");
    CHECK(f.editorSelection(editor) == "beta");
    f.toggleSize(editor, "S");
    CHECK(f.editorSelection(editor) == "beta"); // still listed, so it stays
    MenuMemory stored;
    editor.store(stored);
    CHECK(stored.editorMaps[0] == "alpha");
}

TEST_CASE("A map type without the selected map selects its own", "[menu][selection]") {
    const MapCatalog maps = testMaps();
    MenuMemory memory;
    memory.mapPerRadio[0] = "beta";
    Fixture f;
    SingleMapPage page = f.single(maps, memory);
    CHECK(page.selectedMapPath().stem() == "beta");

    // The fight map filter; the radio is the page's first control.
    const kr::ui::ControlId radio = f.root + 3;
    f.tree.setRadioSelected(radio, 2);
    kr::ui::UiUpdate update;
    update.radioChanges.push_back({radio, 2});
    (void)page.update(f.tree, update);
    CHECK(page.selectedMapPath().stem() == "gamma");
    CHECK(page.memory().mapPerRadio[2].empty());
    CHECK(page.memory().mapPerRadio[0] == "beta");
}

TEST_CASE("Map pages with an empty list select nothing and start nothing", "[menu][selection]") {
    Fixture f;
    SingleMapPage single = f.single(MapCatalog{}, MenuMemory{});
    CHECK(single.selectedMapPath().empty());
    kr::ui::UiUpdate update;
    update.activations.push_back({single.list(), kr::ui::kNoListKey});
    CHECK(single.update(f.tree, update) == SingleMapAction::None);

    MapEditorPage editor = f.editor(MapCatalog{}, MenuMemory{});
    CHECK(f.editorSelection(editor).empty());
    CHECK(f.activate(editor) == MapEditorAction::None);
}
