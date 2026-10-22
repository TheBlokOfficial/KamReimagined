#include "game_ui.hpp"

#include <kr/game/ui_scale.hpp>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

namespace kr::game {

    namespace {

        // GUI.rxx sprite numbers (gui-gameplay-layout.md 1.1) and the panel's geometry in logical pixels.
        constexpr std::int32_t kSidebarTopSprite = 407;
        constexpr std::int32_t kSidebarSwordsSprite = 554;
        constexpr std::int32_t kSidebarBottomSprite = 404;
        constexpr std::int32_t kSidebarSwordsY = 200;
        constexpr std::int32_t kSwordsMinHeight = 750; // Remake's PANEL_MIN_HEIGHT
        constexpr std::int32_t kBottomTopWithSwords = 368;
        constexpr std::int32_t kBottomTopWithoutSwords = 190;

        constexpr std::array<std::string_view, kUiFontCount> kFontFileNames{"outline", "grey", "metal",
                                                                            "game", "mini"};

        // Sprite of GUI.rxx and the hand-measured offset that move the hotspot (gui-widgets.md 3.2).
        struct CursorSpec {
            std::int32_t sprite;
            std::int32_t offsetX;
            std::int32_t offsetY;
        };
        constexpr std::array<CursorSpec, kCursorKindCount> kCursorSpecs{{
            {1, 0, 0},   // Default
            {4, 8, 0},   // Scroll0
            {7, 17, 0},  // Scroll1
            {3, 17, 8},  // Scroll2
            {9, 17, 17}, // Scroll3
            {5, 8, 17},  // Scroll4
            {8, 0, 17},  // Scroll5
            {2, 0, 8},   // Scroll6
            {6, 0, 0},   // Scroll7
            {451, 0, 0}, // Drag
        }};

        void warnNoUi(const std::filesystem::path& path, const std::string& reason) {
            std::fprintf(stderr, "warning: cannot load '%s': %s; the game starts without UI\n",
                         path.string().c_str(), reason.c_str());
        }

        // The cursor image of `sprite` at scale `scale`: every texel an S x S block, alpha binary like the
        // Remake's cursors (a pixel is either clear or opaque).
        std::vector<std::uint8_t> scaledCursorPixels(const data::RxxSprite& sprite, std::int32_t scale) {
            const auto width = static_cast<std::size_t>(sprite.width);
            const auto height = static_cast<std::size_t>(sprite.height);
            const auto factor = static_cast<std::size_t>(scale);
            std::vector<std::uint8_t> pixels(width * factor * height * factor * 4);
            for (std::size_t y = 0; y < height * factor; ++y) {
                for (std::size_t x = 0; x < width * factor; ++x) {
                    const std::uint8_t* from = &sprite.rgba[((y / factor) * width + x / factor) * 4];
                    std::uint8_t* to = &pixels[(y * width * factor + x) * 4];
                    std::copy_n(from, 3, to);
                    to[3] = from[3] == 0 ? 0 : 255;
                }
            }
            return pixels;
        }

    }

    std::optional<UiAssets> loadUiAssets(const std::filesystem::path& kamDir, std::string_view language) {
        const std::filesystem::path dataDir = kamDir / "data";
        UiAssets assets;
        const std::filesystem::path guiPath = dataDir / "Sprites" / "GUI.rxx";
        auto gui = data::readRxx(guiPath, data::RxxLayout::Standard);
        if (!gui.ok()) {
            warnNoUi(guiPath, std::string(data::toString(gui.error)));
            return std::nullopt;
        }
        assets.gui = std::move(gui.file.sprites);

        const std::filesystem::path localesPath = dataDir / "locales.txt";
        const auto locales = data::readLocales(localesPath);
        if (!locales.ok()) {
            warnNoUi(localesPath, std::string(data::toString(locales.error)));
            return std::nullopt;
        }
        assets.language = std::string(language);
        const data::LocaleInfo* locale = locales.list.find(assets.language);
        if (locale == nullptr) {
            std::fprintf(stderr, "warning: unknown language '%s' (see %s); using eng\n",
                         assets.language.c_str(), localesPath.string().c_str());
            assets.language = "eng";
            locale = locales.list.find(assets.language);
        }
        if (locale == nullptr) {
            warnNoUi(localesPath, "no eng locale");
            return std::nullopt;
        }

        auto texts = data::loadLocalizedTexts(dataDir, assets.language);
        if (!texts.ok()) {
            warnNoUi(dataDir / "text" / ("text." + assets.language + ".libx"),
                     std::string(data::toString(texts.error)) + " " + texts.detail);
            return std::nullopt;
        }
        assets.texts = std::move(texts.texts);

        const data::FntxAtlasSet atlasSet =
            locale->needsFullFonts ? data::FntxAtlasSet::All : data::FntxAtlasSet::FirstOnly;
        for (std::size_t i = 0; i < kUiFontCount; ++i) {
            const std::filesystem::path path =
                dataDir / "gfx" / "fonts" / (std::string(kFontFileNames[i]) + ".fntx");
            auto font = data::readFntx(path, atlasSet);
            if (!font.ok()) {
                warnNoUi(path, std::string(data::toString(font.error)));
                return std::nullopt;
            }
            assets.fonts[i] = std::move(font.font);
        }
        return assets;
    }

    void addPanelBackground(render::UiDrawList& list, const render::UiAtlasMap& atlas,
                            std::int32_t logicalHeight) {
        const auto sprite = [&atlas](std::int32_t number, std::int32_t y) {
            render::UiSprite image;
            image.sprite = atlas.gui(number);
            image.y = y;
            return image;
        };
        list.sprite(sprite(kSidebarTopSprite, 0));
        const bool swords = logicalHeight >= kSwordsMinHeight;
        if (swords) {
            list.sprite(sprite(kSidebarSwordsSprite, kSidebarSwordsY));
        }
        // Later than the top sprite, so with the swords hidden it covers the top's last 10 rows, as in
        // Remake.
        const std::int32_t bottomTop = swords ? kBottomTopWithSwords : kBottomTopWithoutSwords;
        if (logicalHeight > bottomTop) {
            render::UiSprite bottom = sprite(kSidebarBottomSprite, bottomTop);
            bottom.tiled = true;
            bottom.width = kPanelWidth;
            bottom.height = logicalHeight - bottomTop;
            list.sprite(bottom);
        }
    }
    CursorKind edgeScrollCursor(const EdgeScroll& edge) noexcept {
        // Rows are up / none / down, columns left / none / right (gui-widgets.md 3.2).
        static constexpr CursorKind kByDirection[3][3] = {
            {CursorKind::Scroll7, CursorKind::Scroll0, CursorKind::Scroll1},
            {CursorKind::Scroll6, CursorKind::Default, CursorKind::Scroll2},
            {CursorKind::Scroll5, CursorKind::Scroll4, CursorKind::Scroll3}};
        const auto sign = [](float value) { return value < 0.0F ? 0 : (value > 0.0F ? 2 : 1); };
        return kByDirection[sign(edge.y)][sign(edge.x)];
    }

    GameUi::GameUi(render::UiRenderer renderer, UiAssets assets)
        : m_renderer(std::move(renderer)), m_fonts(std::move(assets.fonts)),
          m_texts(std::move(assets.texts)) {
        std::vector<render::UiFontPageImage> pages;
        for (std::size_t i = 0; i < kUiFontCount; ++i) {
            m_fontFirstPage[i] = static_cast<std::uint32_t>(pages.size());
            for (const std::vector<std::uint8_t>& atlas : m_fonts[i].atlases) {
                pages.push_back({m_fonts[i].atlasWidth, m_fonts[i].atlasHeight, atlas});
            }
        }
        m_renderer.setFontPages(pages);
        for (std::size_t i = 0; i < kCursorKindCount; ++i) {
            const auto number = static_cast<std::size_t>(kCursorSpecs[i].sprite);
            if (number >= 1 && number <= assets.gui.size()) {
                m_cursorSprites[i] = assets.gui[number - 1];
            }
        }
    }

    std::optional<GameUi> GameUi::create(UiAssets assets, std::span<const data::RxxSprite> houses) {
        auto renderer = render::UiRenderer::create(assets.gui, houses);
        if (!renderer.ok()) {
            std::fprintf(stderr, "warning: %s; the game starts without UI\n", renderer.error.c_str());
            return std::nullopt;
        }
        return GameUi(std::move(*renderer.renderer), std::move(assets));
    }

    void GameUi::draw(render::Viewport framebuffer, std::int32_t scale) {
        m_list.clear();
        addPanelBackground(m_list, m_renderer.atlas(), (framebuffer.height + scale - 1) / scale);
        m_renderer.draw(m_list, framebuffer, scale);
    }

    void GameUi::buildCursors(platform::Window& window, std::int32_t scale) {
        for (platform::CursorHandle& cursor : m_cursors) {
            window.destroyCursor(cursor);
            cursor = {};
        }
        for (std::size_t i = 0; i < kCursorKindCount; ++i) {
            const data::RxxSprite& sprite = m_cursorSprites[i];
            if (!sprite.present || sprite.width == 0 || sprite.height == 0) {
                continue; // a missing sprite leaves the system arrow, like Remake
            }
            const std::vector<std::uint8_t> pixels = scaledCursorPixels(sprite, scale);
            m_cursors[i] = window.createCursor(
                {.width = sprite.width * scale,
                 .height = sprite.height * scale,
                 .rgba = pixels,
                 .hotspotX = std::max(-sprite.pivotX + kCursorSpecs[i].offsetX, 0) * scale,
                 .hotspotY = std::max(-sprite.pivotY + kCursorSpecs[i].offsetY, 0) * scale});
        }
        m_cursorScale = scale;
        m_shownCursor.reset();
    }

    void GameUi::showCursor(platform::Window& window, CursorKind kind, std::int32_t scale) {
        if (scale != m_cursorScale) {
            buildCursors(window, scale);
        }
        if (m_shownCursor == kind) {
            return;
        }
        m_shownCursor = kind;
        const platform::CursorHandle cursor = m_cursors[static_cast<std::size_t>(kind)];
        if (cursor.valid()) {
            window.setCursor(cursor);
        } else {
            window.resetCursor();
        }
    }

}
