# A10m: attack alerts, message notice, music fade wiring

Working tree on `main` (head `cf5d521`). Sources: ADR-0028 (`docs/decisions/0028-sound.md`), design `docs/design/sound.md` (D),
research `docs/research/kam-remake/sound.md` (R), Remake r16397 (`D:\Projekty\kam_remake_ref`, read only, untrusted).
Changelog top (`Changelog.txt:17-21`, entries after r16397): terrain connectivity, replay without AI, animals blocking
units. None touches alerts, notice, music or fades.

## 1. Spec for A10

**Slice rows.** ADR:74 "A10 | Attack alerts, message notice | `game`, `sim`, `audio` | 150 | A5, HUD message slice"; D:157
"A10 | Attack alerts and message notice | `game` alerts, `sim` events, `audio` | 150 | A5, HUD message slice". ADR:14
"track button and the outcome events for the fades"; ADR:58 "2 s fades for victory, defeat and peace".
Roadmap:53 "A9 ... wyciszanie tylko jako API (wywola je A10)".

**Verbatim rules.**
- D:13 "message notice (gain 2)". D:20 "Non-attenuated sounds (menu, alerts, own-unit orders) have no falloff and no pan".
- D:35 "`sfxMessageNotice` repeated within 100 ms is dropped."
- D:45-46 "Attack alerts: owner only, kind `citiz`, `town` or `units`, when the alert tile is out of view, first after 20
  ticks and every 20 ticks after; looking at it resets."
- D:53 "Victory, defeat and peace-time sounds fade the music out over 2 s and restore it when they end, unless SFX volume is 0."
- D:87 new events "(... message notice, attack alert) carry the tile and are appended to the variant in the slice that plays them".
- D:94 "Fade is a group-volume ramp." D:55 pause: nothing plays while paused (director gets no events).
- Data: `assets_src/sound/*.json` (D:114).

## 2. Remake behaviour (Observable unless tagged Internal)

**Triggers (three notification points, each to the victim's hand).**
- Melee, `KM_UnitActionFight.pas:278-281`: on fight step 1 `gHands[fOpponent.Owner].AI.UnitAttackNotification(fOpponent, fUnit)`;
  the attacker's own hand is told too (:284-285, `aNotifyScript=False`, melee vs warrior only), which also raises an alert
  for the attacker (Observable: the attacker, if local, hears "units" at his own fight).
- Ranged vs unit, `KM_Projectiles.pas:185-188`: at launch (AimTargetUnit), `gHands[aTarget.Owner].AI.UnitAttackNotification(aTarget, aOwner)`.
- House, `KM_Houses.pas:1314-1317` (`AddDamage`, any damage, after it is applied): `HouseAttackNotification`.

**Alert gate (`KM_AI.pas`).** Unit: `:404-422`: human hand only, `not IsReplayOrSpectate`, `fOwner = gMySpectator.HandID`; kind
`NOTIFY_KIND[aUnit is TKMUnitWarrior]` = `anTroops` (file `units`) for a warrior, `anCitizens` (`citiz`) otherwise
(:399). House `:335-354`: same gate plus `aAttacker <> nil` (script damage is silent); kind `anTown` (`town`). Computer
hands: no alert. Position: unit `PositionF`, house `Position`.

**Alert life (`KM_Alerts.pas`).** `AddFight` (:347-364): an existing fight alert of the same owner and kind within
`FIGHT_DISTANCE` 12 tiles (:112, `KMLength < 12`) only gets its expiry refreshed; else a new one. Expiry =
`GlobalTickCount + ALERT_DURATION[atFight]` = +50 ticks (:13, :353, :421); `IsExpired` is `tick >= expiry` (:129-132), checked
every tick (:421-426). `UpdateState` (:411-418) runs alert `Update` only on `tick mod 10 = 0`, and is skipped while paused
(`KM_InterfaceGamePlay.pas:4267-4275`). `TKMAlertAttacked.Update` (:236-257): `fLastLookedAt` starts at 254 (:191). If the
alert location is inside `Viewport.GetMinimapClip` (the visible tile rectangle minus toolbar, `KM_Viewport.pas:281-287`):
`fLastLookedAt := 0`. Else `Inc`; at `>= 40` it is set back to 20 (:249-250); when it equals 20 and the owner is the local
hand: `PlayNotification(kind)` (:253-255).

Consequences (derived from those lines, Observable): a new alert out of view sounds at the next multiple of 10 ticks, so
within 1 s, not "after 20 ticks" (R:83 and D:46 are loose: 20 is the interval in alert updates, 200 ticks = 20 s). It repeats every 20
updates (20 s) while the alert lives, and it only lives while attacks keep refreshing it (5 s after the last one). A new
attack after the alert expired makes a new alert that sounds at once (no global cooldown). Alerts of different kinds or more
than 12 tiles apart sound independently. Looking at it (centre in view at an update tick) restarts the 20 s wait. Paused: nothing.

**Sound (`KM_Sound.pas:723-735`).** `PlayNotification`: `count = NotificationSoundCount[kind]`, file `Random(count)` of
`data\sfx\speech.<loc>\<citiz|town|units>NN.wav` (`KM_ResSound.pas:471-477`, kinds `:193`; counts by probing from 00,
`:566-573`), `PlayWave(..., KMPOINTF_ZERO, False (not attenuated), volume 1)`, game sound type. No fog or distance rule
(the location is only the view test). R:11: `town00`, `town01` exist; others unlisted.

**Message notice.** `KM_Game.pas:1696-1707` `ShowMessage`: dropped when the hand `HasLost`; stores in the hand's message
log; plays `sfxMessageNotice` gain 2 only when `aHandIndex = local` and `fParams.IsNormalGame` (no replay or spectator).
`KM_InterfaceGamePlay.pas:2047-2055` `MessageIssue` (script text messages, `ShowMessageLocal`) plays gain 4, not in replays
(:2049). Debounce `KM_Sound.pas:404-418`: a `sfxMessageNotice` within 100 ms of the last one that played (wall-clock
`TimeGet`, `MAX_..._NOTICE` :141) is dropped; the first one's gain wins. Callers of `ShowMessage`: house messages via
`TKMHouse.ShowMsg` (`KM_Houses.pas:1007-1010`: resource depleted :968, order completed :1649, unoccupied :2377-2380) and
troop hungry (`KM_UnitGroup.pas:1993-2001`, reminder). Scripts: `ShowMsg` (`KM_ScriptingActions.pas:2435-2503`).

**Music fade.** `KM_Game.pas:1207-1209` victory: local hand won, not spectate, `not Video.Enabled`: `Play(sfxnVictory, 1, True)`;
defeat `:1239-1252, 1258-1260` same (`sfxnDefeat`); peacetime end `:1803-1806` (`sfxnPeacetime`, multiplayer only). Fade
rule `KM_Sound.pas:535-540`: fade only when `aFadeMusic and volume > 0 and not fMusicIsFaded`; `OnRequestFade = gMusic.Fade`
(`KM_GameApp.pas:226`) = 2000 ms slide to 0 (`KM_Music.pas:110, 519-545`). Resume `UpdateStateIdle` (`KM_Sound.pas:877-895`):
when no sound flagged `FadesMusic` still plays, `Unfade` (2000 ms, `KM_Music.pas:554-584`). The files are
`Sounds\Misc\{Victory,Defeat,PeaceTime}.wav` (R:12), not in `sounds.dat`. Victory/defeat sound is the "fade" sound itself; the
fade ends when that wav ends. **Internal:** the music keeps playing under the fade (`BASS` slide), the fade ignores track
buttons (already in `Audio`).

## 3. Present points (excerpts)

**`src/audio/include/kr/audio/spatial.hpp:51-55`** (A5, not called anywhere; grep finds only its definition and tests):
```cpp
    [[nodiscard]] inline bool admitNotice(std::int64_t lastMs, std::int64_t nowMs) noexcept {
        return nowMs - lastMs >= kNoticeDebounceMs;
    }
```
**`src/audio/include/kr/audio/audio.hpp:63-69`** (A9, no caller yet; `audio.cpp:287-307` implements `Fade None/Out/Faded/In`):
```cpp
        void updateMusic(float seconds);
        void fadeMusic(float seconds);
        void unfadeMusic(float seconds);
```
`Audio` has no "is this sound still playing" query for a given clip; `activeSounds()` (:89) counts all. `playSound(SoundId)` is
the non-attenuated path (:81, no gain). `playSoundAt(..., gain)` is positional (:87).

**`src/game/src/game_session.cpp:50-61`** the only consumer of `HandWon`/`HandLost`; the shell never sees them as events:
```cpp
                if (const auto* won = std::get_if<sim::HandWon>(&event); won && won->hand == m_localHand) {
                    m_outcome = sim::HandOutcome::Won;
                } else if (const auto* lost = std::get_if<sim::HandLost>(&event);
                           lost && lost->hand == m_localHand) { m_outcome = sim::HandOutcome::Lost; }
                m_outcomeHeld = m_outcome.has_value();
```
`HandWon`/`HandLost` are also in `frameEvents()` (`world_event.hpp:181-190`, raised `goal.cpp:160-162`), so the director sees
them in `onFrame`. `MatchScreen::phaseEvents` (`match_screen.cpp:289-299`) calls `m_sound->onFrame(frameEvents, frameEventTicks, world,
localHand, camera.centreX, camera.centreY)`; `Shell::updateMusic` (`shell.cpp:199-216`) calls `m_audio->updateMusic(seconds)` every frame.

**Sim events usable for the alert, none carries the victim.** `MeleeStrike{attacker, hit, tile}` (raised `combat_fight.cpp:252`
at the strike step, not Remake's step 1; the victim is `fight.opponent`, not in the event). `HouseDamaged{house, owner, byHand,
damage}` (`world_houses.cpp:357-358`, all damage incl. scripts? `byHand` only) and `HouseStruck{attacker, house, tile}`
(`house_attack.cpp:130`, melee only). `ProjectileFired{type, from, target}` (`projectile.cpp:174-175`) has no shooter, victim or
owner. `UnitDied{unit,type,owner,killerHand,tile}`. So a new event is needed. `fullyRevealed(world, hand, tile)` is always true
until the fog ADR (`combat_policy.hpp:26-28`). Message-like events present: `HouseUnstaffed`, `HouseExhausted`,
`WareOrderCompleted` (`world_event.hpp:99-126`, with `owner`); no troop-hungry event; no message stack or log exists in
`src/game` or `src/ui` (grep "MessageLog|messageStack|hungry" in game/ui finds nothing), so "HUD message slice" has not landed.

## 4. Design findings

**New event.** `UnitUnderAttack`-style `HandAttacked { std::uint8_t owner; AlertKind kind (Citizens, Town, Troops); TilePos tile; }`
appended to the variant after the last event (conflict point with any parallel slice). Raised at the three Remake points:
melee at fight start (step 1 equivalent, in `combat_fight.cpp` where the first step runs; opponent known there), ranged at
the shot's launch beside `ProjectileFired` (needs the target unit's owner and type at `projectile.cpp` where the shot is
created; verify it is available), house in `damageHouse` (`world_houses.cpp:357`) with the attacker not scripted
(`byHand` of a unit, not script). Kind: warrior group type (`data::UnitGroupType`, group units, not citizens) = Troops else
Citizens. Both hands of a melee fight: the attacker's own hand gets one too (Remake :284-285, only vs a warrior, melee only).
Sim stays free of listener, view and sound (ADR:28).

**Alert state lives in `game`, as a pure class** (`AlertTracker` in `kr/game`, not sim, not audio): list of {owner kind tile expiryTick
lastLooked}; `add(kind, tile, tick)` merges within 12 tiles; `update(tick, viewRect, paused)` called each frame for new ticks;
returns the kinds to sound. Deterministic and device-free, tested as a table (new out-of-view alert sounds at the first
tick multiple of 10; repeat at +200; in view resets; expiry 50 ticks; merge distance 12). Only the local hand's events enter.
Replays/spectators: no tracker (game has none yet; keep the gate when added). Ticks, not wall-clock, so fast forward behaves as Remake
(alert timing counts game ticks; Remake's `GlobalTickCount` is the game-app tick, equal to game ticks at 10/s unless sped up: not
verified whether it speeds with game speed).

**View rect.** `MatchScreen` knows the camera centre (`m_input.camera()`); needs the visible tile rectangle (half-extents from
zoom and window size, minus the toolbar width as Remake does `ToolbarWidth`). Recommendation: use the camera's visible
rectangle already used for culling by the renderer; a mismatch of a few tiles is not audible.

**Sound.** Non-attenuated `playSound` of `citiz|town|unitsNN.wav` from the speech dir with a stateless pick
(`SoundDirector::pick(tick, kind, 0, count)`, a new `EventKind` is not needed; use the alert's creation tick). File counts: probe
from 00 until missing, as voices do (`voiceClips`). Missing file: mute. The paths `speechDir` is already stored
(`sound_director.hpp:55-57`, `m_speechDir`), so the director plays alerts: `onAlert(kind, tick)`. Kinds map to the three
prefixes in `assets_src/sound/` data? Prefixes are a three-entry constant: put them in `voices.json` as an `alerts` section only if
the loader is already generic; else a three-entry constant is acceptable (not a stats table).

**Message notice.** `SoundDirector::onFrame` plays `sfxMessageNotice` (ordinal in `SoundBank`, ADR clip name `MessageNotice`; check
the ordinal from `sounds.dat` list in R:12-68) at gain 2 (clamped to `kMaxGain` 1, open question 3) non-attenuated, only for the
local hand and for events that are Remake messages: `HouseUnstaffed`, `HouseExhausted`, `WareOrderCompleted`. Debounce with
`audio::admitNotice(lastMs, nowMs)` using a wall-clock `steady_clock` ms, as Remake does (the director is outside sim, so wall time is
allowed). Troop hungry: no sim event; it is a separate message source for the HUD slice (when its message log lands, it calls the
same `onMessageNotice(gain)`; the director API should not take sim events only). Script messages: gain 4 (later, with scripting).
No sound when the hand has lost (`ShowMessage` drops messages once lost: gate on `m_outcome`).

**Fade wiring.** `HandWon`/`HandLost` for the local hand in `onFrame`: play the victory/defeat wav non-attenuated, call
`audio.fadeMusic(2.0F)` once, and call `unfadeMusic(2.0F)` when the clip ends (needs a clip duration: samples/sampleRate seconds,
known from the loaded WAV; a frame-time countdown in the director, driven by the same wall-clock delta as `updateMusic`, i.e. a
director `update(seconds)` per frame). Gates: no fade when SFX volume is 0 (Remake `fVolume > 0`; the director must read the SFX volume or
`Audio` expose it); no sound/fade in replay or spectate; peacetime has no sim event yet (multiplayer, defer). The mission-end
popup (`showHold`) and the results screen stay unchanged. `Audio::fadeMusic` already ignores a second fade request while
`Out/Faded` (`audio.cpp:289`), matching `not fMusicIsFaded`. Victory/defeat wavs are Remake files like `ButtonClick.wav`: loaded with
`data::readWavFile(kam / "Sounds" / "Misc" / ...)` as in `shell.cpp:246`. The outcome event can be seen twice only if rechecked; the
session already decides it once (`game_session.cpp:51-53`), so fire from a one-shot flag.

**Split.** A10a (~150): `HandAttacked` event, `AlertTracker`, director alert sound, tests (tracker table, scenario with one
melee fight giving one event). A10b (~100): message notice with debounce (three events), victory/defeat wav plus fade/unfade
wiring. Both fit inside the 150-line budget only if split; one slice would be ~250.

## 5. Open questions

1. **Alert triggers and timing.** Remake sounds the first alert within 1 s (next tick multiple of 10), then every 20 s while
   attacks keep refreshing it; D:46 says "first after 20 ticks". Recommendation: follow Remake's code (fix D:46 in the slice);
   keep 12 tiles merge, 50-tick life, 10-tick polling, kinds by attacked thing, local hand only. Also decide whether the attacker's own
   hand alert (melee vs warrior, Remake :284-285) is kept: recommendation keep (same observable behaviour).
2. **Ranged and house events.** Ranged alerts fire at launch with the victim's owner; the present `ProjectileFired` has neither.
   Recommendation: one `HandAttacked` event raised in sim at the three points (not derived by the director from other events), a
   new sim field is cheaper than lookups after the frame, when the shooter may be gone.
3. **Gain 2 and 4 of the notice.** `kMaxGain` 1 clamps them (D:30-31). Recommendation: pass 2 as is, the owner tunes `kMaxGain`
   (same decision as A8 question 6).
4. **Notice sources while the HUD slice is missing.** No message stack exists. Recommendation: A10b plays the notice for the three
   present events now and leaves troop-hungry and script messages to the HUD message slice through the same director call; list
   that in the roadmap row.
5. **Fade end.** Remake unfades when the flagged sound ends (including a victory sound cut by 32 slots? not verified). Recommendation:
   unfade when the clip's duration has passed, wall-clock; if SFX volume is 0, neither plays nor fades.
6. **Peacetime fade.** Multiplayer-only, no sim event, no `PeaceTime.wav` use: defer to multiplayer; mention in D:53 as pending.
7. **`GlobalTickCount` vs game speed.** Remake's alert interval counts `GlobalTickCount` (`KM_InterfaceGamePlay.pas:4275`); I did not verify
   whether it advances faster at game speed 2-5. Recommendation: count game ticks in `AlertTracker` (the simplest, deterministic
   with replays), accept a different pace at fast-forward.
