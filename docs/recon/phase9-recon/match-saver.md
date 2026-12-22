# match-saver (slice e)

**Goal.** Each match owns a `MatchSaver`; no save lambda captures `Shell`. Save files are unchanged.
**Depends on.** [screen-flow](screen-flow.md) (and b for `RunPaths`). Line numbers are of `4f8a3d99`.
**Design.** [screen-contract.md](../../design/screen-contract.md) section 6, "Ownership". Next:
[match-launcher](match-launcher.md).
**Size.** read ~600 / write ~450.

## Files to change

New: `src/game/src/match_saver.hpp/.cpp`, `tests/game/match_saver_test.cpp`. Changed: `match_screen.hpp/.cpp`,
`shell.hpp/.cpp`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt:335`.

## Public signatures

```cpp
// match_saver.hpp
struct SaveEvents {
    std::optional<std::string> lastSaveName;   // a hand-made save of a local match
    bool lobbySavesChanged = false;            // a network match wrote a save
};
// The network part of a save: map identity, speed, state hash and the human hands of `start`.
void fillNetMatch(content::SaveNetMatch& match, const net::MatchStart& start, std::uint64_t stateHash,
                  const std::function<bool(std::uint8_t hand)>& inMatch);
class MatchSaver {
public:
    // `saveTemplate` empty: the match is not saved, only diagnosed. `gameplay` and `log` outlive the saver.
    MatchSaver(std::optional<content::SaveFile> saveTemplate, content::SaveFile diagnosticBase,
               std::filesystem::path savesDir, std::filesystem::path savesMpDir,
               const data::GameplaySettings& gameplay, core::Logger& log);
    [[nodiscard]] bool canSave() const noexcept;
    [[nodiscard]] const std::filesystem::path& directory(const GameSession& session) const noexcept;
    [[nodiscard]] std::string lastSaveName() const;   // of the template; empty without one
    [[nodiscard]] bool saveAs(const std::string& name, GameSession& session, const Camera& camera);
    void autosave(GameSession& session, const Camera& camera);
    [[nodiscard]] std::string writeDiagnostic(std::uint64_t desyncTick, const GameSession& session,
                                              const Camera& camera);
    [[nodiscard]] SaveEvents takeEvents() noexcept;
};
// match_screen.hpp: the ctor's Autosave and SaveAs parameters become std::unique_ptr<MatchSaver> saver
[[nodiscard]] SaveEvents takeSaveEvents() noexcept;
[[nodiscard]] std::string writeDiagnostic(std::uint64_t desyncTick);   // for showDesync's writer
```

## Call sites

| Where (`src/game/src`) | Change |
|---|---|
| `shell.cpp:192-216` | `buildId`, `matchSave` move to `match_saver.cpp` |
| `shell.cpp:1288-1308` | `reportDesync` passes `m_match`'s saver as writer; `writeDiagnostic` moves |
| `shell.cpp:1522-1583` | `saveDirectory`, `saveAs`, `autosave`, `currentSave` move |
| `shell.cpp:1936-1951, 1995-2002, 2009-2016` | `enterMatch` creates the saver and fills `MatchHost` from it |
| `shell.hpp:182-188, 296-299` | those members go; `m_saveTemplate` stays as the builders' hand-over |
| `match_screen.hpp:73-85, 135-144, 296-297` | aliases and members |
| `match_screen.cpp:154, 160-161, 168, 177-178, 211-212, 574-577, 703-706` | use the saver |

## Steps

1. Add `fillNetMatch` with its test, and make `currentSave` call it. Commit point: behaviour unchanged.
2. Move the writers into `MatchSaver`. Keep: copy the template per write; `sealForSave()` before reading world, log and
   turns; the autosave switch read at call time; a failed write logs and raises no event; the diagnostic save is
   unsealed and always goes to `savesDir`; it uses the template when present, else the diagnostic base.
3. `MatchScreen` owns it. The autosave on open still runs in the ctor; its event waits until taken.
4. `Shell` applies events after `installMatch()` and after each `top().frame()`, and after its own `saveNamed` /
   `autosaveNow` calls (before the match closes): `m_menu->setLastSave(name)` and `refreshLobbySaves()`.

## Tests (no GL), `match_saver_test.cpp`

`fillNetMatch` field by field: map key and hash, speed, hash, human slots only, `inMatch` from the callback.
`MatchSaver` without a session: `canSave`, `lastSaveName`. Writes through a live session need GL: check by hand.

## Done when

Green; by hand: hand-made save appears as last save on the Load page; autosave; a network match's save shows in the
lobby list; the return vote still writes `paused`.
