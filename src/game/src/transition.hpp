#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace kr::game {

    // How a match ended.
    enum class MatchResult : std::uint8_t { Quit, Won, Lost };

    // What a screen's frame asks of the shell; the shell applies it between frames (ADR-0024 "Screens"), so a
    // screen never creates or destroys a screen.
    struct Transition {
        enum class Kind : std::uint8_t { None, StartMission, LoadSave, EndMatch, Quit, ShowError };

        Kind kind = Kind::None;
        MatchResult result = MatchResult::Quit; // EndMatch
        std::filesystem::path path;             // LoadSave
        std::string text;                       // ShowError

        [[nodiscard]] static Transition none() { return {}; }
        [[nodiscard]] static Transition startMission() { return ofKind(Kind::StartMission); }
        [[nodiscard]] static Transition loadSave(std::filesystem::path path) {
            Transition transition = ofKind(Kind::LoadSave);
            transition.path = std::move(path);
            return transition;
        }
        [[nodiscard]] static Transition endMatch(MatchResult result) {
            Transition transition = ofKind(Kind::EndMatch);
            transition.result = result;
            return transition;
        }
        [[nodiscard]] static Transition quit() { return ofKind(Kind::Quit); }
        [[nodiscard]] static Transition showError(std::string text) {
            Transition transition = ofKind(Kind::ShowError);
            transition.text = std::move(text);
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
