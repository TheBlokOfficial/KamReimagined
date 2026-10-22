#pragma once

#include <kr/data/fntx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/game/camera.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/ui_atlas.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/render/ui_renderer.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // The game side of the in-game UI that does not depend on the `ui` module: the files it reads, the side
    // panel's background and the system cursors (ADR-0010 points 4, 7, 11 and 12). The widget tree of U5b
    // takes over the background.

    // Fonts of the UI (gui-fonts.md 2): outline, grey, metal, game and mini .fntx files.
    enum class UiFont : std::uint8_t { Outline, Grey, Metal, Game, Mini, Count };
    inline constexpr std::size_t kUiFontCount = static_cast<std::size_t>(UiFont::Count);

    // What the UI reads from the KaM Remake installation. Without any of the files the game runs without UI.
    struct UiAssets {
        std::vector<data::RxxSprite> gui; // GUI.rxx
        std::array<data::FntxFont, kUiFontCount> fonts;
        data::LocalizedTexts texts;
        std::string language; // the code in use, which is "eng" after an unknown --lang
    };

    // GUI.rxx, locales.txt, text.<language>.libx and the five fonts (all atlases only for a locale that
    // needsFullFonts). Warns on stderr and returns nullopt when a file is missing or broken.
    [[nodiscard]] std::optional<UiAssets> loadUiAssets(const std::filesystem::path& kamDir,
                                                       std::string_view language);

    // Panel backgrounds of the side panel (gui-gameplay-layout.md 1.1), for a window `logicalHeight` logical
    // pixels tall: sprite 407 at the top, the swords 554 below it when the window is at least 750 tall, and
    // 404 tiled down to the window's bottom.
    void addPanelBackground(render::UiDrawList& list, const render::UiAtlasMap& atlas,
                            std::int32_t logicalHeight);

    // System cursors drawn from GUI.rxx (gui-widgets.md 3.2) that this slice uses.
    enum class CursorKind : std::uint8_t {
        Default,
        Scroll0, // up, then clockwise: up-right, right, down-right, down, down-left, left, up-left
        Scroll1,
        Scroll2,
        Scroll3,
        Scroll4,
        Scroll5,
        Scroll6,
        Scroll7,
        Drag,
        Count
    };
    inline constexpr std::size_t kCursorKindCount = static_cast<std::size_t>(CursorKind::Count);

    // The scroll cursor for the edge the pointer is in; Default away from the edges.
    [[nodiscard]] CursorKind edgeScrollCursor(const EdgeScroll& edge) noexcept;

    class GameUi {
    public:
        // Needs the GL context. `houses` is Houses_a.rxx, for the flags of the UI atlas (may be empty).
        // Warns and returns nullopt when the renderer cannot be built.
        [[nodiscard]] static std::optional<GameUi> create(UiAssets assets,
                                                          std::span<const data::RxxSprite> houses);

        // Draws the UI over the whole framebuffer after the world; sets its own viewport.
        void draw(render::Viewport framebuffer, std::int32_t scale);

        // Shows `kind` as the window's cursor. The set is built for `scale` and rebuilt when it changes.
        void showCursor(platform::Window& window, CursorKind kind, std::int32_t scale);

        [[nodiscard]] const data::FntxFont& font(UiFont font) const noexcept {
            return m_fonts[static_cast<std::size_t>(font)];
        }
        // Page id of the font's first atlas in UiDrawList glyphs.
        [[nodiscard]] std::uint32_t fontFirstPage(UiFont font) const noexcept {
            return m_fontFirstPage[static_cast<std::size_t>(font)];
        }
        [[nodiscard]] const data::LocalizedTexts& texts() const noexcept { return m_texts; }
        [[nodiscard]] const render::UiAtlasMap& atlas() const noexcept { return m_renderer.atlas(); }

    private:
        GameUi(render::UiRenderer renderer, UiAssets assets);

        void buildCursors(platform::Window& window, std::int32_t scale);

        render::UiRenderer m_renderer;
        render::UiDrawList m_list; // reused every frame
        std::array<data::FntxFont, kUiFontCount> m_fonts;
        std::array<std::uint32_t, kUiFontCount> m_fontFirstPage{};
        data::LocalizedTexts m_texts;
        // The sprites of the cursors, kept to rebuild them for another scale.
        std::array<data::RxxSprite, kCursorKindCount> m_cursorSprites;
        std::array<platform::CursorHandle, kCursorKindCount> m_cursors{};
        std::int32_t m_cursorScale = 0; // 0: not built yet
        std::optional<CursorKind> m_shownCursor;
    };

}
