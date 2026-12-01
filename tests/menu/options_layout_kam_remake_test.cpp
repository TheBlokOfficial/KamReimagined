// The options page grid (deviation #56) on the real fonts and texts: every row lies inside its section's
// bevel and sections do not overlap, in English and in Polish (long captions wrap). Runs only when
// KR_KAM_REMAKE_DIR points at a KaM Remake installation.

#include <kr/data/fntx_file.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/options_page.hpp>
#include <kr/menu/section_layout.hpp>
#include <kr/ui/panel_kit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::ui::Box;
using kr::ui::ControlKind;

namespace {

    [[nodiscard]] bool inside(const Box& inner, const Box& outer) {
        return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
               inner.y + inner.height <= outer.y + outer.height;
    }

    [[nodiscard]] bool overlap(const Box& a, const Box& b) {
        return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
    }

}

TEST_CASE("Options page rows lie inside their sections in English and Polish", "[menu][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path dataDir = fs::path(dir) / "data";
    const auto locales = kr::data::readLocales(dataDir / "locales.txt");
    REQUIRE(locales.ok());

    std::array<kr::data::FntxFont, 3> fonts;
    const std::array<const char*, 3> names{"outline", "grey", "metal"};
    for (std::size_t i = 0; i < fonts.size(); ++i) {
        auto result = kr::data::readFntx(dataDir / "gfx" / "fonts" / (std::string(names[i]) + ".fntx"));
        REQUIRE(result.ok());
        fonts[i] = std::move(result.font);
    }

    for (const char* code : {"eng", "pol"}) {
        INFO("language " << code);
        auto texts = kr::data::loadLocalizedTexts(dataDir, code);
        REQUIRE(texts.ok());

        kr::ui::UiAssets assets;
        assets.fonts[static_cast<std::size_t>(kr::ui::FontId::Outline)].font = &fonts[0];
        assets.fonts[static_cast<std::size_t>(kr::ui::FontId::Grey)].font = &fonts[1];
        assets.fonts[static_cast<std::size_t>(kr::ui::FontId::Metal)].font = &fonts[2];
        kr::ui::UiTree tree(std::move(assets));
        const kr::ui::ControlId page = kr::ui::addPage(tree, {0, 0, 1024, 768});
        const kr::menu::LanguageList languages{locales.list.locales, code, false};
        kr::data::Settings settings;
        const kr::menu::OptionsPage options(tree, page, texts.texts, settings, languages);
        // The probe takes the next id, so the controls of the page are the ids between.
        const kr::ui::ControlId end = tree.addPanel({0, 0, 0, 0}, page);

        std::vector<Box> bevels;
        for (kr::ui::ControlId id = page + 1; id < end; ++id) {
            if (tree.control(id).kind == ControlKind::Bevel) {
                bevels.push_back(tree.control(id).box);
            }
        }
        REQUIRE(bevels.size() >= 7);
        for (std::size_t i = 0; i < bevels.size(); ++i) {
            CHECK(inside(bevels[i], {0, 0, 1024, 768}));
            for (std::size_t j = i + 1; j < bevels.size(); ++j) {
                CHECK_FALSE(overlap(bevels[i], bevels[j]));
            }
        }
        // The last control is Back; every other row sits in a bevel.
        for (kr::ui::ControlId id = page + 1; id + 1 < end; ++id) {
            const kr::ui::Control& control = tree.control(id);
            if (control.kind != ControlKind::Checkbox && control.kind != ControlKind::TrackBar &&
                control.kind != ControlKind::Dropdown && control.kind != ControlKind::Radio &&
                control.kind != ControlKind::Button) {
                continue;
            }
            bool found = false;
            for (const Box& bevel : bevels) {
                found = found || inside(control.box, bevel);
            }
            INFO("control " << id << " at " << control.box.x << "," << control.box.y << " "
                            << control.box.width << "x" << control.box.height);
            CHECK(found);
        }
    }
}
