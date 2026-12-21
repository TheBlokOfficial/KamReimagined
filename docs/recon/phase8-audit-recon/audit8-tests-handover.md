# Phase 8 audit tests: handover

Branch `fix/audit8-tests` (slot1). Done: item 1 of the brief. The steps below are not done yet. They start from the
branch head, where the build and the quick suite are green.

## Done

- `tests/game/mp_long_run_test.cpp` `[game][net][save][determinism][kam][slow]`, about 22 s in debug. It uses
  Across the Desert with three human hands (host 0, guest A 1, guest B 2), commands from all three, x2 at 2000 and x1
  at 5000, D raised at 3000 (`adjustDelay(1000)`) and lowered at 7000. There are three runs. The control runs 0 to 9000
  with no break. A second run goes to 4500 and its hashes must equal the control's. The host save at 4500 is written
  to disk and resumed through `LobbyRoom`/`PeerRouter` and `loadSavedMatchStart`/`loadGuestStart`. Guest A connects
  through a `FakeTransport` endpoint, so it can be cut at 6000 and rejoin with `Rejoin`. Every 10th tick of all three
  ends after the save equals the control, and so does the final hash at 9000. It passes. No defect was found.
- Deviation: the intents are quiet around the save and around the cut, ticks [save-10, save+10] and
  [cut-10, cut+400]. An intent that arrives while the host waits for a cut guest is sealed later than in the control.
  That is pacing, not state. The save with an intent in flight is already covered by
  `match_pacer_test.cpp` "600 more ticks".
- Deviation: there is no guest-side save in the long run, and the helpers were not moved to `tests/support/`.
- Deviation: the save stores the live speed (x2), and the test checks that MatchStart brings it back. `Shell` stores
  the lobby speed instead (state-fields-r2 finding 2). The owner accepts that as a default.

## Not done (in priority order)

1. Item 4: a mutation loop over the save readers: `content::readSave` / `loadSave` on truncated and bit-flipped bytes of
   a real container. Use `tests/net/decoder_mutation_test.cpp` for the seeded-loop pattern.
2. Item 5: `path::string()` on Windows (server main.cpp:117,119, serve_options.cpp:169). The test must construct a
   path with characters outside the ANSI code page (for example `L"\u4E2D"`) and call `.string()` under
   MinGW/libstdc++. If it throws, report it and do not fix it.
