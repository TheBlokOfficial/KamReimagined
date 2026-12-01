#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/error_page.hpp>
#include <kr/menu/load_page.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/menu/options_page.hpp>
#include <kr/menu/single_map_page.hpp>
#include <kr/menu/single_player_page.hpp>
#include <kr/platform/input.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace kr::menu {

    // The main menu (ADR-0024): one widget tree, a page panel centred in the window and one class per page.
    // It reports what the player asked for and reads no simulation state.
    class Menu {
    public:
        // `assets` as ui::UiTree takes them (the fonts must outlive the menu); `texts` give the captions.
        // `maps` are listed on the single map page; `importData` gives the location flag colours; `memory` is
        // what the single map page reopens on; display and input are what the options page shows; languages
        // are its language rows.
        Menu(ui::UiAssets assets, const data::LocalizedTexts& texts, const content::MapCatalog& maps,
             const content::ImportData& importData, const data::MenuMemory& memory,
             const data::DisplaySettings& display, const data::InputSettings& input,
             const data::GameplaySettings& gameplay, const data::AudioSettings& audio,
             const LanguageList& languages, std::filesystem::path savesDir,
             std::optional<std::uint64_t> fingerprint);

        // The pages' memory as the player left it; the shell stores it, the menu never touches a file.
        [[nodiscard]] data::MenuMemory memory() const {
            data::MenuMemory memory = m_singleMap.memory();
            memory.lastSave = m_load.lastSave();
            return memory;
        }

        // An in-match save or load: the main Load page selects it next time and memory() reports it.
        void setLastSave(std::string name) { m_load.setLastSave(std::move(name)); }

        // The options page's values as the player left them; the shell applies and stores them.
        [[nodiscard]] const data::DisplaySettings& display() const noexcept { return m_options.display(); }
        [[nodiscard]] const data::InputSettings& input() const noexcept { return m_options.input(); }
        [[nodiscard]] const data::GameplaySettings& gameplay() const noexcept { return m_options.gameplay(); }
        [[nodiscard]] const data::AudioSettings& audio() const noexcept { return m_options.audio(); }
        // The language the player picked (or the one in use); the shell stores it.
        [[nodiscard]] const std::string& language() const noexcept { return m_options.language(); }

        // One frame: places the page for `framebuffer`, then reads the mouse from `input`. With the UI scale
        // `framebuffer` is the logical size (framebuffer / scale) and the pointer, in framebuffer pixels, is
        // divided by `scale`.
        [[nodiscard]] MenuRequest update(const platform::Input& input, platform::FramebufferSize framebuffer,
                                         int scale = 1);

        // The click sound of the buttons pressed in the last frames, once; the shell plays it.
        [[nodiscard]] ui::ClickSound takeClickSound() noexcept {
            return std::exchange(m_clickSound, ui::ClickSound::None);
        }

        void draw(render::UiDrawList& list, int windowHeight) const { m_tree.draw(list, windowHeight); }

        // The page the shell shows for one frame before it builds a match.
        void showLoading() { show(Page::Loading); }
        // The same with another title (TX 316 for a language switch).
        void showLoading(std::string title) {
            m_tree.control(m_loadingLabel).text = std::move(title);
            show(Page::Loading);
        }

        // A menu rebuilt for a language switch lands back on the Options page.
        void showOptions() { show(Page::Options); }

        // The error page with text: a match could not be built.
        void showError(std::string text) {
            m_error.setMessage(m_tree, std::move(text));
            show(Page::Error);
        }

        // The menu outlives a match: when one ends the player lands on the single player page.
        void onMatchEnded() { show(Page::SinglePlayer); }

    private:
        enum class Page : std::uint8_t {
            Main,
            SinglePlayer,
            SingleMap,
            Options,
            Loading,
            Error,
            Load,
            Count
        };

        void show(Page page);

        ui::UiTree m_tree;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_loadingLabel = ui::kNoControl;
        std::array<ui::ControlId, static_cast<std::size_t>(Page::Count)> m_pages{};
        Page m_current = Page::Main;
        MainPage m_main;
        SinglePlayerPage m_single;
        SingleMapPage m_singleMap;
        OptionsPage m_options;
        ErrorPage m_error;
        LoadPage m_load;
    };

}
