#pragma once

#include <kr/content/save_file.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/camera.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace kr::game {

    class GameSession;

    // What the saves of a match changed outside it, for the owner of the menu and the lobby to apply.
    struct SaveEvents {
        std::optional<std::string> lastSaveName; // a hand-made save of a local match
        bool lobbySavesChanged = false;          // a network match wrote a save
    };

    // Fills the network part of a save from the match's `start`: map identity, speed, `stateHash` and one
    // row per human hand, in slot order, appended after the rows `match` already holds. `inMatch` says for
    // a hand whether its player is still playing.
    void fillNetMatch(content::SaveNetMatch& match, const net::MatchStart& start, std::uint64_t stateHash,
                      const std::function<bool(std::uint8_t hand)>& inMatch);

    // Writes the save files of one match and collects what they changed outside it. A network match
    // (GameSession::isNetworkMatch()) saves into `savesMpDir`, a local one into `savesDir`.
    class MatchSaver {
    public:
        // `saveTemplate` holds the header and session every save of the match starts from, including the
        // rows of saved hands nobody took at a resume. Empty: the match is not saved, only diagnosed, from
        // `diagnosticBase`, which is unused otherwise. `gameplay` and `log` outlive the saver.
        MatchSaver(std::optional<content::SaveFile> saveTemplate, content::SaveFile diagnosticBase,
                   std::filesystem::path savesDir, std::filesystem::path savesMpDir,
                   const data::GameplaySettings& gameplay, core::Logger& log);

        // Whether the match has a save template.
        [[nodiscard]] bool canSave() const noexcept;
        [[nodiscard]] const std::filesystem::path& directory(const GameSession& session) const noexcept;
        // The template's last hand-made save; empty without one.
        [[nodiscard]] std::string lastSaveName() const;
        // Writes the match as `<directory>/<name>.krsave`; false when the match is not saved or the write
        // failed (logged). Seals the session's intents in flight into its world first
        // (GameSession::sealForSave()).
        [[nodiscard]] bool saveAs(const std::string& name, GameSession& session, const Camera& camera);
        // Writes the match as the newest autosave, sealing it like saveAs(). Nothing when the match is not
        // saved or `gameplay.autosave` is off at the time of the call; a failed write is logged.
        void autosave(GameSession& session, const Camera& camera);
        // Writes the match as the diagnostic save of the desync at `desyncTick` into `savesDir`, for a
        // network match too, and logs where, or why it failed; the file's path, empty on failure. The world
        // is saved as it stands, unsealed, so its state is the one the last tick's hash described.
        [[nodiscard]] std::string writeDiagnostic(std::uint64_t desyncTick, const GameSession& session,
                                                  const Camera& camera);
        // The events of the writes since the last call.
        [[nodiscard]] SaveEvents takeEvents() noexcept;

    private:
        // The template as the running match is now, sealed first. Needs canSave().
        [[nodiscard]] content::SaveFile currentSave(GameSession& session, const Camera& camera) const;

        std::optional<content::SaveFile> m_saveTemplate;
        content::SaveFile m_diagnosticBase;
        std::filesystem::path m_savesDir;
        std::filesystem::path m_savesMpDir;
        const data::GameplaySettings& m_gameplay; // not owned; read at call time
        core::Logger& m_log;                      // not owned
        SaveEvents m_events;
    };

}
