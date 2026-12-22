#pragma once

#include <kr/content/match_request.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace kr::game {

    // How a match ended.
    enum class MatchResult : std::uint8_t { Quit, Won, Lost };

    // What a screen's frame asks for; ScreenFlow applies it between frames, so a screen never creates or
    // destroys a screen.
    struct Transition {
        enum class Kind : std::uint8_t {
            None,
            StartMission,
            LoadSave,
            EndMatch,
            Restart,
            Quit,
            ShowError,
            ReturnToLobby,
            OpenEditor,
            OpenEditorMap,
            CloseEditor,
            PlayMap
        };

        Kind kind = Kind::None;
        MatchResult result = MatchResult::Quit;       // EndMatch
        bool toCampaign = false;                      // EndMatch: the results Continue of a campaign mission
        std::filesystem::path path;                   // LoadSave, Restart of a loaded match
        std::optional<content::MatchRequest> request; // PlayMap, Restart of a match built from a request
        std::string text;                             // ShowError
        net::ReturnToLobby notice;                    // ReturnToLobby
        menu::EditorSource editor;                    // OpenEditor, OpenEditorMap
        bool mapsSaved = false;                       // CloseEditor

        // The network session ended the match, not the player.
        [[nodiscard]] bool fromSession() const noexcept {
            return kind == Kind::ReturnToLobby || kind == Kind::ShowError;
        }

        [[nodiscard]] static Transition none() { return {}; }
        [[nodiscard]] static Transition startMission() { return ofKind(Kind::StartMission); }
        [[nodiscard]] static Transition loadSave(std::filesystem::path path) {
            Transition transition = ofKind(Kind::LoadSave);
            transition.path = std::move(path);
            return transition;
        }
        [[nodiscard]] static Transition endMatch(MatchResult result, bool toCampaign = false) {
            Transition transition = ofKind(Kind::EndMatch);
            transition.result = result;
            transition.toCampaign = toCampaign;
            return transition;
        }
        // Starts the match again from its request. The seed is reset so the shell draws a fresh one.
        [[nodiscard]] static Transition restart(content::MatchRequest request) {
            Transition transition = ofKind(Kind::Restart);
            request.seed = 0;
            transition.request = std::move(request);
            return transition;
        }
        // Starts the match again as the save at `path`.
        [[nodiscard]] static Transition restart(std::filesystem::path path) {
            Transition transition = ofKind(Kind::Restart);
            transition.path = std::move(path);
            return transition;
        }
        [[nodiscard]] static Transition quit() { return ofKind(Kind::Quit); }
        [[nodiscard]] static Transition showError(std::string text) {
            Transition transition = ofKind(Kind::ShowError);
            transition.text = std::move(text);
            return transition;
        }
        // The match goes back to the lobby room; `notice` names the save the host wrote for it, if any.
        [[nodiscard]] static Transition returnToLobby(net::ReturnToLobby notice) {
            Transition transition = ofKind(Kind::ReturnToLobby);
            transition.notice = std::move(notice);
            return transition;
        }

        // Opens the map editor over the screen that asked, behind that screen's loading page.
        [[nodiscard]] static Transition openEditor(menu::EditorSource source) {
            Transition transition = ofKind(Kind::OpenEditor);
            transition.editor = std::move(source);
            return transition;
        }
        // The editor on top asks for another map in place of its own.
        [[nodiscard]] static Transition openEditorMap(menu::EditorSource source) {
            Transition transition = ofKind(Kind::OpenEditorMap);
            transition.editor = std::move(source);
            return transition;
        }
        // Closes the editor, uncovering the screen below as it was left. With `mapsSaved` the lists of
        // installed maps are read again.
        [[nodiscard]] static Transition closeEditor(bool mapsSaved = false) {
            Transition transition = ofKind(Kind::CloseEditor);
            transition.mapsSaved = mapsSaved;
            return transition;
        }
        // Plays `request` as a match above the editor, which every end of that match returns to. A seed of
        // 0 is drawn by the launch.
        [[nodiscard]] static Transition playMap(content::MatchRequest request) {
            Transition transition = ofKind(Kind::PlayMap);
            transition.request = std::move(request);
            return transition;
        }

    private:
        [[nodiscard]] static Transition ofKind(Kind kind) {
            Transition transition;
            transition.kind = kind;
            return transition;
        }
    };

}
