#pragma once

#include <kr/data/fntx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/group_march.hpp>
#include <kr/game/panel_layout.hpp>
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

    // Panel backgrounds of the side panel (gui-gameplay-layout.md 1.1; numbers in kr/game/panel_layout.hpp),
    // for a framebuffer `framebufferHeight` pixels tall: sprite 407 at the top, the swords 554 below it when
    // the height is at least 750, and 404 tiled down to the window's bottom.
    void addPanelBackground(render::UiDrawList& list, const render::UiAtlasMap& atlas,
                            std::int32_t framebufferHeight);

    class GameUi {
    public:
        // Needs the GL context. `houses` is Houses_a.rxx, for the flags of the UI atlas (may be empty).
        // Warns and returns nullopt when the renderer cannot be built.
        [[nodiscard]] static std::optional<GameUi> create(UiAssets assets,
                                                          std::span<const data::RxxSprite> houses);

        // Draws the UI over the whole framebuffer after the world; sets its own viewport. `march` is the
        // direction image of a group march, drawn last.
        void draw(render::Viewport framebuffer, const std::optional<MarchImage>& march = std::nullopt);

        // Shows `kind` as the window's cursor. The set is built on the first call.
        void showCursor(platform::Window& window, CursorKind kind);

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

        void buildCursors(platform::Window& window);

        render::UiRenderer m_renderer;
        render::UiDrawList m_list; // reused every frame
        std::array<data::FntxFont, kUiFontCount> m_fonts;
        std::array<std::uint32_t, kUiFontCount> m_fontFirstPage{};
        data::LocalizedTexts m_texts;
        // The sprites of the cursors, kept until the window exists to build them on the first showCursor.
        std::array<data::RxxSprite, kCursorKindCount> m_cursorSprites;
        std::array<platform::CursorHandle, kCursorKindCount> m_cursors{};
        // The pivots of the direction images (GUI.rxx 511..519), which place them relative to the press
        // point.
        std::array<std::array<std::int32_t, 2>, kMarchSpriteCount> m_marchPivots{};
        bool m_cursorsBuilt = false;
        std::optional<CursorKind> m_shownCursor;
    };

}
