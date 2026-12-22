# match-launcher (slice f)

**Goal.** `MatchLauncher` replaces `startMatch`, `loadMatch`, `startGuestMatch`'s build half and `enterMatch`. Same
states, same saves, no network calls inside it.
**Depends on.** [match-saver](match-saver.md). Line numbers are of `4f8a3d99`.
**Design.** [screen-contract.md](../../design/screen-contract.md) section 6.
**Size.** read ~1000 / write ~900 (most of it moved code).

## Files to change

New: `src/game/src/match_launcher.hpp/.cpp`, `tests/game/match_launcher_test.cpp`. Changed: `shell.hpp/.cpp`,
`screen_flow.hpp/.cpp`, `screen_flow_test.cpp`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt:335`.

## Public signatures

```cpp
struct FromMap {
    content::MatchRequest request; MatchOrigin origin; std::optional<menu::CampaignRef> campaign;
};
struct FromSave { std::filesystem::path path; MatchOrigin origin; };
struct FromScenario { std::filesystem::path path; };
struct FromLobby {
    content::MatchRequest request; net::MatchStart start; std::optional<host::LobbySave> save;
    bool remoteHumans;   // players of other machines; the developer's test guest does not count
};
struct AsGuest {
    GuestMatch match; net::MatchStart start; GameSession::GuestLink link;
    decltype(content::SaveNetMatch::hands) absentHands;
};
using MatchSource = std::variant<FromMap, FromSave, FromScenario, FromLobby, AsGuest>;

struct LaunchContext {   // borrowed from Shell, which outlives the launcher
    const StartupAssets& assets; const RunPaths& paths; std::optional<std::uint64_t> rulesFingerprint;
    render::TerrainRenderer& terrain; render::WorldSpriteLayer* sprites; core::Logger& log; SoundDirector* sound;
    platform::Window& window; platform::Clock& clock; TitleStats& title; GameUi* ui;
    const ApplicationOptions& options;   // scenarioPath, matchSeed, hand, terrainEditor, mapSeed, smoothUnits
    data::Settings& settings;            // live
};
struct Launched {
    std::unique_ptr<MatchScreen> screen;                  // null: failed
    std::string pageText;                                 // the error page's text
    std::optional<net::StartFailedReason> startFailure;   // a hosted start: Shell aborts it
    std::optional<net::MatchSnapshot> wire;               // a hosted start: Shell gives it to the router
    std::uint32_t inputDelay = 1;
};
class MatchLauncher {
public:
    explicit MatchLauncher(LaunchContext context);
    [[nodiscard]] Launched launch(MatchSource source);
};

// Pure rules, tested without GL.
struct StartChoices { content::MatchRequest request; std::optional<content::MatchRequest> restart; };
// Seed: cliSeed unless fromLobby, else the request's, else drawSeed() unless resuming a save. Hand: the request's,
// else cliHand. restart: the request with seed 0 and no --hand, for a menu start of at most one human, not a save.
[[nodiscard]] StartChoices resolveStart(content::MatchRequest request, bool fromMenu, bool fromLobby, bool savedStart,
                                        std::optional<std::uint64_t> cliSeed, std::optional<std::uint8_t> cliHand,
                                        const std::function<std::uint64_t()>& drawSeed);
// The development terrain editor writes past the host's turns: flag, no other machine, delay 1.
[[nodiscard]] bool terrainEditorAllowed(bool flag, bool guest, std::size_t startSlots, std::uint32_t inputDelay);
struct TemplateInput {
    std::uint64_t fingerprint; std::string mapName; std::string mapPath; content::MissionMode mode;
    std::uint8_t localHand; std::array<data::Rgb8, content::kMaxPlayers> playerColors;
    data::SavedTerrainLook look; std::uint64_t seed;
};
[[nodiscard]] content::SaveFile makeSaveTemplate(const TemplateInput& input);   // mapPath already stored form
```

`MissionMode`: use the type of `content::SaveHeader::mode`.

## Call sites (`src/game/src/shell.cpp`)

| Lines | Goes to |
|---|---|
| 129-185 | `mapRoots`, `buildMenuHouses`, `loadStartingScenario`, `drawPlatformEntropy` move; `commandLineRequest` stays |
| 1368-1400, 1406-1412 | `AsGuest` (load and `reportLoad` stay, 1369-1379 and 1414) |
| 1603-1853 | `FromMap`, `FromScenario`, `FromLobby`; `saveSettings()` (1604) and 1839-1850 stay in `Shell` |
| 1855-1914 | `FromSave`; `saveSettings()` (1856) stays |
| 1916-2019 | private build step; chat clear (1933-1935) and `m_hostDropped`/`m_hostDelay` (2017-2018) stay |
| 1601-1602 (`startupTitle`) | none |
| `shell.hpp:145-178` | declarations go |
| `shell.cpp:546-550` | command line start: `FromScenario` or `FromMap{commandLineRequest, CommandLine}` |

## Steps

1. Add the pure functions with tests and call them from the old builders. All tests green before moving anything.
2. One private struct replaces `enterMatch`'s parameters; move the builders.
3. `Launched` handling in `Shell`: a `startFailure` calls `m_router->abortStart` and `abortToLobby`; else park the
   screen (`m_pendingMatch`, `m_match`), call `setPlayerNames` input already applied by the launcher, start the router
   with `wire` (`m_router->startMatch(m_match->matchHost(), ...)`, failure = `Decode`), set `m_awaitingBegin`, else
   `installMatch()`.
4. Launcher order of effects, unchanged: team colours, session, guest inbox, scenario driver, history of a restored
   save, controllers (`!restored`), saver, screen, `setOrigin`, `setCampaign`, `setRestart`, `setPlayerNames`.
5. `FlowActions::launch` takes a `MatchSource` (`PendingLaunch` is replaced by it). A CLI map or scenario and a run
   without fingerprint get no save template.

## Tests (no GL), `match_launcher_test.cpp`

`resolveStart`: each seed and hand precedence, restart present or absent. `terrainEditorAllowed`: fresh solo lobby at
delay 1 true, lobby with guest false, multiplayer resume (delay above 1) false, guest false. `makeSaveTemplate` field by
field. Assembly itself needs a renderer (`match_outcome_test.cpp:1-2`): covered by hand.

## Done when

Green; by hand: `--map`, `--scenario`, menu start, campaign, load, lobby start with the test guest, resume of a network
save, a two-instance guest start.
