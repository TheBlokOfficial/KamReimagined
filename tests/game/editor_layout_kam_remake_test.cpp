// The editor's column has one content box, its width the side pages': on the real fonts and texts every
// control of every page stays inside it, and every caption inside its control, in every language. These run
// only when KR_KAM_REMAKE_DIR points at a KaM Remake installation. The tabs stand at one height for any
// number of players, with the players' squares above them and every page between them and the foot.

#include "../content/game_packs.hpp"
#include "../content/test_logger.hpp"
#include "build_menu.hpp"
#include "editor/menu_page.hpp"
#include "editor/player_selector.hpp"
#include "editor/players_page.hpp"
#include "editor/selection.hpp"
#include "editor/terrain_page.hpp"
#include "editor/town_page.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/place.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/mapdoc/validate.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/text_layout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::ui::ControlKind;
using kr::ui::FontId;

namespace {

    constexpr std::uint32_t kSpeedText = 379; // "Speed", the game's own text
    constexpr int kButtonMargin = 4;          // a caption this close to a button's side looks cut
    constexpr int kWindowHeight = 768;        // the lowest window the layout must fit

    struct Fonts {
        std::array<kr::data::FntxFont, 3> fonts; // outline, grey, metal

        [[nodiscard]] const kr::data::FntxFont& of(FontId id) const {
            REQUIRE((id == FontId::Outline || id == FontId::Grey || id == FontId::Metal));
            return fonts[id == FontId::Outline ? 0 : id == FontId::Grey ? 1 : 2];
        }

        // The size of `text` in `font`, wrapped at `width` when `wrap` is set.
        [[nodiscard]] kr::ui::TextSize size(FontId id, const std::string& text, int width, bool wrap) const {
            kr::ui::TextOptions options;
            options.boxWidth = width;
            options.wrap = wrap;
            const kr::ui::TextLayout layout =
                kr::ui::layoutText(of(id), kr::data::FntxAtlasSet::All, text, options);
            return {layout.width, layout.height};
        }
    };

}

TEST_CASE("The players' squares stay above the editor's tabs and apart", "[game][editor]") {
    for (std::size_t i = 0; i < kr::mapdoc::kMaxMapPlayers; ++i) {
        INFO("square " << i);
        const kr::ui::Box box = kr::game::PlayerSelector::squareBox(i);
        CHECK(box.x >= 0);
        CHECK(box.x + box.width <= kr::game::kPanelWidth);
        CHECK(box.y + box.height < kr::game::kTabsTop);
        for (std::size_t other = 0; other < i; ++other) {
            const kr::ui::Box before = kr::game::PlayerSelector::squareBox(other);
            CHECK((before.y + before.height <= box.y || before.x + before.width <= box.x));
        }
    }
}

TEST_CASE("Every editor page keeps its widgets and captions inside the column in every language",
          "[game][editor][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    // The Houses page is filled from the game data and an open map.
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("game data packs are not built");
    }
    const auto sim = kr::content::loadSimData(KR_GAME_DATA_DIR, packDir);
    REQUIRE(sim.ok());
    const auto import = kr::content::loadImportData(KR_GAME_DATA_DIR, packDir, *sim.data);
    REQUIRE(import.ok());
    kr::mapdoc::EditorDocument document =
        kr::mapdoc::EditorDocument::flat(32, 32, {.sim = *sim.data, .import = *import.data});
    kr::mapdoc::DisplayWorld display(document.data(), *sim.data, kr::content::testing::testLogger());
    kr::game::EditorSession session{.document = document, .display = display, .mapPath = {}, .apply = {}};
    const std::vector<kr::game::BuildHouse> houses = kr::game::buildMenuHouses(*sim.data);
    const std::vector<kr::game::UnitField> units = kr::game::editorUnitFields(*sim.data);

    // One of every house the flat ground takes, to select: an entrance every eight tiles. A pond in a
    // corner holds a shoal.
    const kr::mapdoc::EditRules rules{.sim = *sim.data, .import = *import.data};
    kr::content::MapDocument ground = kr::mapdoc::EditorDocument::flat(64, 64, rules).data();
    for (std::int32_t y = 58; y <= 63; ++y) {
        for (std::int32_t x = 58; x <= 63; ++x) {
            ground.map.terrain.setVertexKind(x, y, kr::sim::TerrainKind::Water);
        }
    }
    kr::mapdoc::EditorDocument village(std::move(ground), rules);
    kr::mapdoc::DisplayWorld villageDisplay(village.data(), *sim.data, kr::content::testing::testLogger());
    std::vector<kr::sim::TilePos> placed;
    for (std::size_t i = 0; i < sim.data->houseTypes.types.size() && i < 49; ++i) {
        const kr::sim::TilePos tile{static_cast<std::int32_t>(6 + i % 7 * 8),
                                    static_cast<std::int32_t>(8 + i / 7 * 8)};
        kr::mapdoc::Stroke& stroke = village.beginStroke();
        if (kr::mapdoc::placeHouse(stroke, villageDisplay.world(), 0, static_cast<std::uint8_t>(i), tile)) {
            placed.push_back(tile);
        }
        villageDisplay.mirror(village.data(), stroke.takeChange());
        villageDisplay.settle();
        village.endStroke();
    }
    REQUIRE(placed.size() > 20);
    // A citizen, a warrior group, a shoal and another animal, to select as well.
    {
        const auto unitType = [&](std::string_view key) {
            const auto& types = sim.data->unitDefinitions.types.types;
            const auto found = std::ranges::find(types, key, &kr::data::UnitTypeDefinition::key);
            REQUIRE(found != types.end());
            return static_cast<kr::sim::UnitType>(found - types.begin());
        };
        kr::mapdoc::Stroke& stroke = village.beginStroke();
        const kr::sim::World& world = villageDisplay.world();
        REQUIRE(kr::mapdoc::placeCitizen(stroke, world, 0, unitType("serf"), {61, 4}));
        REQUIRE(kr::mapdoc::placeGroup(stroke, world, 0, unitType("militia"), {61, 20}, kr::sim::Direction::N,
                                       6, 3));
        REQUIRE(kr::mapdoc::placeAnimal(stroke, world, unitType("fish"), {60, 60}, 10));
        REQUIRE(kr::mapdoc::placeAnimal(stroke, world, unitType("wolf"), {61, 40}));
        villageDisplay.mirror(village.data(), stroke.takeChange());
        villageDisplay.settle();
        village.endStroke();
        placed.insert(placed.end(), {{61, 4}, {61, 20}, {60, 60}, {61, 40}});
    }
    kr::game::EditorSession villageSession{
        .document = village, .display = villageDisplay, .mapPath = {}, .apply = {}};

    const fs::path dataDir = fs::path(dir) / "data";
    const auto locales = kr::data::readLocales(dataDir / "locales.txt");
    REQUIRE(locales.ok());

    Fonts fonts;
    const std::array<const char*, 3> names{"outline", "grey", "metal"};
    for (std::size_t i = 0; i < fonts.fonts.size(); ++i) {
        auto result = kr::data::readFntx(dataDir / "gfx" / "fonts" / (std::string(names[i]) + ".fntx"));
        REQUIRE(result.ok());
        fonts.fonts[i] = std::move(result.font);
    }

    for (const kr::data::LocaleInfo& locale : locales.list.locales) {
        INFO("language " << locale.code);
        auto loaded = kr::data::loadLocalizedTexts(dataDir, locale.code);
        if (!loaded.ok()) {
            continue; // the installation has no texts for it
        }
        kr::data::LocalizedTexts& texts = loaded.texts;
        auto own = kr::data::readOwnTexts(fs::path(KR_ASSETS_DIR) / "texts" / "ui_texts.json",
                                          kr::data::languageChain(locales.list, locale.code));
        REQUIRE(own.ok());
        for (kr::data::TextLibrary& library : own.libraries) {
            texts.append(std::move(library));
        }

        kr::ui::UiAssets assets;
        assets.fonts[static_cast<std::size_t>(FontId::Outline)].font = &fonts.fonts[0];
        assets.fonts[static_cast<std::size_t>(FontId::Grey)].font = &fonts.fonts[1];
        assets.fonts[static_cast<std::size_t>(FontId::Metal)].font = &fonts.fonts[2];
        kr::ui::UiTree tree(std::move(assets));

        kr::game::TerrainPage terrain(tree, texts, import.data->objectGroups, sim.data->mapElements,
                                      sim.data->treeRules,
                                      {.sim = *sim.data,
                                       .import = *import.data,
                                       .dataDir = KR_GAME_DATA_DIR,
                                       .log = kr::content::testing::testLogger()});
        kr::game::TownPage town(tree, texts, *sim.data);
        kr::game::PlayersPage players(tree, texts,
                                      {.houses = sim.data->houseTypes,
                                       .buildMenu = sim.data->buildMenu,
                                       .units = sim.data->unitDefinitions.types,
                                       .wares = sim.data->wares});
        kr::game::EditorMenuPage menu(tree, texts);
        const kr::ui::ControlId end = tree.addPanel({0, 0, 0, 0});

        // The Houses page heads itself with the chosen house's or tool's name: each is tried, and the
        // last state stays for the checks of the controls below.
        const auto checkHousesPage = [&](std::optional<kr::ui::BuildMode> mode,
                                         std::optional<std::uint8_t> house) {
            kr::game::EditorShow show;
            show.page = kr::game::EditorShow::Page::Houses;
            show.build = mode;
            show.house = house;
            town.preset(show);
            town.refresh(tree, session);
            for (kr::ui::ControlId id = town.root(); id < players.root(); ++id) {
                const kr::ui::Control& control = tree.control(id);
                if (control.kind == ControlKind::Label && !control.text.empty()) {
                    INFO("label \"" << control.text << "\"");
                    // A few of the game's names are wider than the page, which is the match's own: centred,
                    // they may reach into the column's side margins but not past them.
                    CHECK(fonts.size(control.font, control.text, 0, false).width <=
                          control.box.width + 2 * kr::game::kGroupPageX);
                }
            }
        };
        for (const kr::game::BuildHouse& house : houses) {
            checkHousesPage(std::nullopt, house.type);
        }
        for (const kr::ui::BuildMode mode : {kr::ui::BuildMode::Road, kr::ui::BuildMode::Field,
                                             kr::ui::BuildMode::Wine, kr::ui::BuildMode::Erase}) {
            checkHousesPage(mode, std::nullopt);
        }

        // The Units page heads itself the same way, with the chosen unit's or the eraser's name, and with
        // its own where nothing is chosen.
        const auto checkUnitsTitle = [&](const std::string& expected) {
            town.refresh(tree, session);
            bool found = false;
            for (kr::ui::ControlId id = town.root(); id < players.root(); ++id) {
                const kr::ui::Control& control = tree.control(id);
                if (control.kind == ControlKind::Label && control.visible && control.text == expected &&
                    control.font == FontId::Outline && control.parent == town.root()) {
                    found = true;
                    CHECK(fonts.size(control.font, control.text, 0, false).width <=
                          control.box.width + 2 * kr::game::kGroupPageX);
                }
            }
            INFO("title \"" << expected << "\"");
            CHECK(found);
        };
        kr::game::EditorShow unitsShow;
        unitsShow.page = kr::game::EditorShow::Page::Units;
        town.preset(unitsShow);
        checkUnitsTitle(texts.text(kr::data::kTextEditorTownUnits));
        unitsShow.build = kr::ui::BuildMode::Erase;
        town.preset(unitsShow);
        checkUnitsTitle(texts.text(kr::data::kTextEditorEraseUnits));
        unitsShow.build.reset();
        for (const kr::game::UnitField& unit : units) {
            unitsShow.unit = static_cast<std::uint8_t>(unit.type);
            town.preset(unitsShow);
            checkUnitsTitle(texts.text(unit.nameText));
        }

        // The Units page with a warrior, which shows the numbers it is placed with.
        kr::game::EditorShow warrior;
        warrior.page = kr::game::EditorShow::Page::Units;
        warrior.unit = static_cast<std::uint8_t>(
            std::ranges::find(units, kr::data::UnitKind::Warrior, &kr::game::UnitField::kind)->type);
        town.preset(warrior);
        town.refresh(tree, session);

        // At their height in the panel; x stays relative to the content box.
        for (kr::game::EditorPage* page :
             {static_cast<kr::game::EditorPage*>(&terrain), static_cast<kr::game::EditorPage*>(&town),
              static_cast<kr::game::EditorPage*>(&players), static_cast<kr::game::EditorPage*>(&menu)}) {
            page->place(tree, 0, kr::game::kTabsTop + page->contentStep());
        }

        for (kr::ui::ControlId id = terrain.root(); id < end; ++id) {
            const kr::ui::Control& control = tree.control(id);
            const kr::ui::Box box = tree.absoluteBox(id);
            INFO("control " << id << " \"" << control.text << "\" at " << box.x << " width " << box.width);
            CHECK(box.x >= 0);
            CHECK(box.x + box.width <= kr::ui::kSidePageWidth);
            // A panel only holds other controls and draws nothing of its own at its lower edge.
            if (control.kind != ControlKind::Panel) {
                CHECK(box.y + box.height <= kWindowHeight - kr::game::kFootHeight);
            }
            if (control.kind == ControlKind::Radio) {
                const std::vector<std::string>& items = tree.radioItems(id);
                const int mark = fonts.size(control.font, "x", 0, false).height + 1;
                for (const std::string& item : items) {
                    INFO("item " << item);
                    const kr::ui::TextSize size =
                        fonts.size(control.font, item, box.width - mark, control.wrap);
                    CHECK(mark + size.width <= box.width);
                    CHECK(size.height <= box.height / static_cast<int>(items.size()));
                }
            } else if (control.text.empty() ||
                       (control.kind == ControlKind::TrackBar && control.text == texts.text(kSpeedText))) {
                // The speed bar cuts its caption at its own edge, and the game's "Speed" is a whole
                // sentence in one language.
                continue;
            } else if (control.kind == ControlKind::Checkbox) {
                const int mark = fonts.size(control.font, "x", 0, false).height + 1;
                const kr::ui::TextSize size =
                    fonts.size(control.font, control.text, box.width - mark, control.wrap);
                CHECK(mark + size.width <= box.width);
                CHECK(size.height <= box.height);
            } else if (control.kind == ControlKind::Label) {
                const kr::ui::TextSize size = fonts.size(control.font, control.text, box.width, control.wrap);
                // A title line is a few pixels lower than the font's line, so count lines.
                const int line = fonts.of(control.font).lineHeight();
                CHECK(size.width <= box.width);
                CHECK(size.height <= std::max(1, box.height / line) * line);
            } else if (control.kind == ControlKind::Button) {
                CHECK(fonts.size(control.font, control.text, 0, false).width <= box.width - kButtonMargin);
            } else {
                CHECK(fonts.size(control.font, control.text, 0, false).width <= box.width);
            }
        }

        // The page of a selected thing, after the others' checks: it shows the match's panels, filled by
        // what is selected. Only what is on show counts.
        kr::game::SelectionPage selection(tree, texts, sim.data->wares);
        const kr::ui::ControlId selectionEnd = tree.addPanel({0, 0, 0, 0});
        selection.place(tree, 0, kr::game::kTabsTop + selection.contentStep());
        for (const kr::sim::TilePos tile : placed) {
            selection.select(villageSession, tile);
            REQUIRE(selection.isOpen());
            selection.refresh(tree, villageSession);
            for (kr::ui::ControlId id = selection.root(); id < selectionEnd; ++id) {
                bool shown = true;
                for (kr::ui::ControlId up = id; up != kr::ui::kNoControl; up = tree.control(up).parent) {
                    shown = shown && tree.control(up).visible;
                }
                if (!shown) {
                    continue;
                }
                const kr::ui::Box box = tree.absoluteBox(id);
                INFO("selected at " << tile.x << ":" << tile.y << ", control " << id);
                CHECK(box.x >= 0);
                CHECK(box.x + box.width <= kr::ui::kSidePageWidth);
                CHECK(box.y + box.height <= kWindowHeight - kr::game::kFootHeight);
                const kr::ui::Control& control = tree.control(id);
                if (control.text.empty()) {
                    continue;
                }
                INFO("caption \"" << control.text << "\"");
                if (control.kind == ControlKind::Button) {
                    CHECK(fonts.size(control.font, control.text, 0, false).width <=
                          control.box.width - kButtonMargin);
                } else if (control.kind == ControlKind::Label && !control.wrap) {
                    // The match's own long names reach into the side margins, as on the Houses page.
                    CHECK(fonts.size(control.font, control.text, 0, false).width <=
                          control.box.width + 2 * kr::game::kGroupPageX);
                }
            }
        }

        // Titles a page sets while it runs.
        namespace data = kr::data;
        for (const std::uint32_t title :
             {data::kTextEditorTitleGround, data::kTextEditorTitleHeight, data::kTextEditorTitleObjects,
              data::kTextEditorTitlePlayer, data::kTextEditorTitleHouseLocks, data::kTextEditorTitleUnitLocks,
              data::kTextEditorTitleTradeLocks, data::kTextEditorTitleGenerator}) {
            INFO("title " << texts.text(title));
            CHECK(fonts.size(FontId::Outline, texts.text(title), 0, false).width <= kr::ui::kSidePageWidth);
        }

        // A row of the problem list is one line, cut at the list's edge.
        constexpr int kRowInset = 8;
        for (std::uint32_t kind = 0; kind <= static_cast<std::uint32_t>(kr::mapdoc::ProblemKind::Unit);
             ++kind) {
            const std::string& row = texts.text(data::kTextEditorProblemBase + kind);
            INFO("problem \"" << row << "\"");
            CHECK(fonts.size(FontId::Grey, row, 0, false).width <= kr::ui::kSidePageWidth - kRowInset);
        }

        // The Generator page's status has room above the buttons for a heading and two reasons of two lines,
        // or for the sentence of an accepted run.
        const int line = fonts.size(FontId::Grey, "A", 0, false).height;
        const auto lines = [&](const std::string& text) {
            return fonts.size(FontId::Grey, text, kr::ui::kSidePageWidth, true).height / line;
        };
        for (const std::uint32_t heading : {data::kTextEditorGenFlawed, data::kTextEditorGenNone}) {
            INFO("status \"" << texts.text(heading) << "\"");
            CHECK(lines(texts.text(heading)) == 1);
        }
        for (std::uint32_t reason = data::kTextEditorGenLeak; reason <= data::kTextEditorGenGold; ++reason) {
            if (reason == data::kTextEditorGenPlayer) {
                continue;
            }
            const std::string row =
                texts.text(data::kTextEditorGenPlayer, std::string("12")) + ": " + texts.text(reason);
            INFO("status \"" << row << "\"");
            CHECK(lines(row) <= 2);
        }
        CHECK(lines(texts.text(data::kTextEditorGenDone)) <= 5);
    }
}
