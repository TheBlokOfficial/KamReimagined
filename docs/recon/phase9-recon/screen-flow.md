# screen-flow (slice c)

**Goal.** One `ScreenFlow` applies every transition; where a match ends is data; terminal transitions latch.
**Depends on.** [screen-core](screen-core.md), [run-paths](run-paths.md). Line numbers are of `4f8a3d99`.
**Design.** [screen-contract.md](../../design/screen-contract.md) section 5. The builders stay in `Shell`.
**Size.** read ~1400 / write ~700.

## Files to change

New: `src/game/src/screen_flow.hpp/.cpp`, `match_origin.hpp`, `transition_latch.hpp`,
`tests/game/screen_flow_test.cpp`. Changed: `transition.hpp`, `shell.hpp/.cpp`, `match_screen.hpp/.cpp`,
`src/game/CMakeLists.txt` (`src/screen_flow.cpp`), `tests/CMakeLists.txt:335-379`, `tests/game/transition_test.cpp`.

## Public signatures

```cpp
// match_origin.hpp
enum class MatchOrigin : std::uint8_t { Menu, Lobby, Editor, CommandLine };
enum class Destination : std::uint8_t { SinglePlayer, MainMenu, CampaignMap, Lobby, Editor };
// Lobby = a match hosted from the room; a guest's match is Menu. CommandLine = --map or --scenario.
// Editor -> Editor; Lobby -> Lobby; campaign -> CampaignMap if toCampaign, else MainMenu; every other match,
// CommandLine included -> SinglePlayer.
[[nodiscard]] Destination destinationOf(MatchOrigin origin, bool campaign, bool toCampaign) noexcept;

// transition.hpp: Kind gains ReturnToLobby
net::ReturnToLobby notice;                                             // ReturnToLobby
[[nodiscard]] static Transition returnToLobby(net::ReturnToLobby notice);
[[nodiscard]] bool fromSession() const noexcept;                       // ReturnToLobby or ShowError

// transition_latch.hpp
class TransitionLatch {
public:
    // The first terminal transition sticks; a session one replaces a player one. None is ignored.
    void set(Transition transition);
    [[nodiscard]] const std::optional<Transition>& get() const noexcept;
};

// match_screen.hpp
void finish(Transition transition);                    // sets the latch
[[nodiscard]] bool finished() const noexcept;
void setOrigin(MatchOrigin origin, std::optional<menu::CampaignRef> campaign);
[[nodiscard]] MatchOrigin origin() const noexcept;
[[nodiscard]] const std::optional<menu::CampaignRef>& campaign() const noexcept;

// screen_flow.hpp
struct PendingLaunch {
    std::optional<content::MatchRequest> request;   // else a save
    std::filesystem::path save;
    MatchOrigin origin = MatchOrigin::Menu;
    std::optional<menu::CampaignRef> campaign;
};
class FlowActions {
public:
    virtual ~FlowActions() = default;
    [[nodiscard]] virtual bool canShowMenu() const = 0;   // the UI files are loaded; the menu may not exist yet
    // Builds and installs or parks the match; false with the error page's text.
    [[nodiscard]] virtual bool launch(const PendingLaunch& launch, std::string& pageText) = 0;
    virtual void closeMatch() = 0;          // today's closeMatch: no router call; installs a missing menu
    virtual void releaseRoom() = 0;         // if (m_router) m_router->endMatch(host::KeepPeers{}, {})
    virtual void leaveLobby() = 0;          // dropLobby()
    virtual void reopenLobby(const net::ReturnToLobby& notice) = 0;
    virtual void show(Destination destination, const std::string& campaignId) = 0;
    virtual void recordCampaignWin(const menu::CampaignRef& campaign) = 0;
    virtual void setLastSave(const std::string& name) = 0;
};
struct MatchExit { MatchOrigin origin; std::optional<menu::CampaignRef> campaign; };
class ScreenFlow {
public:
    ScreenFlow(ScreenStack& stack, FlowActions& actions);
    // Applies one transition between frames. `match` describes the running match. A value ends the run.
    [[nodiscard]] std::optional<int> apply(Transition transition, const std::optional<MatchExit>& match,
                                           const std::string& loadingTitle = {});
    void queue(PendingLaunch launch);       // the next None launches it
    [[nodiscard]] bool launching() const noexcept;   // a launch is queued
    void cancel() noexcept;                          // drops the queued launch
};
```

## Call sites

| Where | Change |
|---|---|
| `shell.cpp:367-373` | return vote and dev return latch instead of closing |
| `shell.cpp:374-378` | guest end: `m_match->finish(*ended)`, then fall through to `frame()` |
| `shell.cpp:1211-1221` | guest return: keep `:1212-1214` and the save, then `return Transition::returnToLobby({})` |
| `shell.cpp:558-650` | the switch moves into `ScreenFlow::apply` |
| `shell.cpp:565, 607, 622, 629, 635, 647` | `showLoading`/`showError` go through `stack.top()` |
| `shell.cpp:673-676, 762-764` | menu and lobby starts queue the launch, then return `Transition::startMission()` |
| `shell.cpp:838` | beacon state reads `m_flow.launching()` |
| `shell.cpp:1038-1041` | `abortToLobby` calls `m_flow.cancel()` in place of the flag resets |
| `shell.cpp:1434-1458` | `returnAfterVote`/`returnToLobby` split, below |
| `shell.cpp:1614-1637, 1747, 1825-1838, 1901-1912` | builders set origin and campaign on the screen |
| `shell.hpp:233-240, 259-260` | pending and campaign flags |
| `match_screen.cpp:182-204` | latch |
| `peer_router.cpp:344-358` | `failReturnVote` (unchanged, still called on a failed write) |

## Steps

1. Latch in `MatchScreen::frame`: `if (latched) return it;` first; again right after `phaseWindow()` (a nested live frame
   runs inside its `pollEvents`), before any phase that simulates or writes. Route `m_restarting`, `m_loadPath`,
   `m_ended` through `set()` and return `get()` or `none()`.
2. `Shell`: skip the whole match service block of `currentFrame` when `m_match->finished()`.
3. Return vote stays in `currentFrame`: save `kPausedSaveName`; on failure `m_router->failReturnVote()`; on success
   `m_router->endMatch(host::KeepPeers{}, notice)` and `m_match->finish(Transition::returnToLobby(notice))`. Dev return:
   the same without a save. `reopenLobby(notice)` = the rest of `returnToLobby` (`m_lobby->reopen`, `selectReturnSave`,
   `m_menu->returnToLobby`). `ReturnToLobby` applied by the flow: origin `Lobby` -> `closeMatch()`,
   `reopenLobby(notice)` (the router is already ended, no `releaseRoom()`); any other origin (a guest) ->
   `closeMatch()`, `show(Destination::Lobby, {})`, where `Shell` uses `m_remote->players()`.
4. Queuing a launch:
   - A menu or lobby start: `menuFrame` calls `m_flow.queue({.request = ..., .origin = Menu or Lobby, .campaign = ...})`
     before returning `Transition::startMission()` (`shell.cpp:673-676, 762-764`); `apply(StartMission)` only calls
     `top().showLoading()`.
   - `LoadSave` and `Restart`: `apply` closes the running match, if any, queues the launch itself and calls
     `top().showLoading()`.
   - A command-line start is not queued: `runLoop` calls `startMatch` directly.

   `None` launches the queued one. `apply` moves it out of the flow before calling `launch()`, because a hosted start
   that fails inside it reaches `cancel()`. On failure: `leaveLobby()` unless the launch is a save, as
   `shell.cpp:627-636` does, then `top().showLaunchError(text)`.
5. The rest of `apply`:
   - `LoadSave`: origin is `Editor` if the running match's is, else `Menu`; also calls `leaveLobby`, `setLastSave`.
   - `Restart`: keeps origin and campaign; for `Lobby` calls `releaseRoom()` before the close.
   - `EndMatch`: record a campaign win on `Won`, then by `destinationOf`:
     - `Lobby`: `releaseRoom()`, `closeMatch()`, `reopenLobby({})`.
     - `SinglePlayer`: `closeMatch()`, `show(...)`, then `leaveLobby()` (a guest's match or a lobby that is still open
       is dropped, as today). `--map` and `--scenario` matches end here, on the menu that `closeMatch` installs.
     - `MainMenu`, `CampaignMap`: `closeMatch()`, `show(...)`; no `leaveLobby`.
     - `Editor`: `closeMatch()` only, which pops; no `leaveLobby`.
   - `ShowError`: `closeMatch()`, `leaveLobby()`, `showLaunchError`.
   - Only when `canShowMenu()` is false (no UI files): `EndMatch` returns 0, `ShowError` logs and returns 1. `Quit`
     always returns 0.
6. `Shell` keeps building `content::MatchRequest` from the menu; `launch()` sets `m_menuRequest`, `m_menuCampaign`,
   `m_lobbyStartPending` from the `PendingLaunch` and calls `startMatch`/`loadMatch`. Both set the launch's origin on the
   screen before `installMatch()`; `startMatch` run directly from `runLoop` sets `CommandLine`, a guest's match keeps
   `Menu`. `loadMatch` takes the save's campaign. Delete `m_matchCampaign`, `m_matchFromLobby`, `m_pendingStart`,
   `m_pendingLoad`: read the screen's origin.
7. Pending match stays `Shell::m_pendingMatch` (its installs and aborts are network events handled by `Shell`).

## Tests (no GL), `screen_flow_test.cpp`

Fake actions and screens: each destination per origin (design test 8 except `PlayMap`); Restart and Load keep `Editor`;
failed launch reports on the top screen and pops nothing under it; `closeMatch` before `leaveLobby`; a guest's or
other `SinglePlayer` end calls `leaveLobby`, campaign, lobby and editor ends do not; `cancel` drops a queued launch;
exit codes when `canShowMenu()` is false. `TransitionLatch`: repeat, session end replaces player end, player end does
not replace session end.

## Done when

Green, formatted; by hand: campaign win and loss, Restart, sidebar Load, lobby match end, return vote with the test
guest, F12 developer return.
