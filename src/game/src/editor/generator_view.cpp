#include "generator_view.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        constexpr int kSliderHeight = 40; // with its caption
        constexpr int kSizeY = 44;
        constexpr int kTeamsLabelY = 90;
        constexpr int kTeamsY = 106;
        constexpr int kSeedLabelY = 134;
        constexpr int kSeedY = 150;
        constexpr int kPinY = 174;
        constexpr int kGenerateY = 200;
        constexpr int kStatusY = 236;
        constexpr int kStatusHeight = 100;
        constexpr int kLabelHeight = 14;
        constexpr int kFieldHeight = 20;
        constexpr int kTeamSize = 21;
        constexpr int kTeamWidth = 32;
        constexpr int kSizeThumb = 32; // three digits
        constexpr std::array<std::int32_t, 4> kTeamCounts{0, 2, 3, 4};
        constexpr std::size_t kSeedLength = 18;
        constexpr std::uint64_t kDrawnSeeds = 1'000'000; // short enough to read out
        constexpr std::size_t kListedFailures = 2;

        std::uint64_t drawSeed() {
            const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
            return static_cast<std::uint64_t>(now) % kDrawnSeeds;
        }

        // The generator's reasons are written for its report; this says one in the player's language, and
        // nothing for one it does not know, which only the log then has.
        std::string describe(std::string_view failure, const data::LocalizedTexts& texts) {
            using Pair = std::pair<std::string_view, std::uint32_t>;
            // Whatever stops the plan of a map is a want of room for what it has to hold, so those come
            // first, before the resource their sentence may name.
            constexpr std::array<Pair, 13> kKinds{{{"stage ", data::kTextEditorGenNoRoom},
                                                   {"refused", data::kTextEditorGenNoRoom},
                                                   {"no plan", data::kTextEditorGenNoRoom},
                                                   {"cannot walk", data::kTextEditorGenCutOff},
                                                   {"no place for", data::kTextEditorGenNoRoom},
                                                   {"buildable", data::kTextEditorGenNoRoom},
                                                   {"soil", data::kTextEditorGenSoil},
                                                   {"timber", data::kTextEditorGenTimber},
                                                   {"iron_mine", data::kTextEditorGenIronMines},
                                                   {"gold_mine", data::kTextEditorGenGoldMines},
                                                   {": stone", data::kTextEditorGenStone},
                                                   {": coal", data::kTextEditorGenCoal},
                                                   {": iron", data::kTextEditorGenIron}}};
            std::string who;
            constexpr std::string_view kPlayer = "player ";
            if (failure.starts_with(kPlayer)) {
                const std::size_t end = failure.find_first_not_of("0123456789", kPlayer.size());
                who = texts.text(data::kTextEditorGenPlayer,
                                 std::string(failure.substr(kPlayer.size(), end - kPlayer.size()))) +
                      ": ";
            }
            for (const auto& [mark, text] : kKinds) {
                if (failure.find(mark) != std::string_view::npos) {
                    return who + texts.text(text);
                }
            }
            if (failure.find(": gold") != std::string_view::npos) {
                return who + texts.text(data::kTextEditorGenGold);
            }
            return {};
        }

    }

    GeneratorView::GeneratorView(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts,
                                 const GeneratorSources& sources)
        : m_texts(texts), m_sim(sources.sim), m_import(sources.import), m_log(sources.log),
          m_numbers(mapgen::loadGeneratorNumbers(sources.dataDir)) {
        if (!m_numbers.ok()) {
            m_log.log(core::LogLevel::Error, "{}", m_numbers.error);
            m_status = texts.text(data::kTextEditorGenNone);
        }
        m_settings.seed = drawSeed();
        m_settings.size = mapgen::recommendedEdge(m_settings.players, m_numbers.numbers);

        m_root = tree.addPanel({0, 0, ui::kSidePageWidth, kStatusY + kStatusHeight}, parent);
        m_form = tree.addPanel({0, 0, ui::kSidePageWidth, kStatusY}, m_root);
        m_players = tree.addTrackBar({0, 0, ui::kSidePageWidth, kSliderHeight},
                                     mapgen::kMaxPlayers - mapgen::kMinPlayers, m_form);
        tree.control(m_players).text = texts.text(data::kTextEditorGenPlayers);
        m_size = tree.addTrackBar({0, kSizeY, ui::kSidePageWidth, kSliderHeight},
                                  m_numbers.numbers.maxEdge - m_numbers.numbers.minEdge, m_form);
        tree.control(m_size).text = texts.text(data::kTextEditorResize);
        tree.control(m_size).thumbWidth = kSizeThumb;
        tree.addLabel({0, kTeamsLabelY, ui::kSidePageWidth, kLabelHeight},
                      texts.text(data::kTextEditorGenTeams), ui::FontId::Grey, m_form);
        for (int i = 0; i < kTeamChoices; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const ui::ControlId field = tree.addFlatButton(
                {i * ui::kSidePageIconStepX, kTeamsY, kTeamWidth, kTeamSize}, render::kNoUiSprite, m_form);
            tree.control(field).text = i == 0 ? "-" : std::to_string(kTeamCounts[index]);
            tree.control(field).font = ui::FontId::Grey;
            tree.control(field).hint =
                i == 0 ? texts.text(data::kTextEditorGenFreeForAll) : texts.text(data::kTextEditorGenTeams);
            m_teams[index] = field;
        }
        tree.addLabel({0, kSeedLabelY, ui::kSidePageWidth, kLabelHeight},
                      texts.text(data::kTextEditorGenSeed), ui::FontId::Grey, m_form);
        m_seed = tree.addEdit({0, kSeedY, ui::kSidePageWidth, kFieldHeight}, m_form);
        tree.setEditLimits(m_seed, kSeedLength, ui::AllowedChars::Digits);
        m_pin = tree.addCheckbox({0, kPinY, ui::kSidePageWidth, kFieldHeight},
                                 texts.text(data::kTextEditorGenPin), m_form);
        m_generate = tree.addGameButton({0, kGenerateY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                        texts.text(data::kTextEditorGenRun), m_form);
        m_statusLabel = tree.addLabel({0, kStatusY, ui::kSidePageWidth, kStatusHeight}, {}, ui::FontId::Grey,
                                      m_root, ui::TextAlign::Center);
        tree.control(m_statusLabel).wrap = true;

        m_question =
            tree.addLabel({0, 0, ui::kSidePageWidth, kSeedLabelY}, texts.text(data::kTextEditorGenAsk),
                          ui::FontId::Grey, m_root, ui::TextAlign::Center);
        tree.control(m_question).wrap = true;
        m_yes = tree.addGameButton({0, kSeedLabelY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                   texts.text(data::kTextEditorGenRun), m_root);
        m_back = tree.addGameButton(
            {0, kSeedLabelY + ui::kSidePageButtonStep, ui::kSidePageWidth, ui::kSidePageButtonHeight},
            texts.text(kMenuGoBackText), m_root);
        refresh(tree);
    }

    void GeneratorView::handle(const ui::UiUpdate& update, const ui::UiTree& tree, EditorSession& session) {
        if (generating()) {
            return;
        }
        // A seed the player types is one they want.
        if (const std::string& text = tree.editText(m_seed); !m_writeSeed && text != m_seedText) {
            m_seedText = text;
            m_pinned = true;
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_players) {
                m_settings.players = mapgen::kMinPlayers + change.value;
                m_settings.size = mapgen::recommendedEdge(m_settings.players, m_numbers.numbers);
                if (m_settings.teams > m_settings.players) {
                    m_settings.teams = 0;
                }
            } else if (change.control == m_size) {
                // A size too small for the players falls to the smallest they fit on.
                m_settings.size = std::max(m_numbers.numbers.minEdge + change.value,
                                           mapgen::smallestEdge(m_settings.players, m_numbers.numbers));
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_pin) {
                m_pinned = change.checked;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            const auto team = std::ranges::find(m_teams, click.control);
            if (team != m_teams.end()) {
                m_settings.teams = kTeamCounts[static_cast<std::size_t>(team - m_teams.begin())];
            } else if (click.control == m_generate && !m_asking) {
                // A new map nobody has touched has nothing to lose.
                const mapdoc::EditorDocument& document = session.document;
                if (!session.mapPath.empty() || document.unsaved() || document.canUndo() ||
                    document.canRedo()) {
                    m_asking = true;
                } else {
                    start(tree);
                }
            } else if (click.control == m_yes && m_asking) {
                m_asking = false;
                start(tree);
            } else if (click.control == m_back) {
                m_asking = false;
            }
        }
    }

    void GeneratorView::start(const ui::UiTree& tree) {
        const std::string& text = tree.editText(m_seed);
        std::uint64_t typed = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), typed);
        if (!m_pinned) {
            m_settings.seed = drawSeed();
        } else if (error == std::errc{}) {
            m_settings.seed = typed;
        }
        m_writeSeed = true;
        m_status = m_texts.text(data::kTextEditorGenRunning);

        m_run = std::make_unique<Run>();
        Run* run = m_run.get();
        const mapgen::GeneratorRules rules{.sim = m_sim, .import = m_import, .numbers = m_numbers.numbers};
        run->thread = std::jthread([run, rules, settings = m_settings] {
            run->result = mapgen::generate(settings, rules);
            run->done.store(true, std::memory_order_release);
        });
    }

    void GeneratorView::finish(EditorSession& session) {
        if (!m_run || !m_run->done.load(std::memory_order_acquire)) {
            return;
        }
        mapgen::GenerateResult result = std::move(m_run->result);
        m_run.reset();
        for (const std::string& failure : result.report.failures) {
            m_log.log(core::LogLevel::Warning, "map generator, seed {}: {}", m_settings.seed, failure);
        }
        for (const std::string& failure : result.report.planFailures) {
            m_log.log(core::LogLevel::Info, "map generator, seed {}: plan: {}", m_settings.seed, failure);
        }
        m_status = outcome(result);
        if (!result.map) {
            return;
        }
        m_log.log(core::LogLevel::Info, "map generator: seed {}, {} players, {} teams, size {}",
                  m_settings.seed, m_settings.players, m_settings.teams, result.report.size);
        if (const std::optional<mapdoc::Change> change =
                session.document.replaceMap(std::move(*result.map))) {
            session.apply(*change);
        }
    }

    void GeneratorView::script(const EditorShow& show, ui::UiTree& tree, EditorSession& session) {
        refresh(tree); // the seed field holds its first text, so that another one counts as typed
        const auto press = [](ui::ControlId id) {
            ui::UiClick click;
            click.control = id;
            return click;
        };
        const auto pressAlone = [&](ui::ControlId id) {
            ui::UiUpdate update;
            update.clicks.push_back(press(id));
            handle(update, tree, session);
        };
        const mapgen::GeneratorNumbers& numbers = m_numbers.numbers;
        ui::UiUpdate settings;
        std::int32_t players = m_settings.players;
        if (show.players) {
            players = std::clamp<std::int32_t>(*show.players, mapgen::kMinPlayers, mapgen::kMaxPlayers);
            settings.changes.push_back({m_players, players - mapgen::kMinPlayers});
        }
        if (show.mapSize) {
            const std::int32_t edge = std::clamp(*show.mapSize, numbers.minEdge, numbers.maxEdge);
            settings.changes.push_back({m_size, edge - numbers.minEdge});
        }
        for (std::size_t i = 0; i < m_teams.size(); ++i) {
            if (show.teams == kTeamCounts[i] && kTeamCounts[i] <= players) {
                settings.clicks.push_back(press(m_teams[i]));
            }
        }
        if (show.seed) {
            tree.setEditText(m_seed, std::to_string(*show.seed));
        }
        handle(settings, tree, session);

        if (!show.generate || !m_numbers.ok()) {
            return;
        }
        pressAlone(m_generate);
        if (m_asking && show.confirm) {
            pressAlone(m_yes);
        }
        if (m_run) {
            m_run->thread.join();
            finish(session);
        }
    }

    std::string GeneratorView::outcome(const mapgen::GenerateResult& result) const {
        if (result.map && result.accepted) {
            return m_texts.text(data::kTextEditorGenDone);
        }
        std::string message =
            m_texts.text(result.map ? data::kTextEditorGenFlawed : data::kTextEditorGenNone);
        // A reason may take two lines, and more than these would run under the buttons below the page. The
        // log has them all.
        std::vector<std::string> reasons;
        for (const std::string& failure : result.report.failures) {
            const std::string reason = describe(failure, m_texts);
            if (reasons.size() < kListedFailures && !reason.empty() &&
                std::ranges::find(reasons, reason) == reasons.end()) {
                reasons.push_back(reason);
                message += "\n" + reason;
            }
        }
        return message;
    }

    bool GeneratorView::escape() noexcept {
        return std::exchange(m_asking, false);
    }

    void GeneratorView::refresh(ui::UiTree& tree) {
        const mapgen::GeneratorNumbers& numbers = m_numbers.numbers;
        const bool idle = !generating();
        tree.control(m_form).visible = !m_asking;
        tree.control(m_statusLabel).visible = !m_asking;
        for (const ui::ControlId id : {m_question, m_yes, m_back}) {
            tree.control(id).visible = m_asking;
        }
        ui::Control& players = tree.control(m_players);
        players.value = m_settings.players - mapgen::kMinPlayers;
        players.thumbText = std::to_string(m_settings.players);
        players.enabled = idle;
        ui::Control& size = tree.control(m_size);
        size.value = m_settings.size - numbers.minEdge;
        size.thumbText = std::to_string(m_settings.size);
        size.enabled = idle;
        for (std::size_t i = 0; i < m_teams.size(); ++i) {
            tree.control(m_teams[i]).down = m_settings.teams == kTeamCounts[i];
            tree.control(m_teams[i]).enabled = idle && kTeamCounts[i] <= m_settings.players;
        }
        if (std::exchange(m_writeSeed, false)) {
            m_seedText = std::to_string(m_settings.seed);
            tree.setEditText(m_seed, m_seedText);
        }
        tree.control(m_seed).enabled = idle;
        tree.control(m_pin).enabled = idle;
        tree.control(m_pin).value = m_pinned ? 1 : 0;
        tree.control(m_generate).enabled = idle && m_numbers.ok();
        tree.control(m_statusLabel).text = m_status;
    }

}
