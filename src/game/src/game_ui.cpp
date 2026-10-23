#include "game_ui.hpp"

#include <kr/game/panel_layout.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace kr::game {

    namespace {

        constexpr std::array<std::string_view, kUiFontCount> kFontFileNames{"outline", "grey", "metal",
                                                                            "game", "mini"};

        void warnNoUi(const std::filesystem::path& path, const std::string& reason) {
            std::fprintf(stderr, "warning: cannot load '%s': %s; the game starts without UI\n",
                         path.string().c_str(), reason.c_str());
        }

        // The cursor image of `sprite` with binary alpha like the Remake's cursors (a pixel is either
        // clear or opaque).
        std::vector<std::uint8_t> cursorPixels(const data::RxxSprite& sprite) {
            const auto texels =
                static_cast<std::size_t>(sprite.width) * static_cast<std::size_t>(sprite.height);
            std::vector<std::uint8_t> pixels(texels * 4);
            for (std::size_t i = 0; i < texels; ++i) {
                const std::uint8_t* from = &sprite.rgba[i * 4];
                std::uint8_t* to = &pixels[i * 4];
                std::copy_n(from, 3, to);
                to[3] = from[3] == 0 ? 0 : 255;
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
                            std::int32_t framebufferHeight) {
        const auto sprite = [&atlas](std::int32_t number, std::int32_t y) {
            render::UiSprite image;
            image.sprite = atlas.gui(number);
            image.y = y;
            return image;
        };
        list.sprite(sprite(kSidebarTopSprite, 0));
        if (panelShowsSwords(framebufferHeight)) {
            list.sprite(sprite(kSidebarSwordsSprite, kSidebarSwordsY));
        }
        // Later than the top sprite, so with the swords hidden it covers the top's last 10 rows, as in
        // Remake.
        const std::int32_t bottomTop = panelControlsTop(framebufferHeight);
        if (framebufferHeight > bottomTop) {
            render::UiSprite bottom = sprite(kSidebarBottomSprite, bottomTop);
            bottom.tiled = true;
            bottom.width = kPanelWidth;
            bottom.height = framebufferHeight - bottomTop;
            list.sprite(bottom);
        }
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
        for (std::int32_t i = 0; i < kMarchSpriteCount; ++i) {
            const auto number = static_cast<std::size_t>(kMarchFirstSprite + i);
            if (number <= assets.gui.size()) {
                m_marchPivots[static_cast<std::size_t>(i)] = {assets.gui[number - 1].pivotX,
                                                              assets.gui[number - 1].pivotY};
            }
        }
        for (std::size_t i = 0; i < kCursorKindCount; ++i) {
            const auto number = static_cast<std::size_t>(cursorSpec(static_cast<CursorKind>(i)).sprite);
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

    void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march) {
        m_list.clear();
        addPanelBackground(m_list, m_renderer.atlas(), framebuffer.height);
        if (march) {
            const auto& pivot = m_marchPivots[static_cast<std::size_t>(march->sprite - kMarchFirstSprite)];
            render::UiSprite image;
            image.sprite = m_renderer.atlas().gui(march->sprite);
            image.x = static_cast<std::int32_t>(std::lround(march->at.x)) + pivot[0];
            image.y = static_cast<std::int32_t>(std::lround(march->at.y)) + pivot[1];
            m_list.sprite(image);
        }
        m_renderer.draw(m_list, framebuffer);
    }

    void GameUi::buildCursors(platform::Window& window) {
        for (platform::CursorHandle& cursor : m_cursors) {
            window.destroyCursor(cursor);
            cursor = {};
        }
        for (std::size_t i = 0; i < kCursorKindCount; ++i) {
            const data::RxxSprite& sprite = m_cursorSprites[i];
            if (!sprite.present || sprite.width == 0 || sprite.height == 0) {
                continue; // a missing sprite leaves the system arrow, like Remake
            }
            const std::vector<std::uint8_t> pixels = cursorPixels(sprite);
            const CursorSpec& spec = cursorSpec(static_cast<CursorKind>(i));
            m_cursors[i] = window.createCursor({.width = sprite.width,
                                                .height = sprite.height,
                                                .rgba = pixels,
                                                .hotspotX = cursorHotspot(sprite.pivotX, spec.offsetX),
                                                .hotspotY = cursorHotspot(sprite.pivotY, spec.offsetY)});
        }
        m_cursorsBuilt = true;
        m_shownCursor.reset();
    }

    void GameUi::showCursor(platform::Window& window, CursorKind kind) {
        if (!m_cursorsBuilt) {
            buildCursors(window);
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
