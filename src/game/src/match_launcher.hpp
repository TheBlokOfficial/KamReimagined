#pragma once

#include "game_session.hpp"
#include "game_ui.hpp"
#include "guest_start.hpp"
#include "match_origin.hpp"
#include "match_screen.hpp"
#include "sound_director.hpp"
#include "startup_assets.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/match_request.hpp>
#include <kr/content/save_file.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/menu/menu.hpp>
#include <kr/net/message.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace kr::game {

    // A new match from a map or a generated world. A request of origin CommandLine is neither saved nor
    // restartable; one of origin Lobby keeps the seed the room gave it and runs on this machine alone.
    struct FromMap {
        content::MatchRequest request;
        MatchOrigin origin = MatchOrigin::Menu;
        std::optional<menu::CampaignRef> campaign{};
    };
    // Continues the save at `path`.
    struct FromSave {
        std::filesystem::path path;
        MatchOrigin origin = MatchOrigin::Menu;
    };
    // The developer's scenario file, started from the command line; never saved.
    struct FromScenario {
        std::filesystem::path path;
    };
    // The hosted lobby's start: the room's request and MatchStart, and the save it resumes, if any.
    struct FromLobby {
        content::MatchRequest request;
        net::MatchStart start;
        std::optional<host::LobbySave> save;
        bool remoteHumans = false; // players of other machines; the developer's test guest does not count
    };
    // A guest's side of a network start, loaded from the host's snapshot.
    struct AsGuest {
        GuestMatch match;
        net::MatchStart start;
        GameSession::GuestLink link; // borrowed by the match for as long as it lives
        // The human hands nobody took when the host resumed a save, kept in this guest's saves.
        decltype(content::SaveNetMatch::hands) absentHands;
    };
    using MatchSource = std::variant<FromMap, FromSave, FromScenario, FromLobby, AsGuest>;

    // What a match is built from and borrows, owned by the caller, which outlives the launcher and the
    // screens it builds.
    struct LaunchContext {
        const StartupAssets& assets;
        const RunPaths& paths; // the map and campaign folders absolute
        std::optional<std::uint64_t> rulesFingerprint;
        render::TerrainRenderer& terrain;
        render::WorldSpriteLayer* sprites; // may be null
        core::Logger& log;
        SoundDirector* sound; // null: silent run or no sound bank
        platform::Window& window;
        platform::Clock& clock;
        TitleStats& title;
        GameUi* ui; // null: a UI file is missing
        // scenarioPath, matchSeed, hand, terrainEditor, mapSeed, smoothUnits, gizmo, gizmoLayers, camera and
        // playerBuild are read.
        const ApplicationOptions& options;
        data::Settings& settings; // live
    };

    // A built match, or why there is none.
    struct Launched {
        std::unique_ptr<MatchScreen> screen; // null: failed
        std::string pageText;                // the error page's text
        // A hosted start that failed: the caller aborts it for every player.
        std::optional<net::StartFailedReason> startFailure;
        // A hosted start: the snapshot the caller gives its router to send.
        std::optional<net::MatchSnapshot> wire;
        std::uint32_t inputDelay = 1; // the session's, in ticks
    };

    // Builds matches and their screens. It talks to no network: what the network side knows comes in with
    // the source, and what it has to do goes out in Launched.
    class MatchLauncher {
    public:
        explicit MatchLauncher(LaunchContext context);
        // Builds the match of `source`; the screen is not on any stack yet. Failures are logged and
        // returned, never thrown. Every new match prints its seed to stdout.
        [[nodiscard]] Launched launch(MatchSource source);

    private:
        // What every kind of start hands to enter().
        struct Build;
        struct RequestedStart;

        [[nodiscard]] Launched from(FromMap source);
        [[nodiscard]] Launched from(FromSave source);
        [[nodiscard]] Launched from(FromScenario source);
        [[nodiscard]] Launched from(FromLobby source);
        [[nodiscard]] Launched from(AsGuest source);
        [[nodiscard]] Launched fromRequest(RequestedStart start);
        // The part all starts share: colours, session, input, screen.
        [[nodiscard]] std::unique_ptr<MatchScreen> enter(Build build);
        // The libx texts beside the map file mapPath in the UI language; empty without a path or a UI.
        [[nodiscard]] data::LocalizedTexts missionTexts(const std::string& mapPath) const;
        void printSeed(std::uint64_t seed, bool fromLobby) const;
        void logNotes(const std::vector<std::string>& notes) const;

        LaunchContext m_context;
    };

    // The seed, hand and Restart of a match built from a request.
    struct StartChoices {
        content::MatchRequest request;                // as the match is assembled from
        std::optional<content::MatchRequest> restart; // what Restart asks for; none: no button
    };
    // Seed: cliSeed unless fromLobby, else the request's, else drawSeed() unless resuming a save
    // (savedStart). Hand: the request's, else cliHand. restart: the request with seed 0 and no --hand, for a
    // menu start of at most one human, not a save.
    [[nodiscard]] StartChoices resolveStart(content::MatchRequest request, bool fromMenu, bool fromLobby,
                                            bool savedStart, std::optional<std::uint64_t> cliSeed,
                                            std::optional<std::uint8_t> cliHand,
                                            const std::function<std::uint64_t()>& drawSeed);

    // Whether the development terrain editor accepts edits: it was asked for (`flag`), no other machine is
    // in the match (`guest`, `startSlots` of a hosted start, 0 without one) and the input delay is 1 tick.
    [[nodiscard]] bool terrainEditorAllowed(bool flag, bool guest, std::size_t startSlots,
                                            std::uint32_t inputDelay);

    // Whether this match may have debug layers: they were asked for (`flag`), this is a developer build and
    // no other machine is in the match (`guest`, `startSlots` of a hosted start, 0 without one). They show
    // what the fog hides, so no player of a shared match may have them.
    [[nodiscard]] bool gizmoAllowed(bool flag, bool playerBuild, bool guest, std::size_t startSlots);

    // What a new match's saves record about how it was started.
    struct TemplateInput {
        std::uint64_t fingerprint = 0;
        std::string mapName;
        std::string mapPath; // as saves store it (storeMapPath())
        content::MissionMode mode = content::MissionMode::Build;
        std::uint8_t localHand = 0;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors{};
        data::SavedTerrainLook look;
        std::uint64_t seed = 0;
        std::optional<menu::CampaignRef> campaign{}; // empty outside a campaign mission
        // The human hands nobody took when the host resumed a multiplayer save; empty for any other start.
        decltype(content::SaveNetMatch::hands) absentHands{};
    };
    // The save template of a match, as it is before anything was played.
    [[nodiscard]] content::SaveFile makeSaveTemplate(const TemplateInput& input);

    // A platform random draw, for seeds nobody chose.
    [[nodiscard]] std::uint64_t drawPlatformEntropy();

    inline constexpr std::string_view kLobbySaveExtension = ".krsave";
    // The file of the multiplayer save `name`, a UTF-8 stem as the room names it, in `directory`.
    [[nodiscard]] std::filesystem::path lobbySavePath(const std::filesystem::path& directory,
                                                      const std::string& name);
    // Why a player could not load a network start, as the log and the lobby's chat line word it.
    [[nodiscard]] std::string_view startFailureText(net::StartFailedReason reason);

}
