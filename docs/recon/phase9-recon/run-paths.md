# run-paths

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Slice b, after [screen-core](screen-core.md); next is [screen-flow](screen-flow.md).

**Goal.** Run paths leave `ApplicationOptions`; `GameSession` and `MatchScreen` stop including `application.hpp`.
**Depends on.** screen-core (it adds `bindRenderers()`, which then reads the stored seed).
**Files to change.** The write table below. **Call sites.** The read table below; line numbers predate screen-core.
**Public signatures.**

```cpp
// include/kr/game/run_paths.hpp
struct RunPaths {
    std::filesystem::path dataDir = "data", mapsDir = "Maps", mapsMpDir = "MapsMP", campaignsDir = "Campaigns",
                          settingsPath = "settings.json", savesDir = "Saves", savesMpDir = "SavesMP";
};
// application.hpp
[[nodiscard]] int runApplication(const ApplicationOptions& options, const RunPaths& paths, core::Logger& logger);
// game_session.hpp
struct SessionOptions { bool smoothUnits; std::uint64_t mapSeed; };
// match_screen.hpp
struct MatchScreenOptions { bool terrainEditor; };
```

Copy the defaults of `smoothUnits` and `mapSeed` from `ApplicationOptions`. `MatchHost::options` becomes
`MatchScreenOptions options`. **Steps.** The order table. **Tests.** Existing `kr_game_tests` (no GL); no new ones.
**Done when.** Quick suite green, and a launch from another working directory finds data, maps and settings.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Move dataDir, mapsDir, mapsMpDir, campaignsDir, settingsPath, savesDir and savesMpDir to RunPaths. Keep executable-relative construction and defaults. Thread it separately through runApplication and Shell. Prefer narrow path arguments to startup assets, settings and menu scanning. Shell keeps the path bridge until launcher/saver extraction, then remaining consumers receive only the paths they use. | Installed launches from another working directory find the same data, maps, campaigns and settings. Normal/silent persistence and injectable non-default paths preserve behavior. CLI parser unchanged. |
| 2 | GameSession takes SessionOptions with smoothUnits and mapSeed, preserving row 3 rebind. MatchScreen takes narrow by-value options, preserving the terrain preview flag separately from the input gate. Remove application.hpp includes in both. | Existing callsites compile without a transitive include crutch. --smooth-units, --map-seed and --terrain-editor retain effect. Legacy terrain rendering still reads the flag, while edits remain gated by delay and remote players. |
| 3 | Keep path values available to launcher and saver when row 6 arrives. Supply explicit roots/settings filenames to bootstrap, menu, lobby save and desync use sites without passing ApplicationOptions through the new screen types. | No persisted format or routing change. Run the existing CLI/game tests, format and full quick suite with tools/check.ps1. |

## Size and fit

**Status size: 823/202.** The read count is unique baseline lines beyond the 110 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **67.24 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/include/kr/game/application.hpp | 26–97, 127–141 | 59 |
| src/app/src/main.cpp | 57–78 | 7 |
| src/game/src/application.cpp | 63–105, 176–208, 310–400 | 167 |
| src/game/src/startup_assets.cpp | 60–105, 125–151 | 73 |
| src/game/src/shell.cpp | 125–168, 227–310, 448–483, 947–1004, 1288–1308, 1460–1526, 1686–1706, 1956–1975, 2003–2008 | 328 |
| src/game/src/shell.hpp | 50–80, 204–224 | 52 |
| src/game/src/game_session.hpp | 73–84 | 12 |
| src/game/src/match_screen.hpp | 57–92, 269–289 | 57 |
| src/game/src/game_session.cpp | 37–54 | 0 |
| src/game/src/match_screen.cpp | 152–161, 958–979 | 19 |
| src/game/CMakeLists.txt | 1–49 | 49 |

| Proposed write destination | Lines |
|---|---:|
| include/kr/game/run_paths.hpp | 25 |
| include/kr/game/application.hpp | 9 |
| app/src/main.cpp | 12 |
| application.cpp | 24 |
| startup_assets.hpp | 5 |
| startup_assets.cpp | 16 |
| shell.hpp | 10 |
| shell.cpp | 57 |
| game_session.hpp | 15 |
| game_session.cpp | 8 |
| match_screen.hpp | 15 |
| match_screen.cpp | 6 |

## Source excerpts

**src/game/include/kr/game/application.hpp:80–104**

~~~cpp
        // Directory with the game's own data files (data/terrain/terrain_kinds.json and
        // terrain_transitions.json). Not a CLI option: app sets it to the "data" directory next to the
        // executable.
        std::filesystem::path dataDir = "data";
        // Directory with the shipped maps (one folder per map). Not a CLI option: app sets it to the "Maps"
        // directory next to the executable.
        std::filesystem::path mapsDir = "Maps";
        // Directory with the shipped multiplayer maps (one folder per map). Not a CLI option: app sets it to
        // the "MapsMP" directory next to the executable.
        std::filesystem::path mapsMpDir = "MapsMP";
        // Directory with the campaigns (one folder per campaign), copied next to the executable at configure
        // time. Not a CLI option: app sets it to the "Campaigns" directory next to the executable.
        std::filesystem::path campaignsDir = "Campaigns";
        // The settings file and the single-player and multiplayer save directories, next to the executable.
        std::filesystem::path settingsPath = "settings.json";
        std::filesystem::path savesDir = "Saves";
        std::filesystem::path savesMpDir = "SavesMP";
    };

    struct CommandLineResult {
        ApplicationOptions options;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };
~~~

**src/game/include/kr/game/application.hpp:130–139**

~~~cpp
    // Whether the run reads and writes settings.json: not the silent runs (--frames, --scenario), which
    // must neither depend on nor change the player's settings.
    [[nodiscard]] inline bool shouldPersistSettings(const ApplicationOptions& options) noexcept {
        return !options.maxFrames && options.scenarioPath.empty();
    }

    // Opens the game window and runs the main loop: fixed 10 Hz simulation ticks, rendering every frame.
    // Returns the process exit code (0 = closed normally or frame limit reached, 1 = startup failed).
    // `logger` receives the game shell's diagnostics and outlives the call.
    [[nodiscard]] int runApplication(const ApplicationOptions& options, core::Logger& logger);
~~~

**src/app/src/main.cpp:64–78**

~~~cpp
    // The release package is a player build; --dev / --player and the Options setting override it.
#ifdef KR_PLAYER_BUILD
    commandLine.options.playerBuild = true;
#endif
    if (!installDir.empty()) {
        commandLine.options.dataDir = installDir / "data";
        commandLine.options.mapsDir = installDir / "Maps";
        commandLine.options.mapsMpDir = installDir / "MapsMP";
        commandLine.options.campaignsDir = installDir / "Campaigns";
        commandLine.options.settingsPath = installDir / "settings.json";
        commandLine.options.savesDir = installDir / "Saves";
        commandLine.options.savesMpDir = installDir / "SavesMP";
    }
    return kr::game::runApplication(commandLine.options, logger);
}
~~~

**src/game/src/game_session.cpp:37–54**

~~~cpp
    GameSession::GameSession(render::TerrainRenderer& terrainRenderer, render::WorldSpriteLayer* sprites,
                             const ApplicationOptions& options, sim::World world, data::SavedTerrainLook look,
                             data::UnitDatFile unitDat, std::uint32_t inputDelay, int speedTenths,
                             std::optional<GuestLink> guest, std::optional<net::MatchStart> networkStart)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)),
          m_link(net::makeLoopbackPair(kHostPeer, kPlayerPeer)), m_guest(guest),
          m_networkStart(std::move(networkStart)), m_guestSpeed(speedTenths), m_startSpeed(speedTenths),
          m_inbox(m_world.tickCount()), m_unitDat(std::move(unitDat)), m_terrainRenderer(terrainRenderer),
          m_sprites(sprites) {
        if (!guest) {
            m_host.emplace(host::TurnScheduler(inputDelay, m_world.tickCount()));
            m_host->setSpeed(speedTenths);
        }
        m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
        m_terrainRenderer.setWineSoilTile(render::wineSoilTile(m_world.fieldStages()));
        m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
        m_startSnapshot = sim::saveWorld(m_world);
    }
~~~

**src/game/src/match_screen.cpp:963–975**

~~~cpp
            const PendingPlans pending(m_session.world(), m_session.pendingQueue());
            std::vector<CursorMark> marks;
            if (m_input.buildOpen() && m_input.hover()) {
                const sim::TilePos tile{m_input.hover()->tileX, m_input.hover()->tileY};
                marks = cursorOverlay(m_session.world(), pending, viewHand(), m_input.buildMode(),
                                      m_input.buildHouse(), tile, m_input.dragErase());
            }
            m_session.draw(m_map, m_input.camera().terrainCamera(),
                           m_options.terrainEditor ? m_input.hover() : std::nullopt,
                           m_input.selection() ? m_input.selection()->group : sim::EntityId<sim::Group>{},
                           m_input.houseSelection(), marks, viewHand(), pending);
            // After the world, with its own whole-window viewport.
            if (m_ui) {
~~~

**src/game/src/shell.cpp:129–131**

~~~cpp
        MapRoots mapRoots(const ApplicationOptions& options) {
            return {.maps = options.mapsDir, .mapsMp = options.mapsMpDir, .campaigns = options.campaignsDir};
        }
~~~

**src/game/src/shell.cpp:1956–1975**

~~~cpp
        const bool remotePlayers = guest || (networkStart && networkStart->slots.size() > 1);
        GameSession session(m_terrainRenderer, m_sprites ? &*m_sprites : nullptr, m_options, std::move(world),
                            std::move(look), m_assets.sim.unitDat, inputDelay, speedTenths, guest,
                            std::move(networkStart));
        if (guestInbox) {
            session.restoreGuestInbox(std::move(*guestInbox));
        }
        session.setPlayerColors(playerColors);
        if (driver) {
            session.setScenarioDriver(std::move(driver));
        }
        GameInput::Options inputOptions{.viewpoint = Viewpoint::of(localHand),
                                        // An edit goes straight into the local world, past the host's
                                        // turns, so with other machines in the match it would desync them.
                                        .terrainEditor =
                                            m_options.terrainEditor && !remotePlayers && inputDelay == 1,
                                        .scrollSpeed = scrollSpeedOfPosition(m_settings.input.scrollSpeed),
                                        .wares = m_assets.sim.wares,
                                        .buildMenu = buildMenuHouses(m_assets.sim),
                                        .startCamera = std::nullopt};
~~~

**src/game/src/shell.cpp:2003–2008**

~~~cpp
        m_match.emplace(
            MatchHost{
                m_window, m_clock, m_title, m_ui ? &*m_ui : nullptr, m_options, m_assets.minimapSettings,
                m_assets.minimapColours, m_assets.kindWater, m_soundDirector ? &*m_soundDirector : nullptr,
                m_saveTemplate ? m_saveTemplate->header.mapName : description, missionTexts(missionPath)},
            std::move(session), inputOptions, description,
~~~
