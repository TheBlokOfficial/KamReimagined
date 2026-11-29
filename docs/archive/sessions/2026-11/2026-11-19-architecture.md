# 2026-11-19: session 112, architecture

## Decisions (owner)

- **Deviations register** restructured: index, categories, short entries, withdrawn at the end; product-directions.md
  merged into it (new entries #42–#50). It stays Polish like the roadmap (CLAUDE.md updated). The #7 camera rules moved
  to [camera.md](../design/camera.md).
- **Code review** replaced by a risk audit at the end of each phase (contract updated). The first audit runs before
  phase 4 on `c45fb84..main` (~27.8k lines in `src`).
- **Mission scripts**: no PascalScript port. Building locks and unlock order, goals, difficulty and AI setup are map,
  mission and save properties; the TSK and TPR events go to a small declarative trigger format imported at build
  time. Other Remake campaigns and fan maps are not supported. Gameplay is built around procedurally generated maps
  (deviations #48, #49).
- **Phases** reordered: 4 game loop (menu, goals, end screen, save and load from UI, unlock tree), 5 opponent (AI,
  triggers, difficulty, fog), 6 campaign TSK and TPR, then map format, editor and multiplayer.
- **Army** returns to Remake r16397 behaviour for now (#50). Revert #17, #18, #19, #21, #22, #23, #24, #28 and B15;
  keep #13, #14, B12–B14; drop the storm proposals; remove the dormant alternative-mode code.
- **AI** (#10): one intelligent AI with smarter tactics (proportional response, leash to defence position, no walking
  into towers and archers without advantage); its stance and attack schedule are mission settings, filled for TSK and
  TPR from `SET_AI_*`. Campaign AI in phase 5, the skirmish strategy with the map generator.
- **Fog of war** (#12): mode is a match setting, static in the campaign and dynamic on procedural maps and in MP.
  Discovered enemy houses stay visible in their last-seen state. Fog applies to the AI too; a campaign mission turns
  it off for the computer so scheduled attacks find the player.
- **Audio** in phase 4. Libraries are built and shipped with the game. The technology comparison also judges
  readiness for a future voice chat (capture in the same backend, a mixer of PCM streams, an audio thread outside the
  sim, Opus and echo or noise suppression later, a separate unreliable network channel).

## Findings

- [sim-differences.md](../archive/recon/army-fidelity-recon/sim-differences.md): B1–B17. The only active alternative-mode
  element is the slot trade (#28, B1); lanes, shieldLeader and rowDepart are dormant code. #20 is accepted but not
  implemented. B15 (pushed member not re-sent by the order check) is undocumented. `storm-collision.md:36` is outdated.
- [ui-gaps.md](../archive/recon/army-fidelity-recon/ui-gaps.md): split and join are drawn but always disabled and have no
  `sim` command; the panel scroll click does not centre the camera. Six slices proposed.

## Open

- The audio library, chosen after the phase 4 technology comparison (a new dependency needs consent in the brief).
- `storm-collision.md:36` is outdated (a pushed member already takes a storm like Remake); the storm proposals there
  are dropped.

## Next steps

Each step starts from this note and the roadmap's „Najbliższe sesje”; no further discussion is needed.

1. **Risk audit** on `c45fb84..main`, per the contract's Risk audit rule: `reviewer` per risk (save and hash coverage
   of every `sim` state field, determinism hazards, data parsers), a long determinism run on a real mission with a
   mid-game save and load, the open fixes of session 45, the G1 §10–§11 logic tests. Then move the marker.
2. **Army 1:1**: mapping slice, then reverts (B4 with B5 together; B1 bumps the save format and may affect the
   knownBug scenarios `march_column_pass` and `march_mountain_detour`), dormant code removal, then the
   [ui-gaps.md](../archive/recon/army-fidelity-recon/ui-gaps.md) slices: scroll click, sim split, sim link, Split button,
   Join mode. The moved deviations go to „Wycofane”.
3. **Phase 4 setup**: Remake research (main menu, mission goals from `.dat`, the unlock tree, end screen, pause menu
   with save and load) and the audio technology comparison, then the design note, design review, ADR and slice list.
