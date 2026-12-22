# screen-core (slice a)

**Goal.** `Screen` and `ScreenStack` exist, menu and match run as screens, behaviour unchanged.
**Depends on.** Nothing. Line numbers are of `4f8a3d99`; later slices find places by name.
**Design.** [screen-contract.md](../../design/screen-contract.md) section 5.
**Size.** read ~1500 / write ~650.

## Files to change

New: `src/game/src/screen.hpp`, `screen_stack.hpp`, `menu_screen.hpp`, `tests/game/screen_stack_test.cpp`.
Changed: `shell.hpp/.cpp`, `match_screen.hpp/.cpp`, `game_session.hpp/.cpp`, `tests/CMakeLists.txt` (`kr_add_tests(game`,
line 335; `src/game/src` is already on its include path, line 381).

## Public signatures

```cpp
// screen.hpp
class Screen {
public:
    virtual ~Screen() = default;
    [[nodiscard]] virtual Transition frame() = 0;
    virtual void onEnter() {}
    virtual void onLeave() {}
    [[nodiscard]] virtual ui::ClickSound takeClickSound() { return ui::ClickSound::None; }
    [[nodiscard]] virtual int takeTrackStep() { return 0; }
    virtual void setTrackTitle(const std::string&) {}
    virtual void showLoading(const std::string& /*title*/) {}
    virtual void showLaunchError(const std::string& /*text*/) {}
};

// screen_stack.hpp (header only)
class ScreenStack {
public:
    void push(std::unique_ptr<Screen> screen);          // onLeave on the old top, onEnter on the new
    void pop();                                         // needs size() > 1; onLeave, destroy, onEnter below
    void replaceBottom(std::unique_ptr<Screen> screen); // needs size() <= 1; onLeave old, onEnter new
    void clear();                                       // top down, onLeave on the top, no onEnter
    [[nodiscard]] Screen& top();
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
};

// menu_screen.hpp
class MenuScreen final : public Screen {
public:
    struct Calls {
        std::function<Transition()> frame;                     // Shell::menuFrame
        std::function<ui::ClickSound()> takeClickSound;
        std::function<void(const std::string&)> showLoading;   // empty title: Menu::showLoading()
        std::function<void(const std::string&)> showError;
    };
    explicit MenuScreen(Calls calls);
    // overrides frame, takeClickSound, showLoading, showLaunchError
};

// match_screen.hpp
class MatchScreen final : public Screen {   // frame, onEnter, onLeave, takeClickSound, takeTrackStep, setTrackTitle
// MatchHost gains:
    std::filesystem::path saveDirectory;
    std::optional<std::uint64_t> rulesFingerprint;
    std::string lastSaveName;
    data::Settings* settings = nullptr;   // the live settings the panel's form edits

// game_session.hpp
    // Uploads this session's world to the shared renderers and forgets the fog and seen-view caches, so the
    // next draw applies them again.
    void bindRenderers();
```

## Call sites (`src/game/src`)

| Where | What it does today |
|---|---|
| `shell.hpp:228-229` | `std::optional<menu::Menu> m_menu; std::optional<MatchScreen> m_match;` |
| `shell.cpp:314-409` | `currentFrame()`: `m_match->frame() : menuFrame()` at 380 |
| `shell.cpp:412-432, 516-530` | music and clicks branch on `m_match` |
| `shell.cpp:535` | `liveFrame` guard |
| `shell.cpp:546-550` | startup: `openMenu()` or `startMatch` |
| `shell.cpp:642` | `LoadSave` closes a running match |
| `shell.cpp:1009, 1034, 1256, 1262, 1330, 1344, 1361` | `if (m_match)` |
| `shell.cpp:1477-1490` | `openMenu()` emplaces `m_menu` |
| `shell.cpp:1586-1596` | `closeMatch()`: reset, cursor, title, `resetPanel` |
| `shell.cpp:1845-1848, 1353-1365` | a waiting network match |
| `shell.cpp:1952-1955` | `m_sprites->setTeamColors` |
| `shell.cpp:1995-2002` | panel `setSaveSource`, `setLastSaveName`, `attachSettings` |
| `shell.cpp:2003` | `m_match.emplace(` |
| `match_screen.cpp:167-176` | ctor sets panel buttons and title |
| `game_session.cpp:50-52` | ctor uploads terrain and moves `look` away |
| `game_session.hpp:384-397` | `m_playerColors`, `m_fogBuilt`, `m_seenView`, `m_fogAnimation` |

## Steps

1. Add `screen.hpp`, `screen_stack.hpp` and the stack tests.
2. `GameSession`: keep the look and the map seed in members; `bindRenderers()` does `setFieldGrounds`,
   `setWineSoilTile`, `setTerrain(terrainView(), seed, look copy)`, `setTeamColors(render::withSelectionColors(
   m_playerColors))` when `m_sprites`, then sets `m_fogBuilt = false` and resets `m_seenView` and `m_fogAnimation`
   (read how `updateFog` and the seen update use them, `game_session.cpp:363-425`, so everything reapplies). The ctor
   keeps its own upload: a guest must have the world on the GPU before it acknowledges the start. Remove the
   `setTeamColors` call from `enterMatch` only if `onEnter` covers it (it does).
3. `MatchScreen : Screen`. Move `match_screen.cpp:167-176` (panel buttons, title) into `onEnter`, preceded by
   `m_session.bindRenderers()`, followed by `setSaveSource`, `setLastSaveName`, `attachSettings` (`settings` non-null)
   from the stored `MatchHost` fields; keep `scenarioDescription` as a member. The autosave-on-open stays in the ctor.
   `onLeave`: `m_window.setCursorConfined(std::nullopt)`, `m_window.setTitle(std::string(core::engineName()))`, and
   `if (m_ui) m_ui->resetPanel()` (null without UI files; `clear()` reaches this at exit). Every panel call in `onEnter`
   is guarded the same way.
   `takeClickSound`/`takeTrackStep`/`setTrackTitle` forward to `m_ui->panel()` when `m_ui`.
4. `Shell`: members `ScreenStack m_stack; std::unique_ptr<MatchScreen> m_pendingMatch; MatchScreen* m_match = nullptr;`
   (non-owning; all existing `m_match->` calls stay). Declare the first two after `m_router`.
   - `enterMatch` builds with `std::make_unique<MatchScreen>` into `m_pendingMatch`, sets `m_match`.
   - `installMatch()`: `m_stack.push(std::move(m_pendingMatch))`, or `replaceBottom` when the stack is empty (command
     line). Call it at the end of `startMatch` when not waiting, of `loadMatch`, and at both places that clear
     `m_awaitingBegin` to start running (`shell.cpp:396-399, 1360-1364`). A synchronous host start
     (`shell.cpp:1845`) installs too. For a guest, call it after `takeBegun`. `installMatch()` does nothing when
     `m_pendingMatch` is empty.
   - `closeMatch`: if `m_pendingMatch`, reset it; else if `m_match` and `m_menu`, `m_stack.pop()`; else `openMenu()`,
     whose `replaceBottom` releases the sole match. Set `m_match = nullptr` before the screen is destroyed. Cursor,
     title and `resetPanel` lines go away.
   - Setup calls that today follow `enterMatch` (`setCampaign`, `setRestart`, names) stay before `installMatch`.
5. `openMenu()` keeps emplacing `m_menu`; it adds a `MenuScreen` only when `m_menu` was empty on entry (push on an
   empty stack, `replaceBottom` over a sole match). A language or developer-mode switch therefore rebuilds the `Menu`
   under the same wrapper; the wrapper is never destroyed from inside its own frame.
6. `currentFrame`: `Transition transition = m_stack.top().frame();`. While waiting the top is the menu, so
   `waiting` still gates the match services. `playClicks`/`updateMusic` ask `m_stack.top()` (menu clicks come from the
   wrapper). `liveFrame` guard: `if (m_stack.empty()) return;`.
7. Add `Shell::~Shell()`: `m_router.reset(); m_match = nullptr; m_pendingMatch.reset(); m_stack.clear();`.

Today's nested live frame can still end a match while it is on the stack; slice c fixes it. Do not fix it here.

## Tests (no GL)

`tests/game/screen_stack_test.cpp`, fake `Screen` logging into a shared vector: order of `onLeave`/`onEnter` on push
and pop; pop destroys before the lower `onEnter`; `replaceBottom` on a sole screen; `clear` destroys top down.
Run with `tools/check.ps1` (game filter, then quick suite).

## Done when

Tests green, warning-free build, formatted. By hand: menu, a `--map` run that ends into the menu, a lobby match with
the test guest, language and developer-mode switch, window drag during a match.
