#include "game_ui.hpp"

#include "editor/editor_icons.hpp"

#include <kr/core/logger.hpp>
#include <kr/data/locales_json.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <system_error>
#include <utility>

namespace kr::game {

    namespace {

        constexpr std::int32_t kMenuPreviewSize = 191; // the single map page's preview square, logical px

        constexpr std::array<std::string_view, ui::kFontCount> kFontFileNames{
            "outline", "grey", "metal", "game", "mini", "antiqua", "arial"};

        // One blank tile per terrain kind: the tileset is read after the UI is built, but the atlas is laid
        // out once.
        std::vector<data::RxxSprite> blankTerrainPictures() {
            data::RxxSprite blank;
            blank.present = true;
            blank.width = render::kTileTexels;
            blank.height = render::kTileTexels;
            blank.rgba.resize(std::size_t{render::kTileTexels} * render::kTileTexels * 4);
            return std::vector<data::RxxSprite>(sim::kTerrainKindCount, blank);
        }

        // The atlas's pictures: the terrain kinds', the icons, then blank ones for the map objects.
        std::vector<data::RxxSprite> atlasPictures(const UiFiles& assets) {
            std::vector<data::RxxSprite> pictures = blankTerrainPictures();
            pictures.insert(pictures.end(), assets.icons.begin(), assets.icons.end());
            pictures.insert(pictures.end(), kObjectPictureCount, fitObjectPicture({}));
            return pictures;
        }

        void warnNoUi(core::Logger& log, const std::filesystem::path& path, const std::string& reason) {
            log.log(core::LogLevel::Warning, "cannot load '{}': {}; the game starts without UI",
                    path.string(), reason);
        }

        // A pack error already names its file.
        void warnNoUi(core::Logger& log, const std::string& message) {
            log.log(core::LogLevel::Warning, "{}; the game starts without UI", message);
        }

        // The cursor image of `sprite` with binary alpha like the Remake's cursors (a pixel is either
        // clear or opaque).
        // The sprite as cursor pixels, each texel repeated `scale` x `scale` times (the UI scale).
        std::vector<std::uint8_t> cursorPixels(const data::RxxSprite& sprite, std::size_t scale) {
            const auto width = static_cast<std::size_t>(sprite.width);
            const auto height = static_cast<std::size_t>(sprite.height);
            std::vector<std::uint8_t> pixels(width * height * scale * scale * 4);
            for (std::size_t y = 0; y < height * scale; ++y) {
                for (std::size_t x = 0; x < width * scale; ++x) {
                    const std::uint8_t* from = &sprite.rgba[((y / scale) * width + x / scale) * 4];
                    std::uint8_t* to = &pixels[(y * width * scale + x) * 4];
                    std::copy_n(from, 3, to);
                    to[3] = from[3] == 0 ? 0 : 255;
                }
            }
            return pixels;
        }

    }

    std::optional<UiFiles> loadUiAssets(const std::filesystem::path& packDir,
                                        const std::filesystem::path& ownDataDir, std::string_view language,
                                        bool fullFonts, core::Logger& log) {
        UiFiles assets;
        // The gui pack is GUI_a.rxx, as Remake loads it with soft shadows on; it differs from GUI.rxx only in
        // the shadows of the world-markup ids (sprite-soft-shadows.md).
        auto gui = data::readSpritePack(packDir / "sprites" / "gui.krpk");
        if (!gui.ok()) {
            warnNoUi(log, gui.message);
            return std::nullopt;
        }
        assets.gui = std::move(gui.value);

        // The main menu's sprites.
        auto guiMain = data::readSpritePack(packDir / "sprites" / "guimain.krpk");
        if (!guiMain.ok()) {
            warnNoUi(log, guiMain.message);
            return std::nullopt;
        }
        assets.guiMain = std::move(guiMain.value);

        auto text = loadUiLanguage(packDir, ownDataDir, language, fullFonts, log);
        if (!text) {
            return std::nullopt;
        }
        static_cast<UiLanguage&>(assets) = std::move(*text);
        assets.icons = loadEditorIcons(ownDataDir, log);
        return assets;
    }

    void loadCampaignImages(const std::filesystem::path& campaignsDir, UiFiles& assets) {
        std::error_code ec;
        std::vector<std::filesystem::path> folders;
        for (const auto& entry : std::filesystem::directory_iterator(campaignsDir, ec)) {
            if (entry.is_directory(ec)) {
                folders.push_back(entry.path());
            }
        }
        std::sort(folders.begin(), folders.end());
        for (const std::filesystem::path& folder : folders) {
            auto images = data::readRxx(folder / "images.rxx", data::RxxLayout::Standard);
            if (images.ok() && !images.file.sprites.empty() && images.file.sprites.front().present) {
                assets.campaigns.push_back(std::move(images.file.sprites.front()));
                assets.campaignFolders.push_back(folder.filename().string());
            }
        }
    }

    std::optional<UiLanguage> loadUiLanguage(const std::filesystem::path& packDir,
                                             const std::filesystem::path& ownDataDir,
                                             std::string_view language, bool fullFonts, core::Logger& log) {
        const std::filesystem::path textsDir = packDir / "texts";
        UiLanguage assets;
        const std::filesystem::path localesPath = textsDir / "locales.json";
        const auto locales = data::readLocalesJson(localesPath);
        if (!locales.ok()) {
            warnNoUi(log, locales.error.toString());
            return std::nullopt;
        }
        assets.language = std::string(language);
        const data::LocaleInfo* locale = locales.list.find(assets.language);
        if (locale == nullptr) {
            log.log(core::LogLevel::Warning, "unknown language '{}' (see {}); using eng", assets.language,
                    localesPath.string());
            assets.language = "eng";
            locale = locales.list.find(assets.language);
        }
        if (locale == nullptr) {
            warnNoUi(log, localesPath, "no eng locale");
            return std::nullopt;
        }

        assets.languageChain = data::languageChain(locales.list, assets.language);
        // One file per language of the chain; only the chosen language's is required, as with Remake's libx
        // files.
        std::vector<data::TextLibrary> libraries;
        for (const std::string& code : assets.languageChain) {
            auto text = data::readOwnTexts(textsDir / ("game_texts." + code + ".json"), {code}, 0);
            if (text.ok()) {
                libraries.push_back(std::move(text.libraries.front()));
            } else if (libraries.empty()) {
                warnNoUi(log, text.error.toString());
                return std::nullopt;
            }
        }
        assets.texts = data::LocalizedTexts(std::move(libraries));
        // Behind Remake's texts, in chain order, so a language without an entry shows English.
        auto own = data::readOwnTexts(ownDataDir / "texts" / "ui_texts.json", assets.languageChain);
        if (own.ok()) {
            for (data::TextLibrary& library : own.libraries) {
                assets.texts.append(std::move(library));
            }
        } else {
            log.log(core::LogLevel::Warning, "own texts ignored: {}", own.error.toString());
        }
        for (const data::LocaleInfo& info : locales.list.locales) {
            if (std::filesystem::exists(textsDir / ("game_texts." + info.code + ".json"))) {
                assets.languages.push_back(info);
            }
        }

        const data::FntxAtlasSet atlasSet =
            locale->needsFullFonts || fullFonts ? data::FntxAtlasSet::All : data::FntxAtlasSet::FirstOnly;
        const auto fonts = data::readPack(packDir / "fonts.krpk");
        if (!fonts.ok()) {
            warnNoUi(log, fonts.message);
            return std::nullopt;
        }
        for (std::size_t i = 0; i < ui::kFontCount; ++i) {
            auto font = data::readFontFromPack(fonts.pack, kFontFileNames[i], atlasSet);
            if (!font.ok()) {
                warnNoUi(log, font.message);
                return std::nullopt;
            }
            assets.fonts[i] = std::move(font.value);
        }
        assets.atlasSet = atlasSet;
        return assets;
    }

    namespace {

        // What the widget tree needs from the loaded files. Font `i`'s atlases are the pages after those of
        // the fonts before it, as GameUi's constructor hands them to the renderer.
        ui::UiAssets treeAssets(const render::UiAtlasMap& atlas, const UiFiles& assets,
                                std::span<const data::RxxSprite> houses, const UiFonts& fonts) {
            ui::UiAssets result;
            result.atlas = atlas;
            result.spriteSizes = ui::spriteSizesOf(assets.gui, render::uiFlagSprites(houses), assets.guiMain,
                                                   assets.campaigns, atlasPictures(assets));
            std::uint32_t firstPage = 0;
            for (std::size_t i = 0; i < ui::kFontCount; ++i) {
                const bool tinted = i == static_cast<std::size_t>(ui::FontId::Game) ||
                                    i == static_cast<std::size_t>(ui::FontId::Mini);
                result.fonts[i] = {&fonts[i], assets.atlasSet, firstPage,
                                   tinted ? render::UiGlyphMode::Mask : render::UiGlyphMode::Multiply};
                firstPage += static_cast<std::uint32_t>(fonts[i].atlases.size());
            }
            return result;
        }

    }

    GameUi::GameUi(render::UiRenderer renderer, UiFiles assets, std::span<const data::RxxSprite> houses)
        : m_renderer(std::move(renderer)), m_fonts(std::make_unique<UiFonts>(std::move(assets.fonts))),
          m_panel(treeAssets(m_renderer.atlas(), assets, houses, *m_fonts), std::move(assets.texts)),
          m_languageChain(std::move(assets.languageChain)), m_languages(std::move(assets.languages)),
          m_campaignFolders(std::move(assets.campaignFolders)), m_atlasSet(assets.atlasSet) {
        setFontPages();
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

    std::optional<GameUi> GameUi::create(UiFiles assets, std::span<const data::RxxSprite> houses,
                                         core::Logger& log) {
        auto renderer = render::UiRenderer::create(assets.gui, houses, assets.guiMain, assets.campaigns,
                                                   atlasPictures(assets));
        if (!renderer.ok()) {
            log.log(core::LogLevel::Warning, "{}; the game starts without UI", renderer.error);
            return std::nullopt;
        }
        return GameUi(std::move(*renderer.renderer), std::move(assets), houses);
    }

    void GameUi::setTerrainPictures(std::span<const data::TerrainBaseTile> baseTiles,
                                    std::span<const data::RxxSprite> tileset) {
        for (std::size_t kind = 0; kind < baseTiles.size(); ++kind) {
            const std::int32_t index = baseTiles[kind].tileId + 1; // sprite indices are 1-based
            const auto sprite = std::ranges::find(tileset, index, &data::RxxSprite::index);
            if (sprite != tileset.end()) {
                m_renderer.setPicture(kind, *sprite);
            }
        }
    }

    void GameUi::setObjectPictures(std::span<const data::MapElement> elements,
                                   std::span<const data::RxxSprite> trees, const sim::TreeRules& treeRules) {
        // The sprite of the first frame of `object`; null when it has none.
        const auto spriteOf = [&](std::size_t object) -> const data::RxxSprite* {
            const std::int16_t step = object < elements.size() ? elements[object].steps[0] : 0;
            return step > 0 && static_cast<std::size_t>(step) < trees.size()
                       ? &trees[static_cast<std::size_t>(step)]
                       : nullptr;
        };
        const std::size_t first = sim::kTerrainKindCount + static_cast<std::size_t>(EditorIcon::Count);
        for (std::size_t id = 0; id < std::min(elements.size(), kObjectPictureCount); ++id) {
            const data::RxxSprite* sprite = spriteOf(id);
            if (sprite == nullptr) {
                continue;
            }
            int scaleSide = 0;
            auto grown = static_cast<std::uint8_t>(id);
            if (const std::uint8_t age = treeRules.startAge(grown); age != 0) {
                for (int next = age + 1; next <= treeRules.fullAge(); ++next) {
                    grown = treeRules.grownObject(grown, static_cast<std::uint8_t>(next));
                }
                if (const data::RxxSprite* full = spriteOf(grown)) {
                    scaleSide = std::max(full->width, full->height);
                }
            }
            m_renderer.setPicture(first + id, fitObjectPicture(*sprite, scaleSide));
        }
    }

    void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march,
                      const ui::UiTree* underPanel) {
        m_list.clear();
        const std::int32_t height = framebuffer.height * 100 / m_scale; // logical, the UI's pixels
        if (underPanel != nullptr) {
            underPanel->draw(m_list, height);
        }
        m_panel.relayout(height);
        m_panel.draw(m_list, height);
        m_renderer.draw(m_list, framebuffer, m_scale);
        if (march) {
            drawDirectionImage(framebuffer, *march);
        }
    }

    // A pass of its own at the cursor factor, so the image is sized like the OS cursors, not like the UI.
    void GameUi::drawDirectionImage(render::Viewport framebuffer, const MarchImage& march) {
        const auto& pivot = m_marchPivots[static_cast<std::size_t>(march.sprite - kMarchFirstSprite)];
        const int factor = cursorScale();
        render::UiSprite image;
        image.sprite = m_renderer.atlas().gui(march.sprite);
        // `at` is a framebuffer position; the sprite and its pivot are in pixels of this pass.
        image.x = static_cast<std::int32_t>(std::lround(march.at.x / static_cast<float>(factor))) + pivot[0];
        image.y = static_cast<std::int32_t>(std::lround(march.at.y / static_cast<float>(factor))) + pivot[1];
        m_cursorList.clear();
        m_cursorList.sprite(image);
        m_renderer.draw(m_cursorList, framebuffer, factor * 100);
    }

    void GameUi::setMinimapView(const MinimapViewEdges& edges) {
        m_panel.setMinimapEdges(minimapEdgeBoxes(edges));
    }

    std::vector<ui::Box> GameUi::minimapEdgeBoxes(const MinimapViewEdges& edges) const {
        // The edges are image pixels; the list's pixels are 1 / rasterFactor of them, so a 1 px edge stays
        // 1 logical px.
        const std::int32_t factor = render::UiRenderer::rasterFactor(m_scale);
        std::vector<ui::Box> boxes;
        for (const std::optional<MinimapSegment>& edge : edges) {
            if (edge) {
                boxes.push_back({edge->x0 / factor, edge->y0 / factor,
                                 edge->x1 / factor - edge->x0 / factor + 1,
                                 edge->y1 / factor - edge->y0 / factor + 1});
            }
        }
        return boxes;
    }

    void GameUi::setMinimapImage(std::int32_t side, std::span<const std::uint8_t> rgba) {
        if (side != minimapImageSize()) {
            return;
        }
        m_renderer.setDynamicImage(side, side, rgba);
        m_minimapSide = side;
        m_menuPreviewSide = 0;
    }

    void GameUi::drawMapMarkers(content::MapPreviewImage& fitted,
                                const content::MapPreviewImage& source) const {
        content::drawMapPreviewMarkers(fitted, source,
                                       (*m_fonts)[static_cast<std::size_t>(ui::FontId::Outline)], m_atlasSet,
                                       render::UiRenderer::rasterFactor(m_scale));
    }

    void GameUi::setMenuPreview(content::MapPreviewImage image) {
        m_menuPreview = std::move(image);
        m_menuPreviewSide = 0;
    }

    int GameUi::frameScale(platform::FramebufferSize framebuffer) {
        const int scale = ui::effectiveUiScale(m_chosenScale, framebuffer.width, framebuffer.height);
        if (scale != m_scale) {
            m_scale = scale;
            m_cursorsBuilt = false; // rebuilt at this size by the next showCursor
        }
        return scale;
    }

    void GameUi::setFontPages() {
        std::vector<render::UiFontPageImage> pages;
        for (const data::FntxFont& font : *m_fonts) {
            for (const std::vector<std::uint8_t>& atlas : font.atlases) {
                pages.push_back({font.atlasWidth, font.atlasHeight, atlas});
            }
        }
        m_renderer.setFontPages(pages);
    }

    void GameUi::setLanguage(UiLanguage language) {
        ui::UiAssets assets = m_panel.tree().assets();
        if (language.atlasSet != m_atlasSet) {
            // Same heap array, so the pointers in `assets` stay valid; only the page offsets move.
            *m_fonts = std::move(language.fonts);
            m_atlasSet = language.atlasSet;
            setFontPages();
            std::uint32_t firstPage = 0;
            for (std::size_t i = 0; i < ui::kFontCount; ++i) {
                assets.fonts[i].atlasSet = m_atlasSet;
                assets.fonts[i].firstPage = firstPage;
                firstPage += static_cast<std::uint32_t>((*m_fonts)[i].atlases.size());
            }
        }
        m_languageChain = std::move(language.languageChain);
        m_panel = PanelUi(std::move(assets), std::move(language.texts));
    }

    void GameUi::resetPanel() {
        m_panel = PanelUi(m_panel.tree().assets(), m_panel.texts());
    }

    void GameUi::drawMenu(const menu::Menu& menu, render::Viewport framebuffer) {
        const std::int32_t previewSide = kMenuPreviewSize * render::UiRenderer::rasterFactor(m_scale);
        if (!m_menuPreview.rgba.empty() && m_menuPreviewSide != previewSide) {
            content::MapPreviewImage fitted = content::fitMapPreview(m_menuPreview, previewSide);
            if (!fitted.rgba.empty()) {
                drawMapMarkers(fitted, m_menuPreview);
                m_renderer.setDynamicImage(previewSide, previewSide, fitted.rgba);
            }
            m_menuPreviewSide = previewSide;
        }
        m_list.clear();
        menu.draw(m_list, framebuffer.height * 100 / m_scale);
        m_renderer.draw(m_list, framebuffer, m_scale);
    }

    void GameUi::drawTree(const ui::UiTree& tree, render::Viewport framebuffer) {
        m_list.clear();
        tree.draw(m_list, framebuffer.height * 100 / m_scale);
        m_renderer.draw(m_list, framebuffer, m_scale);
    }

    void GameUi::drawLoading(menu::LoadingScreen& screen, render::Viewport framebuffer) {
        screen.layout({framebuffer.width * 100 / m_scale, framebuffer.height * 100 / m_scale});
        m_list.clear();
        screen.draw(m_list, framebuffer.height * 100 / m_scale);
        m_renderer.draw(m_list, framebuffer, m_scale);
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
            const int cursorScale = this->cursorScale();
            const auto scale = static_cast<std::size_t>(cursorScale);
            const std::vector<std::uint8_t> pixels = cursorPixels(sprite, scale);
            const CursorSpec& spec = cursorSpec(static_cast<CursorKind>(i));
            // The hotspot is a sprite pixel: its scaled position is the top-left of the scaled texel, so the
            // pointer stays on the same texel.
            m_cursors[i] =
                window.createCursor({.width = sprite.width * cursorScale,
                                     .height = sprite.height * cursorScale,
                                     .rgba = pixels,
                                     .hotspotX = cursorHotspot(sprite.pivotX, spec.offsetX) * cursorScale,
                                     .hotspotY = cursorHotspot(sprite.pivotY, spec.offsetY) * cursorScale});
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
