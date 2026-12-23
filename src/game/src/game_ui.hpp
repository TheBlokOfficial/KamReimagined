#pragma once

#include "minimap.hpp"

#include <kr/content/map_preview.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/group_march.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/menu/loading_screen.hpp>
#include <kr/menu/menu.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/ui_atlas.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/render/ui_renderer.hpp>
#include <kr/sim/tree_growth.hpp>
#include <kr/ui/ui_scale.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // The game side of the in-game UI: the files it reads, the renderer, the side panel's widget tree and the
    // system cursors (ADR-0010 points 4, 6, 7, 11 and 12).

    // Fonts of the UI (gui-fonts.md 2): outline, grey, metal, game and mini .fntx files, by ui::FontId.
    using UiFonts = std::array<data::FntxFont, ui::kFontCount>;

    // What the UI reads from the KaM Remake installation. Without any of the files the game runs without UI.
    struct UiLanguage {
        UiFonts fonts;
        data::LocalizedTexts texts;
        std::string language;                   // the code in use, which is "eng" after an unknown --lang
        std::vector<std::string> languageChain; // language, its fallback, English: for per-map texts
        // The Options page's language list: locales.txt in file order, only the codes with a text file.
        std::vector<data::LocaleInfo> languages;
        // Which atlases of the fonts were read; the tree lays text out with the same set.
        data::FntxAtlasSet atlasSet = data::FntxAtlasSet::FirstOnly;
    };

    // The sprites, which no language changes, and the language-dependent part; a switch reloads only the
    // latter.
    struct UiFiles : UiLanguage {
        std::vector<data::RxxSprite> gui;     // GUI.rxx
        std::vector<data::RxxSprite> guiMain; // GUIMain.rxx
        // The map image (first sprite of images.rxx) of each campaign folder, by folder name; the atlas slots
        // after GUIMain's. Filled by loadCampaignImages.
        std::vector<data::RxxSprite> campaigns;
        std::vector<std::string> campaignFolders;
        // The program's own icons, by EditorIcon; the atlas pictures after the terrain kinds'.
        std::vector<data::RxxSprite> icons;
    };

    // Reads `<campaignsDir>/<folder>/images.rxx` of every folder, in name order, into `assets`; a folder
    // without a readable image is left out. A missing directory adds nothing.
    void loadCampaignImages(const std::filesystem::path& campaignsDir, UiFiles& assets);

    // The language list, the texts of the language chain and the fonts from the packs of `packDir` (all font
    // atlases for a locale that needsFullFonts or when `fullFonts` is set), plus our own texts from
    // `<ownDataDir>/texts/ui_texts.json` behind them (a broken file only warns). Warns on `log` and returns
    // nullopt when a file is missing or broken.
    [[nodiscard]] std::optional<UiLanguage> loadUiLanguage(const std::filesystem::path& packDir,
                                                           const std::filesystem::path& ownDataDir,
                                                           std::string_view language, bool fullFonts,
                                                           core::Logger& log);

    // The gui and guimain sprite packs of `packDir` plus loadUiLanguage(). Same failure rule.
    [[nodiscard]] std::optional<UiFiles> loadUiAssets(const std::filesystem::path& packDir,
                                                      const std::filesystem::path& ownDataDir,
                                                      std::string_view language, bool fullFonts,
                                                      core::Logger& log);

    class GameUi {
    public:
        // Needs the GL context. `houses` is Houses_a.rxx, for the flags of the UI atlas (may be empty).
        // Warns and returns nullopt when the renderer cannot be built.
        [[nodiscard]] static std::optional<GameUi>
        create(UiFiles assets, std::span<const data::RxxSprite> houses, core::Logger& log);

        // Fills the atlas's pictures with the ground of every terrain kind: picture n (UiTree::picture) is
        // the tile of `baseTiles[n]`, taken from `tileset` (Tileset.rxx). They are blank until this is
        // called, and one whose tile is missing or not 32 x 32 stays blank.
        void setTerrainPictures(std::span<const data::TerrainBaseTile> baseTiles,
                                std::span<const data::RxxSprite> tileset);

        // Fills the atlas's pictures of the map objects: that of object n is the first frame of
        // `elements[n]`, taken from `trees` (Trees.rxx) and fitted to the picture's square. A stage of a
        // tree is shrunk as much as the full-grown tree it becomes, so a young one looks small. An object
        // with no sprite stays blank.
        void setObjectPictures(std::span<const data::MapElement> elements,
                               std::span<const data::RxxSprite> trees, const sim::TreeRules& treeRules);

        // The UI scale the player chose (DisplaySettings::uiScale); takes effect at the next frameScale().
        void setChosenScale(int scale) noexcept { m_chosenScale = scale; }
        // The scale in force, in percent, for a framebuffer (ui_scale.hpp), the one draw, drawMenu and the
        // cursors use until the next call. Call it once per frame, after the window events.
        [[nodiscard]] int frameScale(platform::FramebufferSize framebuffer);

        // Draws the UI over the whole framebuffer after the world; sets its own viewport. `march` is the
        // direction image of a group march, drawn last. `underPanel` is another tree built from assets(),
        // drawn first, so the panel's windows and overlays cover it.
        void draw(render::Viewport framebuffer, const std::optional<MarchImage>& march = std::nullopt,
                  const ui::UiTree* underPanel = nullptr);
        // The direction image alone, over what is already drawn; for a screen without the match's panel.
        void drawDirectionImage(render::Viewport framebuffer, const MarchImage& march);

        // The minimap image's side in pixels at the current UI scale: 176 logical pixels times the renderer's
        // raster factor (the whole factor at 100, 200, ..., 1 at other scales), so it maps 1:1 onto the
        // pixels the list is drawn at.
        [[nodiscard]] std::int32_t minimapImageSize() const noexcept {
            return kMinimapSize * render::UiRenderer::rasterFactor(m_scale);
        }
        // Hands the minimap image over: `rgba` is side * side pixels, straight alpha, row-major, with side ==
        // minimapImageSize(). Uploaded now; draw() shows it until the next call. A wrong size is ignored.
        void setMinimapImage(std::int32_t side, std::span<const std::uint8_t> rgba);
        // The view rectangle's edges in image pixels (minimapViewEdges), drawn over the image by draw() every
        // frame until the next call.
        void setMinimapView(const MinimapViewEdges& edges);
        // The same edges as UiTree::setMinimapEdges takes them, for a minimap control of another tree.
        [[nodiscard]] std::vector<ui::Box> minimapEdgeBoxes(const MinimapViewEdges& edges) const;

        // Draws the location markers and team lines of `source` over `fitted`, a square picture of the map
        // shown at the current raster factor, with this UI's fonts (content::drawMapPreviewMarkers).
        void drawMapMarkers(content::MapPreviewImage& fitted, const content::MapPreviewImage& source) const;

        // The single map page's preview: one pixel per tile, scaled into the page's square (191 logical
        // pixels times the raster factor) with transparent margins and uploaded to the image slot the
        // minimap uses. It is kept and uploaded again by drawMenu() when the scale changes or a match has
        // used the slot meanwhile.
        void setMenuPreview(content::MapPreviewImage image);

        // The main menu over the whole framebuffer, with this UI's renderer and fonts; the menu is built from
        // assets() and texts().
        void drawMenu(const menu::Menu& menu, render::Viewport framebuffer);
        // Any other widget tree built from assets(), over the whole framebuffer; the caller places it in
        // logical pixels.
        void drawTree(const ui::UiTree& tree, render::Viewport framebuffer);
        // The start-up loading page over the whole framebuffer, laid out for it first.
        void drawLoading(menu::LoadingScreen& screen, render::Viewport framebuffer);
        [[nodiscard]] const ui::UiAssets& assets() const noexcept { return m_panel.tree().assets(); }

        [[nodiscard]] PanelUi& panel() noexcept { return m_panel; }

        // A fresh in-game panel for the next match; the renderer, fonts, texts and cursors stay.
        void resetPanel();

        // Shows `kind` as the window's cursor. The set is built on the first call.
        void showCursor(platform::Window& window, CursorKind kind);

        [[nodiscard]] const data::LocalizedTexts& texts() const noexcept { return m_panel.texts(); }
        [[nodiscard]] const std::vector<std::string>& languageChain() const noexcept {
            return m_languageChain;
        }
        [[nodiscard]] const std::vector<data::LocaleInfo>& languages() const noexcept { return m_languages; }
        // The campaign folders that have a map image, in the order of the atlas slots.
        [[nodiscard]] const std::vector<std::string>& campaignFolders() const noexcept {
            return m_campaignFolders;
        }
        // Whether all font atlases are loaded; fonts are only ever upgraded, as in Remake.
        [[nodiscard]] bool fontsFull() const noexcept { return m_atlasSet == data::FntxAtlasSet::All; }
        // Switches to a language loaded by loadUiLanguage(): texts, chain and, when the font atlases differ,
        // the fonts and their pages. The panel is rebuilt from the new texts. Menus built before must be
        // rebuilt, since their trees point at the fonts.
        void setLanguage(UiLanguage language);
        // The code in use (the first of the chain).
        [[nodiscard]] const std::string& language() const noexcept { return m_languageChain.front(); }
        [[nodiscard]] const render::UiAtlasMap& atlas() const noexcept { return m_renderer.atlas(); }

    private:
        GameUi(render::UiRenderer renderer, UiFiles assets, std::span<const data::RxxSprite> houses);

        void buildCursors(platform::Window& window);
        void setFontPages();
        // The size factor of every cursor: the whole part of the UI scale, so a cursor keeps its size at
        // 100..175 and doubles only from 200. A fractional factor would blur or oversize it.
        [[nodiscard]] int cursorScale() const noexcept { return m_scale / 100; }

        render::UiRenderer m_renderer;
        render::UiDrawList m_list;       // reused every frame
        render::UiDrawList m_cursorList; // the direction image, drawn at cursorScale()
        // On the heap: the widget tree points at the fonts, and GameUi is moved after it is built.
        std::unique_ptr<UiFonts> m_fonts;
        PanelUi m_panel; // holds the texts
        std::vector<std::string> m_languageChain;
        std::vector<data::LocaleInfo> m_languages;
        std::vector<std::string> m_campaignFolders;
        data::FntxAtlasSet m_atlasSet; // of the fonts now loaded
        // The sprites of the cursors, kept until the window exists to build them on the first showCursor.
        std::array<data::RxxSprite, kCursorKindCount> m_cursorSprites;
        std::array<platform::CursorHandle, kCursorKindCount> m_cursors{};
        // The pivots of the direction images (GUI.rxx 511..519), which place them relative to the press
        // point.
        std::array<std::array<std::int32_t, 2>, kMarchSpriteCount> m_marchPivots{};
        bool m_cursorsBuilt = false;
        std::optional<CursorKind> m_shownCursor;
        int m_chosenScale = data::kUiScaleAuto; // the setting
        content::MapPreviewImage m_menuPreview; // the last preview as given, empty: none
        std::int32_t m_menuPreviewSide = 0;     // side it was uploaded at; 0: the slot holds another image
        std::int32_t m_minimapSide = 0;         // side of the image in the renderer, 0: none
        int m_scale = 100; // in force for the last frameScale(); draw and the cursors use it
    };

}
