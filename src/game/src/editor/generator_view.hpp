#pragma once

#include "editor_page.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/game/application.hpp>
#include <kr/mapgen/generate.hpp>

#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace kr::game {

    // What the Generator page reads; the references outlive the page.
    struct GeneratorSources {
        const content::SimData& sim;
        const content::ImportData& import;
        std::filesystem::path dataDir; // holds mapgen/generator.json
        core::Logger& log;
    };

    // The body of the Generator sub-tab: the settings, the button that generates a map on a worker thread,
    // the question before a map with content is replaced, and what came of the last run. While a run is
    // under way the editor must take no edits and call finish() every frame. Destroying the view waits for
    // the run and drops its result.
    class GeneratorView {
    public:
        GeneratorView(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts,
                      const GeneratorSources& sources);

        void show(ui::UiTree& tree, bool shown) { tree.control(m_root).visible = shown; }
        void handle(const ui::UiUpdate& update, const ui::UiTree& tree, EditorSession& session);
        void refresh(ui::UiTree& tree);
        [[nodiscard]] bool generating() const noexcept { return m_run != nullptr; }
        // Puts the map of an ended run into the editor as one undo step.
        void finish(EditorSession& session);
        // Works the controls as `show` says, through handle(), and waits for a run it starts and puts its map
        // in; for a scripted editor.
        void script(const EditorShow& show, ui::UiTree& tree, EditorSession& session);
        // Takes the question back; false when none was asked.
        bool escape() noexcept;
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const { return tree.focusedEdit() == m_seed; }

    private:
        struct Run {
            mapgen::GenerateResult result;
            std::atomic<bool> done{false};
            std::jthread thread; // last: joined before what it writes to goes
        };

        static constexpr int kTeamChoices = 4;

        void start(const ui::UiTree& tree);
        [[nodiscard]] std::string outcome(const mapgen::GenerateResult& result) const;

        const data::LocalizedTexts& m_texts;
        const content::SimData& m_sim;
        const content::ImportData& m_import;
        core::Logger& m_log;
        mapgen::NumbersResult m_numbers;
        mapgen::GeneratorSettings m_settings; // size is always set here
        bool m_pinned = false;
        bool m_asking = false;
        std::string m_seedText; // of the field as the view last saw it
        bool m_writeSeed = true;
        std::string m_status;

        ui::ControlId m_root = ui::kNoControl;
        ui::ControlId m_form = ui::kNoControl;
        ui::ControlId m_players = ui::kNoControl;
        ui::ControlId m_size = ui::kNoControl;
        std::array<ui::ControlId, kTeamChoices> m_teams{};
        ui::ControlId m_seed = ui::kNoControl;
        ui::ControlId m_pin = ui::kNoControl;
        ui::ControlId m_generate = ui::kNoControl;
        ui::ControlId m_statusLabel = ui::kNoControl;
        ui::ControlId m_question = ui::kNoControl;
        ui::ControlId m_yes = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;

        std::unique_ptr<Run> m_run; // last: the worker reads m_numbers
    };

}
